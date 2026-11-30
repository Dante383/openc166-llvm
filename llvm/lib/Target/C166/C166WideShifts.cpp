//===-- C166WideShifts.cpp - 32-bit shifts by a variable count inline -----===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A 32-bit shift by a count that is not a constant would otherwise call
// ___ashlsi3, ___lshrsi3 or ___ashrsi3, which code built without the C
// runtime (a firmware image) does not have. It becomes a branch on bit 4
// of the count, with the two words shifted by 16-bit shifts:
//
//   lshr:  n < 16:  lo = lo >> n | hi << (16 - n),  hi = hi >> n
//          n >= 16: lo = hi >> (n - 16),            hi = 0
//
// (shl and ashr alike). SHL/SHR/ASHR use the low four bits of the count,
// so n - 16 is n itself and 16 - n is NEG n; for a count that may be 0 the
// bits that cross between the words come from a funnel shift, which is
// right for 0 too. Where the known bits of the count settle bit 4, there is
// no branch.
//
//===----------------------------------------------------------------------===//

#include "C166.h"
#include "llvm/Analysis/AssumptionCache.h"
#include "llvm/Analysis/ValueTracking.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/PatternMatch.h"
#include "llvm/Pass.h"
#include "llvm/Support/KnownBits.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"

using namespace llvm;
using namespace llvm::PatternMatch;

namespace {

class C166WideShifts : public FunctionPass {
public:
  static char ID;
  C166WideShifts() : FunctionPass(ID) {}
  StringRef getPassName() const override {
    return "C166 32-bit shifts by a variable count inline";
  }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.addRequired<AssumptionCacheTracker>();
  }
  bool runOnFunction(Function &F) override;
};

} // namespace

char C166WideShifts::ID = 0;

/// The words of a shift by N, where N < 16 (Small) or N >= 16; NonZero:
/// N is known not to be 0.
static std::pair<Value *, Value *> shiftWords(IRBuilder<> &B, unsigned Opc,
                                              Value *Lo, Value *Hi, Value *N,
                                              bool Small, bool NonZero) {
  Type *I16 = B.getInt16Ty();
  if (!Small) {
    // The count's low four bits are what the instructions use.
    Value *M = B.CreateAnd(N, 15);
    switch (Opc) {
    case Instruction::Shl:
      return {ConstantInt::get(I16, 0), B.CreateShl(Lo, M)};
    case Instruction::LShr:
      return {B.CreateLShr(Hi, M), ConstantInt::get(I16, 0)};
    default:
      return {B.CreateAShr(Hi, M), B.CreateAShr(Hi, 15)};
    }
  }
  // 16 - N, for a count of 16 - X (16 - _prior(x)) X itself: the blocks
  // are selected apart, so the DAG would not see that.
  auto Rest = [&]() -> Value * {
    Value *X;
    if (match(N, m_Sub(m_SpecificInt(16), m_Value(X))))
      return X;
    return B.CreateSub(B.getInt16(16), N);
  };
  if (Opc == Instruction::Shl) {
    Value *Cross =
        NonZero ? B.CreateOr(B.CreateShl(Hi, N), B.CreateLShr(Lo, Rest()))
                : B.CreateIntrinsic(Intrinsic::fshl, {I16}, {Hi, Lo, N});
    return {B.CreateShl(Lo, N), Cross};
  }
  Value *Cross =
      NonZero ? B.CreateOr(B.CreateLShr(Lo, N), B.CreateShl(Hi, Rest()))
              : B.CreateIntrinsic(Intrinsic::fshr, {I16}, {Hi, Lo, N});
  return {Cross, Opc == Instruction::LShr ? B.CreateLShr(Hi, N)
                                          : B.CreateAShr(Hi, N)};
}

bool C166WideShifts::runOnFunction(Function &F) {
  const DataLayout &DL = F.getDataLayout();
  AssumptionCache &AC =
      getAnalysis<AssumptionCacheTracker>().getAssumptionCache(F);
  SmallVector<BinaryOperator *, 4> Shifts;
  for (Instruction &I : instructions(F))
    if (auto *BO = dyn_cast<BinaryOperator>(&I))
      if (BO->isShift() && BO->getType()->isIntegerTy(32) &&
          !isa<Constant>(BO->getOperand(1)))
        Shifts.push_back(BO);

  for (BinaryOperator *SI : Shifts) {
    unsigned Opc = SI->getOpcode();
    Value *V = SI->getOperand(0), *Amt = SI->getOperand(1);
    SimplifyQuery Q(DL, nullptr, &AC, SI);
    KnownBits K = computeKnownBits(Amt, Q);
    // A count of 32 or more is poison: only bits 0..4 count.
    bool KnownSmall = K.Zero[4], KnownBig = K.One[4];

    IRBuilder<> B(SI);
    Value *N = Amt;
    if (auto *Z = dyn_cast<ZExtInst>(Amt);
        Z && Z->getSrcTy()->isIntegerTy(16))
      N = Z->getOperand(0);
    else
      N = B.CreateTrunc(Amt, B.getInt16Ty());
    Value *Lo = B.CreateTrunc(V, B.getInt16Ty());
    Value *Hi = B.CreateTrunc(B.CreateLShr(V, 16), B.getInt16Ty());
    // Within the small side the count is below 16; whether it can be 0 is
    // known from the count as a whole (16 - _prior(x) is 1..16).
    bool NonZero = isKnownNonZero(Amt, Q);

    Value *RLo, *RHi;
    if (KnownSmall || KnownBig) {
      std::tie(RLo, RHi) = shiftWords(B, Opc, Lo, Hi, N, KnownSmall, NonZero);
    } else {
      Value *Big = B.CreateICmpNE(B.CreateAnd(N, 16), B.getInt16(0));
      Instruction *ThenTerm = nullptr, *ElseTerm = nullptr;
      SplitBlockAndInsertIfThenElse(Big, SI->getIterator(), &ThenTerm,
                                    &ElseTerm);
      IRBuilder<> BT(ThenTerm), BE(ElseTerm);
      auto [BLo, BHi] = shiftWords(BT, Opc, Lo, Hi, N, false, NonZero);
      auto [SLo, SHi] = shiftWords(BE, Opc, Lo, Hi, N, true, NonZero);
      B.SetInsertPoint(SI);
      PHINode *PL = B.CreatePHI(B.getInt16Ty(), 2);
      PL->addIncoming(BLo, ThenTerm->getParent());
      PL->addIncoming(SLo, ElseTerm->getParent());
      PHINode *PH = B.CreatePHI(B.getInt16Ty(), 2);
      PH->addIncoming(BHi, ThenTerm->getParent());
      PH->addIncoming(SHi, ElseTerm->getParent());
      RLo = PL;
      RHi = PH;
    }
    // After the split, SI heads the join block, behind the PHIs.
    B.SetInsertPoint(SI);
    Value *R = B.CreateOr(B.CreateZExt(RLo, B.getInt32Ty()),
                          B.CreateShl(B.CreateZExt(RHi, B.getInt32Ty()), 16));
    R->takeName(SI);
    SI->replaceAllUsesWith(R);
    SI->eraseFromParent();
  }
  return !Shifts.empty();
}

FunctionPass *llvm::createC166WideShifts() { return new C166WideShifts(); }
