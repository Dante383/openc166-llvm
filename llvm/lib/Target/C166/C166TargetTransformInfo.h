//===-- C166TargetTransformInfo.h - C166 specific TTI -----------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The generic cost model, with changes for loop strength reduction.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_C166_C166TARGETTRANSFORMINFO_H
#define LLVM_LIB_TARGET_C166_C166TARGETTRANSFORMINFO_H

#include "C166TargetMachine.h"
#include "llvm/Analysis/TargetTransformInfo.h"
#include "llvm/CodeGen/BasicTTIImpl.h"

namespace llvm {

class C166TTIImpl final : public BasicTTIImplBase<C166TTIImpl> {
  using BaseT = BasicTTIImplBase<C166TTIImpl>;
  friend BaseT;

  const C166Subtarget *ST;
  const C166TargetLowering *TLI;
  bool OptSize;

  const C166Subtarget *getST() const { return ST; }
  const C166TargetLowering *getTLI() const { return TLI; }

public:
  explicit C166TTIImpl(const C166TargetMachine *TM, const Function &F)
      : BaseT(TM, F.getDataLayout()), ST(TM->getSubtargetImpl(F)),
        TLI(ST->getTargetLowering()), OptSize(F.hasOptSize()) {}

  /// Optimising for size (-Os), a call is inlined only where that costs no
  /// code, as -Oz does: a CALLS is one instruction, and a function inlined
  /// at two call sites (whose own copy stays for the others) is all growth.
  /// always_inline and the one call of a static function are inlined still.
  /// The inliner asks the callee's TTI.
  unsigned getInliningThresholdMultiplier() const override {
    return OptSize ? 0 : 1;
  }

  /// Keep a loop as it is where LSR's own cost model finds its solution
  /// worse: with 16 registers and no scaled addressing, a second induction
  /// variable for a value used after the loop costs an add per step.
  bool shouldDropLSRSolutionIfLessProfitable() const override { return true; }

  /// A base add in a loop (a + i, both live on) is a MOV and an ADD on a
  /// two-operand machine; a step of an induction variable is one ADD, and
  /// the one compared at the end of the loop often none (CMPI1/CMPD1). So
  /// after the registers, the instructions per step: each induction
  /// variable stepped, each base add twice and each multiply (a constant
  /// in a register, MUL, MDL) three times; between those, fewer base
  /// adds (issue 50: a + i and b + i in a copy loop). The registers count
  /// one for the
  /// base adds: their sum is a register of its own, which LSR does not
  /// count (i + 60 * m from a loop-invariant i is one register to LSR, a
  /// pointer stepped by 60 and a counter two, but both take three).
  bool isLSRCostLess(const TargetTransformInfo::LSRCost &C1,
                     const TargetTransformInfo::LSRCost &C2) const override {
    auto Steps = [](const TargetTransformInfo::LSRCost &C) {
      return uint64_t(C.AddRecCost) + 2 * uint64_t(C.NumBaseAdds) +
             3 * uint64_t(C.NumIVMuls);
    };
    auto Regs = [](const TargetTransformInfo::LSRCost &C) {
      // in 64 bits: LSR's losing cost is ~0u in every field
      return uint64_t(C.NumRegs) + (C.NumBaseAdds != 0);
    };
    return std::make_tuple(Regs(C1), Steps(C1), C1.NumBaseAdds,
                           C1.AddRecCost, C1.NumIVMuls, C1.ScaleCost,
                           C1.ImmCost, C1.SetupCost) <
           std::make_tuple(Regs(C2), Steps(C2), C2.NumBaseAdds,
                           C2.AddRecCost, C2.NumIVMuls, C2.ScaleCost,
                           C2.ImmCost, C2.SetupCost);
  }

  /// DIVU/DIV leave quotient and remainder in MDL and MDH, and DIVLU/DIVL
  /// (C166DivL: _divu32, _modu32) a 32-bit dividend's: a / and % of the
  /// same operands are one division, not a division and x - q * y.
  bool hasDivRemOp(Type *DataType, bool IsSigned) const override {
    return DataType->isIntegerTy(16) || DataType->isIntegerTy(32);
  }
};

} // namespace llvm

#endif
