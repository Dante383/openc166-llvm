//===-- C166DivL.cpp - 32 / 16-bit divisions as DIVL/DIVLU ----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// DIVLU/DIVL divide a 32-bit MDH:MDL by a 16-bit register, leaving the
// quotient in MDL and the remainder in MDH, when the quotient fits 16 bits.
// c166.h writes _divu32(x, y) as x / y with that assumed:
//
//   %q = udiv i32 %x, %y32          ; %y32 = zext i16 %y
//   %c = icmp ult i32 %q, 65536
//   call void @llvm.assume(i1 %c)
//
// (_div32: -32768 <= q <= 32767; _modu32 and _mod32 take x % y the same
// way). A division or remainder of a 32-bit value by a 16-bit one whose
// quotient an assumption bounds so becomes a call to __c166_divlu_q
// (_r, and __c166_divl_q/_r signed), which LowerCall turns into one
// C166ISD::DIVL node: a quotient and a remainder of the same operands share
// it, and nothing in the C runtime is called. Without the assumption (at
// -O0, where the values go through memory) the division stays a library
// call, which gives the same result whenever the quotient fits.
//
//===----------------------------------------------------------------------===//

#include "C166.h"
#include "llvm/Analysis/AssumptionCache.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/IR/ConstantRange.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/Pass.h"

using namespace llvm;
using namespace llvm::PatternMatch;

namespace {

class C166DivL : public FunctionPass {
public:
  static char ID;
  C166DivL() : FunctionPass(ID) {}
  StringRef getPassName() const override {
    return "C166 32 / 16-bit divisions as DIVL/DIVLU";
  }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.addRequired<AssumptionCacheTracker>();
    AU.addRequired<DominatorTreeWrapperPass>();
  }
  bool runOnFunction(Function &F) override;
};

} // namespace

char C166DivL::ID = 0;

/// The 16-bit divisor that D extends (or a constant that fits), or null.
static Value *divisor16(Value *D, bool Signed, IRBuilder<> &B) {
  Value *Y;
  if (Signed ? match(D, m_SExt(m_Value(Y))) : match(D, m_ZExt(m_Value(Y))))
    return Y->getType()->isIntegerTy(16) ? Y : nullptr;
  if (auto *C = dyn_cast<ConstantInt>(D)) {
    const APInt &V = C->getValue();
    if (Signed ? V.isSignedIntN(16) : V.isIntN(16))
      return B.getInt16(V.trunc(16).getZExtValue());
  }
  return nullptr;
}

/// Whether an assumption valid at CxtI bounds Q to 0..65535 (Signed:
/// -32768..32767).
static bool quotientFits(Value *Q, bool Signed, Instruction *CxtI,
                         AssumptionCache &AC, DominatorTree &DT) {
  ConstantRange Want =
      Signed ? ConstantRange(APInt(32, -32768, true), APInt(32, 32768))
             : ConstantRange(APInt(32, 0), APInt(32, 65536));
  // Known without the assumption (which InstCombine then drops): (p >> 1)
  // / (d | 8000H) is below 10000H.
  SimplifyQuery SQ(CxtI->getDataLayout(), &DT, &AC, CxtI);
  if (Signed ? ComputeNumSignBits(Q, SQ.DL, &AC, CxtI, &DT) > 16
             : computeKnownBits(Q, SQ).countMinLeadingZeros() >= 16)
    return true;
  // Bounds from several assumptions (q >= -32768, q <= 32767) together.
  ConstantRange Got = ConstantRange::getFull(32);
  for (auto &AV : AC.assumptionsFor(Q)) {
    auto *A = dyn_cast_or_null<AssumeInst>(AV.Assume);
    if (!A || !isValidAssumeForContext(A, CxtI, &DT))
      continue;
    CmpPredicate Pred;
    Value *L;
    const APInt *C;
    if (!match(A->getArgOperand(0), m_ICmp(Pred, m_Value(L), m_APInt(C))))
      continue;
    // Q itself, or Q + K (InstCombine's form of a two-sided bound).
    const APInt *K = nullptr;
    if (L != Q && !match(L, m_Add(m_Specific(Q), m_APInt(K))))
      continue;
    ConstantRange R = ConstantRange::makeExactICmpRegion(Pred, *C);
    if (K)
      R = R.subtract(*K);
    Got = Got.intersectWith(R);
    if (Want.contains(Got))
      return true;
  }
  return false;
}

/// The division (x / y, x 32 bits) whose 16-bit quotient V times its
/// divisor is, as c166.h's _modu32 and _mod32 write x % y (x - q * y in 16
/// bits, which InstCombine may reassociate with what is added to it).
static BinaryOperator *productOf(Value *V) {
  Value *Q, *Y;
  if (!match(V, m_c_Mul(m_Trunc(m_Value(Q)), m_Value(Y))))
    return nullptr;
  auto *Div = dyn_cast<BinaryOperator>(Q);
  if (!Div || !Div->getType()->isIntegerTy(32))
    return nullptr;
  bool Signed = Div->getOpcode() == Instruction::SDiv;
  if (!Signed && Div->getOpcode() != Instruction::UDiv)
    return nullptr;
  // y extended, or the same constant.
  Value *D = Div->getOperand(1);
  if (Signed ? match(D, m_SExt(m_Specific(Y)))
             : match(D, m_ZExt(m_Specific(Y))))
    return Div;
  auto *CD = dyn_cast<ConstantInt>(D);
  auto *CY = dyn_cast<ConstantInt>(Y);
  if (CD && CY && CD->getValue().trunc(16) == CY->getValue())
    return Div;
  return nullptr;
}

namespace {
/// A value to take from one DIVL/DIVLU of X by Y.
struct Job {
  enum Kind { Quotient, Remainder, Product } K;
  Instruction *I;
  Value *X, *Y;
  bool Signed;
};
} // namespace

bool C166DivL::runOnFunction(Function &F) {
  AssumptionCache &AC =
      getAnalysis<AssumptionCacheTracker>().getAssumptionCache(F);
  DominatorTree &DT = getAnalysis<DominatorTreeWrapperPass>().getDomTree();
  Module &M = *F.getParent();

  // Everything is checked before anything changes: a remainder finds its
  // quotient's bound through the division.
  SmallVector<Job, 8> Jobs;
  for (Instruction &Inst : instructions(F)) {
    auto *I = dyn_cast<BinaryOperator>(&Inst);
    if (!I)
      continue;
    IRBuilder<> B(I);
    // q * y in 16 bits, q = x / y: x - (the remainder), the remainder in
    // MDH after the division.
    if (I->getType()->isIntegerTy(16)) {
      BinaryOperator *Div = productOf(I);
      if (!Div)
        continue;
      bool Signed = Div->getOpcode() == Instruction::SDiv;
      Value *Y = divisor16(Div->getOperand(1), Signed, B);
      if (Y && quotientFits(Div, Signed, I, AC, DT))
        Jobs.push_back({Job::Product, I, Div->getOperand(0), Y, Signed});
      continue;
    }
    unsigned Opc = I->getOpcode();
    if (!I->getType()->isIntegerTy(32) ||
        (Opc != Instruction::UDiv && Opc != Instruction::URem &&
         Opc != Instruction::SDiv && Opc != Instruction::SRem))
      continue;
    bool Signed = Opc == Instruction::SDiv || Opc == Instruction::SRem;
    bool Rem = Opc == Instruction::URem || Opc == Instruction::SRem;
    Value *X = I->getOperand(0), *D = I->getOperand(1);
    Value *Y = divisor16(D, Signed, B);
    if (!Y)
      continue;
    // The quotient whose bound counts: I itself, or the division of the
    // same operands a remainder goes with.
    Value *Q = nullptr;
    if (!Rem) {
      Q = I;
    } else {
      for (User *U : X->users())
        if (auto *Div = dyn_cast<BinaryOperator>(U))
          if (Div->getOpcode() ==
                  (Signed ? Instruction::SDiv : Instruction::UDiv) &&
              Div->getOperand(0) == X && Div->getOperand(1) == D) {
            Q = Div;
            break;
          }
    }
    if (Q && quotientFits(Q, Signed, I, AC, DT))
      Jobs.push_back({Rem ? Job::Remainder : Job::Quotient, I, X, Y, Signed});
  }

  for (const Job &J : Jobs) {
    IRBuilder<> B(J.I);
    bool Quot = J.K == Job::Quotient;
    std::string Name = std::string(J.Signed ? "__c166_divl" : "__c166_divlu") +
                       (Quot ? "_q" : "_r");
    FunctionCallee Callee = M.getOrInsertFunction(
        Name, FunctionType::get(B.getInt16Ty(),
                                {B.getInt32Ty(), B.getInt16Ty()}, false));
    if (auto *Fn = dyn_cast<Function>(Callee.getCallee())) {
      Fn->setDoesNotThrow();
      Fn->setDoesNotAccessMemory();
      Fn->setWillReturn();
    }
    CallInst *Call = B.CreateCall(Callee, {J.X, J.Y});
    Call->setDoesNotThrow();
    Call->setDoesNotAccessMemory();
    Value *R;
    if (J.K == Job::Product) {
      // a - q * y where a is x or x + z: the remainder, or z + it (x
      // cancels); otherwise x - the remainder in q * y's place.
      Value *Z;
      Instruction *S = J.I->hasOneUse() ? J.I->user_back() : nullptr;
      if (S && match(S, m_Sub(m_Value(), m_Specific(J.I)))) {
        Value *A = S->getOperand(0);
        Value *New = nullptr;
        if (match(A, m_Trunc(m_Specific(J.X))))
          New = Call;
        else if (A->hasOneUse() &&
                 match(A, m_c_Add(m_Trunc(m_Specific(J.X)), m_Value(Z))))
          New = IRBuilder<>(S).CreateAdd(Z, Call);
        if (New) {
          S->replaceAllUsesWith(New);
          New->takeName(S);
          S->eraseFromParent();
          if (A->use_empty())
            cast<Instruction>(A)->eraseFromParent();
          continue;
        }
      }
      R = B.CreateSub(B.CreateTrunc(J.X, B.getInt16Ty()), Call);
    } else if (J.Signed) {
      R = B.CreateSExt(Call, J.I->getType());
    } else {
      R = B.CreateZExt(Call, J.I->getType());
    }
    R->takeName(J.I);
    J.I->replaceAllUsesWith(R);
  }
  // The divisions replaced (their assumptions now use the extended call),
  // and products whose subtraction went.
  for (const Job &J : Jobs)
    if (J.I->use_empty())
      J.I->eraseFromParent();
  return !Jobs.empty();
}

FunctionPass *llvm::createC166DivL() { return new C166DivL(); }
