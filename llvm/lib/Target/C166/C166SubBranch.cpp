//===-- C166SubBranch.cpp - A difference and its sign from one SUB --------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A branch on an unsigned compare of a and b whose sides use a - b and
// b - a (interpolation: y1 >= y0 ? y1 - y0 : y0 - y1):
//
//   %c = icmp uge i16 %a, %b
//   br i1 %c, label %up, label %down
//   up:   %d = sub i16 %a, %b      down: %e = sub i16 %b, %a
//
// subtracts once before the branch, and the other side negates:
//
//   %d = sub i16 %a, %b            ; MOV d, a; SUB d, b
//   %c = icmp uge i16 %a, %b       ; no CMP: the SUB's carry
//   up: (%d)                       down: %e = sub i16 0, %d  ; NEG
//
// as hand-written code does (SUB R2, R4; JMPR cc_NC, up; NEG R2). The
// compare stays: the printer leaves it out after a SUB of the same
// operands (C166AsmPrinter::carryAlreadySet).
//
//===----------------------------------------------------------------------===//

#include "C166.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/Pass.h"

using namespace llvm;
using namespace llvm::PatternMatch;

namespace {

class C166SubBranch : public FunctionPass {
public:
  static char ID;
  C166SubBranch() : FunctionPass(ID) {}
  StringRef getPassName() const override {
    return "C166 a difference and its sign from one SUB";
  }
  bool runOnFunction(Function &F) override;
};

} // namespace

char C166SubBranch::ID = 0;

/// The first sub X - Y in BB, or null.
static Instruction *findSub(BasicBlock *BB, Value *X, Value *Y) {
  for (Instruction &I : *BB)
    if (match(&I, m_Sub(m_Specific(X), m_Specific(Y))))
      return &I;
  return nullptr;
}

bool C166SubBranch::runOnFunction(Function &F) {
  if (skipFunction(F))
    return false;
  bool Changed = false;
  for (BasicBlock &BB : F) {
    auto *Br = dyn_cast<BranchInst>(BB.getTerminator());
    CmpPredicate Pred;
    Value *A, *B;
    if (!Br || !Br->isConditional() ||
        !match(Br->getCondition(), m_ICmp(Pred, m_Value(A), m_Value(B))) ||
        !ICmpInst::isUnsigned(Pred) || ICmpInst::isEquality(Pred) ||
        !A->getType()->isIntegerTy(16) || isa<Constant>(A) ||
        isa<Constant>(B))
      continue;
    BasicBlock *S0 = Br->getSuccessor(0), *S1 = Br->getSuccessor(1);
    if (S0 == S1 || S0->getSinglePredecessor() != &BB ||
        S1->getSinglePredecessor() != &BB)
      continue;
    // a - b on one side and b - a on the other.
    Instruction *Fwd = nullptr, *Back = nullptr;
    for (BasicBlock *S : {S0, S1}) {
      BasicBlock *Other = S == S0 ? S1 : S0;
      if (Instruction *X = findSub(S, A, B))
        if (Instruction *Y = findSub(Other, B, A)) {
          Fwd = X;
          Back = Y;
          break;
        }
    }
    if (!Fwd)
      continue;
    auto *Cmp = cast<Instruction>(Br->getCondition());
    IRBuilder<> IB(Cmp);
    // Before the compare, so that the SUB comes right before its CMP.
    Value *D = IB.CreateSub(A, B, Fwd->getName());
    Fwd->replaceAllUsesWith(D);
    Fwd->eraseFromParent();
    IRBuilder<> NB(Back);
    Value *N = NB.CreateNeg(D, Back->getName());
    Back->replaceAllUsesWith(N);
    Back->eraseFromParent();
    Changed = true;
  }
  return Changed;
}

FunctionPass *llvm::createC166SubBranch() { return new C166SubBranch(); }
