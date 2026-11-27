//===-- C166InstrInfo.h - C166 instruction information -===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_C166_C166INSTRINFO_H
#define LLVM_LIB_TARGET_C166_C166INSTRINFO_H

#include "C166RegisterInfo.h"
#include "llvm/CodeGen/TargetInstrInfo.h"

#define GET_INSTRINFO_HEADER
#include "C166GenInstrInfo.inc"

namespace llvm {

class C166Subtarget;

class C166InstrInfo : public C166GenInstrInfo {
  const C166RegisterInfo RI;
  virtual void anchor();

public:
  explicit C166InstrInfo(const C166Subtarget &STI);

  const C166RegisterInfo &getRegisterInfo() const { return RI; }

  void copyPhysReg(MachineBasicBlock &MBB, MachineBasicBlock::iterator I,
                   const DebugLoc &DL, Register DestReg, Register SrcReg,
                   bool KillSrc, bool RenamableDest = false,
                   bool RenamableSrc = false) const override;
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_C166_C166INSTRINFO_H
