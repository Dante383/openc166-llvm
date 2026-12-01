//===-- C166BoolReturns.cpp - A constant _Bool result on each path --------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A _Bool result is returned in USR0. SimplifyCFG turns the constants that
// early returns give into the condition they were decided by:
//
//   if (v < t || v == 0) return 0;     c = v >= t & v != 0
//   t = v; return 1;             ->    br c, set, ret;  set: ...;  ret c
//
// which then has to be computed as a value as well as branched on. Here a
// returned i1 that is known on each edge into the return block (the
// condition of a branch whose side the edge is on) becomes the constant of
// each edge, and a predecessor that only jumps to the return returns its
// constant itself: BSET or BCLR USR0 and RETS on its path (compiler issue
// 35).
//
//===----------------------------------------------------------------------===//

#include "C166.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/Pass.h"

using namespace llvm;

namespace {

class C166BoolReturns : public FunctionPass {
public:
  static char ID;
  C166BoolReturns() : FunctionPass(ID) {}
  StringRef getPassName() const override {
    return "C166 a constant _Bool result on each path";
  }
  bool runOnFunction(Function &F) override;
};

} // namespace

char C166BoolReturns::ID = 0;

/// The value C has on the edge From -> To: the condition of a branch on C
/// whose edge to one side dominates the edge (or is it).
static Constant *onEdge(Value *C, BasicBlock *From, BasicBlock *To,
                        DominatorTree &DT) {
  LLVMContext &Ctx = C->getContext();
  for (DomTreeNode *N = DT.getNode(From); N; N = N->getIDom()) {
    BasicBlock *D = N->getBlock();
    auto *Br = dyn_cast<BranchInst>(D->getTerminator());
    if (!Br || !Br->isConditional() || Br->getCondition() != C ||
        Br->getSuccessor(0) == Br->getSuccessor(1))
      continue;
    for (unsigned I = 0; I < 2; ++I) {
      BasicBlock *S = Br->getSuccessor(I);
      if (D == From ? S == To : DT.dominates(BasicBlockEdge(D, S), From))
        return I == 0 ? ConstantInt::getTrue(Ctx) : ConstantInt::getFalse(Ctx);
    }
    return nullptr;
  }
  return nullptr;
}

bool C166BoolReturns::runOnFunction(Function &F) {
  if (!F.getReturnType()->isIntegerTy(1))
    return false;
  bool Changed = false;
  DominatorTree DT(F);
  SmallVector<ReturnInst *, 4> Rets;
  for (BasicBlock &BB : F)
    if (auto *R = dyn_cast<ReturnInst>(BB.getTerminator()))
      Rets.push_back(R);
  for (ReturnInst *R : Rets) {
    BasicBlock *BB = R->getParent();
    Value *V = R->getReturnValue();
    if (!V || isa<Constant>(V) || pred_empty(BB))
      continue;
    // The condition, known on each edge: a PHI of the constants.
    if (!isa<PHINode>(V) || cast<PHINode>(V)->getParent() != BB) {
      SmallVector<std::pair<BasicBlock *, Constant *>, 4> In;
      for (BasicBlock *P : predecessors(BB)) {
        Constant *K = onEdge(V, P, BB, DT);
        if (!K)
          break;
        In.push_back({P, K});
      }
      if (In.size() != pred_size(BB))
        continue;
      PHINode *Phi = PHINode::Create(V->getType(), In.size(), "bool.ret",
                                     BB->begin());
      for (auto [P, K] : In)
        Phi->addIncoming(K, P);
      R->setOperand(0, Phi);
      V = Phi;
      Changed = true;
    }
    // A return block of the PHI and the return alone: each predecessor
    // that jumps there returns its constant, on a block of its own where it
    // branches there.
    auto *Phi = cast<PHINode>(V);
    if (&BB->front() != Phi || Phi->getNextNode() != R || !Phi->hasOneUse())
      continue;
    for (unsigned I = Phi->getNumIncomingValues(); I-- > 0;) {
      auto *K = dyn_cast<Constant>(Phi->getIncomingValue(I));
      BasicBlock *P = Phi->getIncomingBlock(I);
      auto *Br = dyn_cast<BranchInst>(P->getTerminator());
      if (!K || !Br || Phi->getNumIncomingValues() < 2)
        continue;
      if (Br->isConditional()) {
        if (Br->getSuccessor(0) == Br->getSuccessor(1))
          continue;
        BasicBlock *N = BasicBlock::Create(F.getContext(), "bool.ret", &F, BB);
        ReturnInst::Create(F.getContext(), K, N);
        Br->setSuccessor(Br->getSuccessor(0) == BB ? 0 : 1, N);
      } else {
        ReturnInst::Create(F.getContext(), K, Br->getIterator());
        Br->eraseFromParent();
      }
      Phi->removeIncomingValue(I, false);
      Changed = true;
    }
    if (Phi->getNumIncomingValues() == 1) {
      Phi->replaceAllUsesWith(Phi->getIncomingValue(0));
      Phi->eraseFromParent();
    }
  }
  return Changed;
}

FunctionPass *llvm::createC166BoolReturns() { return new C166BoolReturns(); }
