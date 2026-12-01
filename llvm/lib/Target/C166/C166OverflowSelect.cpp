//===-- C166OverflowSelect.cpp - Selects on an overflow bit as branches ---===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A select on the overflow bit of an add or subtract (the saturating
// pattern of __builtin_add_overflow), or on any condition where a side is
// itself a branch (a min, max or select: l < 0 ? max(a, l) : min(a, l)):
//
//   %s = call {i32, i1} @llvm.sadd.with.overflow.i32(%a, %b)
//   %o = extractvalue %s, 1
//   %v = select i1 %o, i32 %limit, i32 %r
//
// becomes a branch on %o, with the instructions that only work out the
// value for one side moved into that side. The C166 has no conditional
// move, so a select is a branch anyway; as a branch on the overflow bit
// straight after the ADD/ADDC it is printed as JMP cc_V on the flags,
// whereas computing the limit first would change them.
//
//===----------------------------------------------------------------------===//

#include "C166.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/Pass.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"

using namespace llvm;

namespace {

class C166OverflowSelect : public FunctionPass {
public:
  static char ID;
  C166OverflowSelect() : FunctionPass(ID) {}
  StringRef getPassName() const override {
    return "C166 selects on an overflow bit as branches";
  }
  bool runOnFunction(Function &F) override;
};

} // namespace

char C166OverflowSelect::ID = 0;

/// Whether C is the overflow bit of an add or subtract with overflow.
static bool isOverflowBit(Value *C) {
  auto *EV = dyn_cast<ExtractValueInst>(C);
  if (!EV || EV->getNumIndices() != 1 || EV->getIndices()[0] != 1)
    return false;
  auto *II = dyn_cast<IntrinsicInst>(EV->getAggregateOperand());
  if (!II)
    return false;
  switch (II->getIntrinsicID()) {
  case Intrinsic::sadd_with_overflow:
  case Intrinsic::ssub_with_overflow:
  case Intrinsic::uadd_with_overflow:
  case Intrinsic::usub_with_overflow:
    return II->getType()->getStructElementType(0)->getIntegerBitWidth() <= 32;
  default:
    return false;
  }
}

/// Whether I is selected as a branch of its own (no conditional moves).
static bool isBranchy(Instruction *I) {
  if (isa<SelectInst>(I))
    return true;
  auto *II = dyn_cast<IntrinsicInst>(I);
  if (!II)
    return false;
  switch (II->getIntrinsicID()) {
  case Intrinsic::smax:
  case Intrinsic::smin:
  case Intrinsic::umax:
  case Intrinsic::umin:
  case Intrinsic::abs:
  case Intrinsic::uadd_sat:
  case Intrinsic::usub_sat:
  case Intrinsic::sadd_sat:
  case Intrinsic::ssub_sat:
    return true;
  default:
    return false;
  }
}

/// The instructions of BB that only compute the true (or false) values of
/// Selects: they can move into the block for that side.
static SmallVector<Instruction *, 8> onlyFor(ArrayRef<SelectInst *> Selects,
                                             bool TrueSide, BasicBlock *BB) {
  SmallPtrSet<Instruction *, 8> Set;
  SmallVector<Instruction *, 8> Work;
  auto UsedOnSide = [&](Instruction *I, Instruction *U) {
    if (Set.count(U))
      return true;
    auto *S = dyn_cast<SelectInst>(U);
    if (!S || !is_contained(Selects, S) || S->getCondition() == I)
      return false;
    return (TrueSide ? S->getTrueValue() : S->getFalseValue()) == I &&
           (TrueSide ? S->getFalseValue() : S->getTrueValue()) != I;
  };
  auto Try = [&](Value *V) {
    auto *I = dyn_cast<Instruction>(V);
    // The results of the add or subtract stay with it: selection fuses
    // the overflow test with the operation only within one block.
    if (!I || I->getParent() != BB || isa<PHINode>(I) ||
        isa<ExtractValueInst>(I) || I->isTerminator() ||
        I->mayHaveSideEffects() || I->mayReadFromMemory() || Set.count(I))
      return;
    for (User *U : I->users())
      if (!UsedOnSide(I, cast<Instruction>(U)))
        return;
    Set.insert(I);
    Work.push_back(I);
  };
  for (SelectInst *S : Selects)
    Try(TrueSide ? S->getTrueValue() : S->getFalseValue());
  while (!Work.empty()) {
    Instruction *I = Work.pop_back_val();
    for (Value *Op : I->operands())
      Try(Op);
  }
  SmallVector<Instruction *, 8> Order;
  for (Instruction &I : *BB)
    if (Set.count(&I))
      Order.push_back(&I);
  return Order;
}

bool C166OverflowSelect::runOnFunction(Function &F) {
  if (skipFunction(F))
    return false;
  bool Changed = false;
  // The result of an add/subtract/multiply with overflow read in another
  // block: the value taken out next to the call, so that only it goes
  // there (the pair, overflow bit included, would be made a register and
  // the bit a 0/1 nothing uses).
  for (BasicBlock &BB : F)
    for (Instruction &I : BB)
      if (auto *II = dyn_cast<IntrinsicInst>(&I))
        if (isa<WithOverflowInst>(II))
          for (User *U : make_early_inc_range(II->users()))
            if (auto *EV = dyn_cast<ExtractValueInst>(U);
                EV && EV->getParent() != &BB) {
              EV->moveAfter(II);
              Changed = true;
            }
  // A select or branch on a && b (a || b) of two conditions: the AND (OR)
  // of the two as 0/1 values, tested again, where a branch per condition
  // is shorter (JB/JNB on a bit, CMP + JMP). Selection splits a branch on
  // an AND/OR that only it uses, so a branch gets its own; a select becomes
  // two, select(a, select(b, x, y), y).
  for (BasicBlock &BB : F)
    for (Instruction &I : make_early_inc_range(BB)) {
      using namespace PatternMatch;
      auto LogicOf = [](Value *V, Value *&A, Value *&B, bool &And) {
        if (!V->getType()->isIntegerTy(1) || !isa<Instruction>(V))
          return false;
        if (match(V, m_LogicalAnd(m_Value(A), m_Value(B)))) {
          And = true;
          return true;
        }
        if (match(V, m_LogicalOr(m_Value(A), m_Value(B)))) {
          And = false;
          return true;
        }
        return false;
      };
      Value *A, *Bc;
      bool And;
      auto *Br = dyn_cast<BranchInst>(&I);
      if (Br && Br->isConditional() && !Br->getCondition()->hasOneUse() &&
          LogicOf(Br->getCondition(), A, Bc, And)) {
        Instruction *C = cast<Instruction>(Br->getCondition())->clone();
        C->insertBefore(Br->getIterator());
        Br->setCondition(C);
        Changed = true;
        continue;
      }
      auto *Sel = dyn_cast<SelectInst>(&I);
      if (!Sel || Sel->getType()->isIntegerTy(1) ||
          !LogicOf(Sel->getCondition(), A, Bc, And))
        continue;
      auto *L = cast<Instruction>(Sel->getCondition());
      IRBuilder<> B(Sel);
      Value *X = Sel->getTrueValue(), *Y = Sel->getFalseValue();
      Value *New = And ? B.CreateSelect(A, B.CreateSelect(Bc, X, Y), Y)
                       : B.CreateSelect(A, X, B.CreateSelect(Bc, X, Y));
      New->takeName(Sel);
      Sel->replaceAllUsesWith(New);
      Sel->eraseFromParent();
      if (L->use_empty())
        L->eraseFromParent();
      Changed = true;
    }
  // Blocks made here come after the one split, and are visited in turn.
  for (Function::iterator FI = F.begin(); FI != F.end(); ++FI) {
    BasicBlock *BB = &*FI;
    for (Instruction &I : *BB) {
      auto *SI = dyn_cast<SelectInst>(&I);
      if (!SI)
        continue;
      bool Overflow = isOverflowBit(SI->getCondition());
      // A select of i1 is a logical || or && (ov || t > hi): instruction
      // selection makes a branch on it a branch per condition, where a
      // diamond here would make it a 0/1 value tested again.
      if (SI->getType()->isIntegerTy(1))
        continue;
      // The selects on the same bit that follow, as one branch.
      SmallVector<SelectInst *, 2> Selects;
      for (BasicBlock::iterator It = SI->getIterator(); It != BB->end(); ++It) {
        auto *S = dyn_cast<SelectInst>(&*It);
        if (!S || S->getCondition() != SI->getCondition())
          break;
        Selects.push_back(S);
      }
      SmallVector<Instruction *, 8> TrueSide = onlyFor(Selects, true, BB);
      SmallVector<Instruction *, 8> FalseSide = onlyFor(Selects, false, BB);
      // Nothing to move: the select costs no more than a branch would.
      if (TrueSide.empty() && FalseSide.empty())
        continue;
      // On another condition, only where a side is itself a branch (a min
      // or max, a select, a saturating add): l < 0 ? max(a, l) : min(a, l)
      // compares once on each path, not twice before choosing.
      if (!Overflow && !any_of(TrueSide, isBranchy) &&
          !any_of(FalseSide, isBranchy))
        continue;

      Instruction *ThenTerm = nullptr, *ElseTerm = nullptr;
      SplitBlockAndInsertIfThenElse(SI->getCondition(), SI->getIterator(),
                                    &ThenTerm, &ElseTerm);
      BasicBlock *Then = ThenTerm->getParent(), *Else = ElseTerm->getParent();
      for (Instruction *X : TrueSide)
        X->moveBefore(ThenTerm->getIterator());
      for (Instruction *X : FalseSide)
        X->moveBefore(ElseTerm->getIterator());
      BasicBlock *Tail = SI->getParent();
      for (SelectInst *S : Selects) {
        PHINode *P = PHINode::Create(S->getType(), 2, "", Tail->begin());
        P->takeName(S);
        P->addIncoming(S->getTrueValue(), Then);
        P->addIncoming(S->getFalseValue(), Else);
        S->replaceAllUsesWith(P);
        P->setDebugLoc(S->getDebugLoc());
      }
      for (SelectInst *S : Selects)
        S->eraseFromParent();
      Changed = true;
      // The rest of the block is now Tail, which the outer loop reaches.
      break;
    }
  }
  return Changed;
}

FunctionPass *llvm::createC166OverflowSelect() {
  return new C166OverflowSelect();
}

namespace {
/// After CodeGenPrepare (which may have moved a branch into a block of its
/// own, away from its condition): a branch on a && b or a || b gets its own
/// copy of the condition next to it, which selection splits into a branch
/// per condition (it does so only for a condition in the branch's block
/// that nothing else uses).
class C166BranchConditions : public FunctionPass {
public:
  static char ID;
  C166BranchConditions() : FunctionPass(ID) {}
  StringRef getPassName() const override {
    return "C166 branch conditions next to their branches";
  }
  bool runOnFunction(Function &F) override {
    using namespace PatternMatch;
    bool Changed = false;
    for (BasicBlock &BB : F) {
      auto *Br = dyn_cast<BranchInst>(BB.getTerminator());
      if (!Br || !Br->isConditional())
        continue;
      auto *C = dyn_cast<Instruction>(Br->getCondition());
      Value *A, *B;
      if (!C || (C->getParent() == &BB && C->hasOneUse()) ||
          !(match(C, m_LogicalAnd(m_Value(A), m_Value(B))) ||
            match(C, m_LogicalOr(m_Value(A), m_Value(B)))))
        continue;
      Instruction *N = C->clone();
      N->insertBefore(Br->getIterator());
      // Its compares too, where they are elsewhere (else each is made a
      // 0/1 there to be tested here).
      for (Use &Op : N->operands())
        if (auto *Cmp = dyn_cast<ICmpInst>(Op.get());
            Cmp && Cmp->getParent() != &BB) {
          Instruction *NC = Cmp->clone();
          NC->insertBefore(N->getIterator());
          Op.set(NC);
          // and a mask it tests (x & 1000H), for a JB/JNB on the bit.
          if (auto *M = dyn_cast<BinaryOperator>(NC->getOperand(0));
              M && M->getOpcode() == Instruction::And &&
              isa<ConstantInt>(M->getOperand(1)) && M->getParent() != &BB) {
            Instruction *NM = M->clone();
            NM->insertBefore(NC->getIterator());
            NC->setOperand(0, NM);
          }
        }
      Br->setCondition(N);
      if (C->use_empty())
        C->eraseFromParent();
      Changed = true;
    }
    return Changed;
  }
};
} // namespace

char C166BranchConditions::ID = 0;

FunctionPass *llvm::createC166BranchConditions() {
  return new C166BranchConditions();
}
