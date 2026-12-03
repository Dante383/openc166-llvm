//===-- C166InvariantLoads.cpp - Fixed-address loads out of loops ---------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A loop that writes an array at a fixed address and reads words at other
// fixed addresses, as the firmware does:
//
//   for (i = 0; i < 14; i++)
//     CTR[i] = NVM_U8(0x200 + i);   // CTR at C3A2H, the NVM base at F890H
//
// reads them again in every step: a byte store may write anything, as far
// as alias analysis knows, which has no ranges for addresses made from
// integers. Scalar evolution has them: the stores here write C3A2H..C3AFH.
// When every write in a loop is a store whose addresses are bounded that
// way, a non-volatile load from a fixed address outside all of them, in a
// block every step passes, is read once before the loop.
//
//===----------------------------------------------------------------------===//

#include "C166.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/ScalarEvolution.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Operator.h"
#include "llvm/IR/ConstantRange.h"
#include "llvm/Pass.h"
#include <optional>

using namespace llvm;

#define DEBUG_TYPE "c166-invariant-loads"

namespace {

class C166InvariantLoads : public FunctionPass {
public:
  static char ID;
  C166InvariantLoads() : FunctionPass(ID) {}
  StringRef getPassName() const override {
    return "C166 fixed-address loads out of loops";
  }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.addRequired<LoopInfoWrapperPass>();
    AU.addRequired<DominatorTreeWrapperPass>();
    AU.addRequired<ScalarEvolutionWrapperPass>();
    AU.setPreservesCFG();
  }
  bool runOnFunction(Function &F) override;

private:
  ScalarEvolution *SE = nullptr;
  DominatorTree *DT = nullptr;
  const DataLayout *DL = nullptr;
  std::optional<ConstantRange> addresses(Value *P, uint64_t Size);
  bool hoist(Loop &L);
};

} // namespace

char C166InvariantLoads::ID = 0;

/// The near addresses an access of Size bytes at P may touch: a fixed
/// address, plus at most one index whose values scalar evolution bounds.
std::optional<ConstantRange> C166InvariantLoads::addresses(Value *P,
                                                           uint64_t Size) {
  // Near (16-bit) pointers only: in the far data models address space 0
  // is far.
  if (P->getType()->getPointerAddressSpace() != 0 ||
      DL->getIndexTypeSizeInBits(P->getType()) != 16 || Size == 0 || Size > 4)
    return std::nullopt;
  const unsigned W = 16;
  APInt Off(W, 0);
  Value *B = P->stripAndAccumulateConstantOffsets(*DL, Off, true);
  ConstantRange Var(APInt(W, 0));
  if (auto *G = dyn_cast<GEPOperator>(B)) {
    if (G->getNumIndices() != 1 || !G->getOperand(1)->getType()->isIntegerTy(W))
      return std::nullopt;
    uint64_t Scale = DL->getTypeAllocSize(G->getSourceElementType());
    ConstantRange Idx = SE->getSignedRange(SE->getSCEV(G->getOperand(1)));
    if (Idx.isFullSet())
      return std::nullopt;
    Var = Idx.multiply(ConstantRange(APInt(W, Scale)));
    APInt Off2(W, 0);
    B = G->getPointerOperand()->stripAndAccumulateConstantOffsets(*DL, Off2,
                                                                 true);
    Off += Off2;
  }
  auto *CE = dyn_cast<ConstantExpr>(B);
  if (!CE || CE->getOpcode() != Instruction::IntToPtr)
    return std::nullopt;
  auto *C = dyn_cast<ConstantInt>(CE->getOperand(0));
  if (!C)
    return std::nullopt;
  APInt Base = C->getValue().zextOrTrunc(W) + Off;
  ConstantRange R = Var.add(ConstantRange(Base))
                        .add(ConstantRange(APInt(W, 0), APInt(W, Size)));
  if (R.isFullSet())
    return std::nullopt;
  return R;
}

bool C166InvariantLoads::hoist(Loop &L) {
  // The block entering the loop (it may branch elsewhere too: a load from
  // a fixed address read there when it is not needed does no harm).
  BasicBlock *PH = L.getLoopPredecessor();
  BasicBlock *Latch = L.getLoopLatch();
  if (!PH || !Latch)
    return false;
  SmallVector<ConstantRange, 4> Writes;
  SmallVector<LoadInst *, 8> Loads;
  for (BasicBlock *BB : L.blocks())
    for (Instruction &I : *BB) {
      if (auto *Ld = dyn_cast<LoadInst>(&I)) {
        if (Ld->isSimple() && DT->dominates(BB, Latch))
          Loads.push_back(Ld);
        continue;
      }
      if (!I.mayWriteToMemory())
        continue;
      auto *S = dyn_cast<StoreInst>(&I);
      if (!S || !S->isSimple())
        return false;
      auto R = addresses(S->getPointerOperand(),
                         DL->getTypeStoreSize(S->getValueOperand()->getType()));
      if (!R)
        return false;
      Writes.push_back(*R);
    }
  if (Writes.empty())
    return false; // nothing that alias analysis would not see through
  bool Changed = false;
  for (LoadInst *Ld : Loads) {
    if (!isa<Constant>(Ld->getPointerOperand()))
      continue;
    auto R = addresses(Ld->getPointerOperand(),
                       DL->getTypeStoreSize(Ld->getType()));
    if (!R)
      continue;
    bool Clear = true;
    for (const ConstantRange &Wr : Writes)
      if (!Wr.intersectWith(*R).isEmptySet()) {
        Clear = false;
        break;
      }
    if (!Clear)
      continue;
    Ld->moveBefore(PH->getTerminator()->getIterator());
    Changed = true;
  }
  return Changed;
}

bool C166InvariantLoads::runOnFunction(Function &F) {
  if (skipFunction(F))
    return false;
  auto &LI = getAnalysis<LoopInfoWrapperPass>().getLoopInfo();
  DT = &getAnalysis<DominatorTreeWrapperPass>().getDomTree();
  SE = &getAnalysis<ScalarEvolutionWrapperPass>().getSE();
  DL = &F.getDataLayout();
  bool Changed = false;
  // Inner loops first: a load out of one may then leave the loop around it.
  SmallVector<Loop *, 8> Loops = LI.getLoopsInPreorder();
  for (Loop *L : reverse(Loops))
    Changed |= hoist(*L);
  return Changed;
}

FunctionPass *llvm::createC166InvariantLoads() {
  return new C166InvariantLoads();
}
