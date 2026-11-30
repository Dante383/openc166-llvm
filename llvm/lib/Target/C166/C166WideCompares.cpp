//===-- C166WideCompares.cpp - 32-bit compares on 16-bit words ------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Type legalisation makes a 32-bit compare a compare of the high words, one
// of the low words, and a 0/1 value joining them, which a branch then tests
// again. Here, before that:
//
//  - A compare whose outcome depends on the high word alone becomes a
//    16-bit compare of it. The values it holds for are worked out through
//    + K and >> s and against the value's known range, so that
//    InstCombine's forms count too: the bit-31 test of an unsigned product
//    (p <s -131070, from p's range), and (p >> 23) + 1 <u 2 (p >> 23 is 0
//    or -1) is -128 <= hi < 128. A sign test then is JB hi.15.
//
//  - Any other 32-bit compare that only a branch uses becomes branches:
//    on the high words (strictly), on their inequality, then on the low
//    words (unsigned), as hand-written code compares a long.
//
//===----------------------------------------------------------------------===//

#include "C166.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/IR/ConstantRange.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/Pass.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"

using namespace llvm;
using namespace llvm::PatternMatch;

namespace {

class C166WideCompares : public FunctionPass {
public:
  static char ID;
  C166WideCompares() : FunctionPass(ID) {}
  StringRef getPassName() const override {
    return "C166 32-bit compares on 16-bit words";
  }
  bool runOnFunction(Function &F) override;
};

} // namespace

char C166WideCompares::ID = 0;

/// The values of X for which (V in R) holds, where V is X through + K,
/// >>s, >>u by constants: X and the region, or false.
static bool peel(Value *&V, ConstantRange &R) {
  const APInt *K;
  Value *X;
  if (match(V, m_Add(m_Value(X), m_APInt(K)))) {
    R = R.subtract(*K);
    V = X;
    return true;
  }
  unsigned BW = R.getBitWidth();
  if (match(V, m_AShr(m_Value(X), m_APInt(K))) && K->ult(BW)) {
    // ashr is floor division by 2^s, monotone in the signed order.
    if (R.isFullSet() || R.isEmptySet() || R.isSignWrappedSet())
      return false;
    unsigned S = K->getZExtValue();
    APInt L = R.getSignedMin(), U = R.getSignedMax();
    bool OvL = false, OvU = false;
    APInt NL = L.sshl_ov(S, OvL);
    // The last X whose shift is U: (U << s) + 2^s - 1.
    APInt NU = U.sshl_ov(S, OvU);
    if (OvL || OvU)
      return false;
    NU |= APInt::getLowBitsSet(BW, S);
    R = ConstantRange::getNonEmpty(NL, NU + 1);
    V = X;
    return true;
  }
  if (match(V, m_LShr(m_Value(X), m_APInt(K))) && K->ult(BW)) {
    if (R.isFullSet() || R.isEmptySet() || R.isWrappedSet())
      return false;
    unsigned S = K->getZExtValue();
    APInt L = R.getUnsignedMin(), U = R.getUnsignedMax();
    bool OvL = false, OvU = false;
    APInt NL = L.ushl_ov(S, OvL);
    APInt NU = U.ushl_ov(S, OvU);
    if (OvL || OvU)
      return false;
    NU |= APInt::getLowBitsSet(BW, S);
    R = ConstantRange::getNonEmpty(NL, NU + 1);
    V = X;
    return true;
  }
  return false;
}

/// A 32-bit icmp against a constant whose outcome, for the values its
/// operand can have, depends on that operand's high word alone: the
/// compare of the high word. Null if there is none.
static Value *highWordCompare(ICmpInst *C, const DataLayout &DL) {
  const APInt *K;
  Value *V = C->getOperand(0);
  if (!V->getType()->isIntegerTy(32) || !match(C->getOperand(1), m_APInt(K)))
    return nullptr;
  ConstantRange R = ConstantRange::makeExactICmpRegion(C->getPredicate(), *K);
  // The innermost value whose high word decides: through + K and shifts,
  // as far as the region stays a range.
  while (true) {
    Value *V2 = V;
    ConstantRange R2 = R;
    if (!peel(V2, R2))
      break;
    V = V2;
    R = R2;
  }
  if (R.isFullSet() || R.isEmptySet())
    return nullptr;
  // The values V can have: outside them the region can be widened.
  SimplifyQuery SQ(DL, C);
  ConstantRange Known =
      computeConstantRangeIncludingKnownBits(V, /*ForSigned=*/false, SQ)
          .intersectWith(
              computeConstantRangeIncludingKnownBits(V, /*ForSigned=*/true, SQ));
  // A 16 x 16-bit product, which the analyses above leave unbounded:
  // (unsigned) a * b is at most 0FFFE0001H.
  Value *MA, *MB;
  if (match(V, m_Mul(m_Value(MA), m_Value(MB)))) {
    auto Range = [&](Value *X) {
      Value *Y;
      if (match(X, m_ZExt(m_Value(Y))) || match(X, m_SExt(m_Value(Y))))
        return computeConstantRange(Y, isa<SExtInst>(X), SQ)
            .castOp(cast<CastInst>(X)->getOpcode(), 32);
      return ConstantRange::getFull(32);
    };
    Known = Known.intersectWith(Range(MA).multiply(Range(MB)));
  }
  IRBuilder<> B16(C);
  // Whether V fits 16 bits signed: (long)(int)v == v, the high word is the
  // low word's sign (hi == lo >> 15).
  ConstantRange S16(APInt::getSignedMinValue(32).ashr(16),
                    APInt::getSignedMaxValue(32).ashr(16) + 1);
  if (R == S16 || R == S16.inverse()) {
    Value *Lo = B16.CreateTrunc(V, B16.getInt16Ty());
    Value *Hi = B16.CreateTrunc(B16.CreateLShr(V, 16), B16.getInt16Ty());
    return B16.CreateICmp(R == S16 ? ICmpInst::ICMP_EQ : ICmpInst::ICMP_NE, Hi,
                          B16.CreateAShr(Lo, 15));
  }
  const APInt Word(32, 0x10000);
  APInt A = R.getLower(), B = R.getUpper();
  // Ends on whole high words: rounded where V cannot be in between.
  auto Empty = [&](const APInt &From, const APInt &To) {
    return From == To ||
           ConstantRange(From, To).intersectWith(Known).isEmptySet();
  };
  APInt A2 = A & ~APInt::getLowBitsSet(32, 16);
  APInt B2 = (B & APInt::getLowBitsSet(32, 16)) == 0
                 ? B
                 : (B & ~APInt::getLowBitsSet(32, 16)) + Word;
  if (!Empty(A2, A) || !Empty(B, B2) || A2 == B2)
    return nullptr;
  // Further out to 0 or 80000000H where V cannot be: a sign or bit-15 test
  // of the high word (JB hi.15) rather than a compare with a constant.
  for (APInt E : {APInt(32, 0), APInt::getSignedMinValue(32)}) {
    if (B2 != E && Empty(B2, E) && !ConstantRange(A2, E).isFullSet() &&
        !Empty(A2, E))
      B2 = E;
    if (A2 != E && Empty(E, A2) && !Empty(E, B2))
      A2 = E;
  }
  ConstantRange H(A2.lshr(16).trunc(16), B2.lshr(16).trunc(16));
  if (H.isFullSet() || H.isEmptySet())
    return nullptr;
  CmpInst::Predicate P;
  APInt RHS, Off;
  H.getEquivalentICmp(P, RHS, Off);
  Value *Hi = B16.CreateTrunc(B16.CreateLShr(V, 16), B16.getInt16Ty());
  if (!Off.isZero())
    Hi = B16.CreateAdd(Hi, B16.getInt(Off));
  return B16.CreateICmp(P, Hi, B16.getInt(RHS));
}

/// br (icmp X, Y) as branches on the words.
static bool splitBranch(ICmpInst *C, BranchInst *Br) {
  BasicBlock *BB = Br->getParent();
  BasicBlock *T = Br->getSuccessor(0), *F = Br->getSuccessor(1);
  if (T == F || C->getParent() != BB || !C->hasOneUse())
    return false;
  CmpInst::Predicate P = C->getPredicate();
  // x == 0 is OR lo, hi, which after MULU becomes a jump on its Z flag.
  if (ICmpInst::isEquality(P) && match(C->getOperand(1), m_Zero()))
    return false;
  IRBuilder<> B(Br);
  auto Words = [&](Value *X) {
    return std::make_pair(
        B.CreateTrunc(X, B.getInt16Ty()),
        B.CreateTrunc(B.CreateLShr(X, 16), B.getInt16Ty()));
  };
  auto [XL, XH] = Words(C->getOperand(0));
  auto [YL, YH] = Words(C->getOperand(1));
  LLVMContext &Ctx = BB->getContext();
  Function *Fn = BB->getParent();
  BasicBlock *Low = BasicBlock::Create(Ctx, "", Fn, T);
  // eq/ne: unequal high words decide; otherwise the low words.
  // Relations: the strict relation of the high words, their inequality,
  // then the low words unsigned.
  if (ICmpInst::isEquality(P)) {
    bool Eq = P == ICmpInst::ICMP_EQ;
    B.CreateCondBr(B.CreateICmpNE(XH, YH), Eq ? F : T, Low);
    IRBuilder<> BL(Low);
    BL.CreateCondBr(BL.CreateICmp(P, XL, YL), T, F);
    // The successor the high words decide stays BB's; the other is
    // reached from Low alone.
    BasicBlock *Kept = Eq ? F : T, *Moved = Eq ? T : F;
    for (PHINode &Phi : Kept->phis())
      Phi.addIncoming(Phi.getIncomingValueForBlock(BB), Low);
    for (PHINode &Phi : Moved->phis())
      Phi.setIncomingBlock(Phi.getBasicBlockIndex(BB), Low);
  } else if (auto *K = dyn_cast<ConstantInt>(YH);
             K && ((ICmpInst::getStrictPredicate(P) == ICmpInst::ICMP_UGT &&
                    K->isZero()) ||
                   (ICmpInst::getStrictPredicate(P) == ICmpInst::ICMP_ULT &&
                    K->isMinusOne()))) {
    // hi >u 0 is hi != 0 (hi <u FFFFH, hi != FFFFH): the low words next.
    B.CreateCondBr(B.CreateICmp(ICmpInst::getStrictPredicate(P), XH, YH), T,
                   Low);
    IRBuilder<> BL(Low);
    BL.CreateCondBr(BL.CreateICmp(ICmpInst::getUnsignedPredicate(P), XL, YL),
                    T, F);
    for (PHINode &Phi : T->phis())
      Phi.addIncoming(Phi.getIncomingValueForBlock(BB), Low);
    for (PHINode &Phi : F->phis())
      Phi.setIncomingBlock(Phi.getBasicBlockIndex(BB), Low);
  } else {
    BasicBlock *Ne = BasicBlock::Create(Ctx, "", Fn, Low);
    B.CreateCondBr(B.CreateICmp(ICmpInst::getStrictPredicate(P), XH, YH), T,
                   Ne);
    IRBuilder<> BN(Ne);
    BN.CreateCondBr(BN.CreateICmpNE(XH, YH), F, Low);
    IRBuilder<> BL(Low);
    BL.CreateCondBr(BL.CreateICmp(ICmpInst::getUnsignedPredicate(P), XL, YL),
                    T, F);
    for (PHINode &Phi : T->phis())
      Phi.addIncoming(Phi.getIncomingValueForBlock(BB), Low);
    for (PHINode &Phi : F->phis()) {
      Value *In = Phi.getIncomingValueForBlock(BB);
      Phi.setIncomingBlock(Phi.getBasicBlockIndex(BB), Ne);
      Phi.addIncoming(In, Low);
    }
  }
  Br->eraseFromParent();
  C->eraseFromParent();
  return true;
}

bool C166WideCompares::runOnFunction(Function &F) {
  if (skipFunction(F))
    return false;
  const DataLayout &DL = F.getDataLayout();
  bool Changed = false;
  SmallVector<ICmpInst *, 8> Cmps;
  for (BasicBlock &BB : F)
    for (Instruction &I : BB)
      if (auto *C = dyn_cast<ICmpInst>(&I))
        if (C->getOperand(0)->getType()->isIntegerTy(32))
          Cmps.push_back(C);
  SmallVector<std::pair<ICmpInst *, BranchInst *>, 4> Branches;
  for (ICmpInst *C : Cmps) {
    // Assumptions stay as they are (C166DivL reads q <u 65536).
    if (any_of(C->users(), [](User *U) { return isa<AssumeInst>(U); }))
      continue;
    if (Value *N = highWordCompare(C, DL)) {
      N->takeName(C);
      C->replaceAllUsesWith(N);
      C->eraseFromParent();
      Changed = true;
      continue;
    }
    if (!C->hasOneUse())
      continue;
    Instruction *U = C->user_back();
    if (U->getParent() != C->getParent())
      continue;
    // x + (a < b): x + 1 or x, chosen by a branch below. (A 0/1 from
    // a 32-bit compare costs both word compares and a value.)
    if ((isa<ZExtInst>(U) || isa<SExtInst>(U)) && U->hasOneUse() &&
        U->user_back()->getParent() == U->getParent()) {
      auto *A = dyn_cast<BinaryOperator>(U->user_back());
      if (A && (A->getOpcode() == Instruction::Add ||
                (A->getOpcode() == Instruction::Sub && A->getOperand(1) == U))) {
        Value *X = A->getOperand(A->getOperand(0) == U ? 1 : 0);
        int Step = (isa<ZExtInst>(U) ? 1 : -1) *
                   (A->getOpcode() == Instruction::Add ? 1 : -1);
        IRBuilder<> IB(A);
        Value *Sel = IB.CreateSelect(
            C, IB.CreateAdd(X, ConstantInt::get(X->getType(), Step, true)), X);
        Sel->takeName(A);
        A->replaceAllUsesWith(Sel);
        A->eraseFromParent();
        U->eraseFromParent();
        U = cast<Instruction>(Sel);
      }
    }
    // A select on it: a branch (as a select is anyway), split below.
    if (auto *SI = dyn_cast<SelectInst>(U); SI && SI->getCondition() == C) {
      Instruction *ThenTerm = nullptr, *ElseTerm = nullptr;
      SplitBlockAndInsertIfThenElse(C, SI->getIterator(), &ThenTerm,
                                    &ElseTerm);
      PHINode *P = PHINode::Create(SI->getType(), 2, "",
                                   SI->getParent()->begin());
      P->addIncoming(SI->getTrueValue(), ThenTerm->getParent());
      P->addIncoming(SI->getFalseValue(), ElseTerm->getParent());
      P->takeName(SI);
      SI->replaceAllUsesWith(P);
      SI->eraseFromParent();
      U = C->user_back();
      Changed = true;
    }
    if (auto *Br = dyn_cast<BranchInst>(U))
      if (Br->isConditional() && Br->getParent() == C->getParent())
        Branches.push_back({C, Br});
  }
  for (auto [C, Br] : Branches)
    Changed |= splitBranch(C, Br);
  return Changed;
}

FunctionPass *llvm::createC166WideCompares() { return new C166WideCompares(); }
