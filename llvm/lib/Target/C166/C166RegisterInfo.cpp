//===-- C166RegisterInfo.cpp - C166 register information -===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "C166RegisterInfo.h"
#include "C166.h"
#include "C166FrameLowering.h"
#include "llvm/ADT/BitVector.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/Support/ErrorHandling.h"

using namespace llvm;

#define GET_REGINFO_TARGET_DESC
#include "C166GenRegisterInfo.inc"

C166RegisterInfo::C166RegisterInfo() : C166GenRegisterInfo(0) {}

const MCPhysReg *
C166RegisterInfo::getCalleeSavedRegs(const MachineFunction *MF) const {
  return CSR_C166_SaveList;
}

const uint32_t *C166RegisterInfo::getCallPreservedMask(const MachineFunction &,
                                                       CallingConv::ID) const {
  return CSR_C166_RegMask;
}

BitVector C166RegisterInfo::getReservedRegs(const MachineFunction &MF) const {
  BitVector Reserved(getNumRegs());
  Reserved.set(C166::R0);  // user stack pointer
  Reserved.set(C166::PSW);
  return Reserved;
}

bool C166RegisterInfo::eliminateFrameIndex(MachineBasicBlock::iterator II,
                                           int SPAdj, unsigned FIOperandNum,
                                           RegScavenger *RS) const {
  report_fatal_error("C166: stack frames are not supported yet");
}

Register C166RegisterInfo::getFrameRegister(const MachineFunction &) const {
  return C166::R0;
}
