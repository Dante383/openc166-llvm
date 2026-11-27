//===-- C166FrameLowering.cpp - C166 frame lowering -----------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "C166FrameLowering.h"
#include "C166.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineFunction.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/TargetInstrInfo.h"
#include "llvm/CodeGen/TargetSubtargetInfo.h"

using namespace llvm;

/// Bytes the prologue subtracts from R0 after pushing the saved registers.
static uint64_t localBytes(const MachineFunction &MF) {
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  return MFI.getStackSize() - 2 * MFI.getCalleeSavedInfo().size();
}

void C166FrameLowering::emitPrologue(MachineFunction &MF,
                                     MachineBasicBlock &MBB) const {
  uint64_t Bytes = localBytes(MF);
  if (!Bytes)
    return;
  const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
  MachineBasicBlock::iterator I = MBB.begin();
  while (I != MBB.end() && I->getFlag(MachineInstr::FrameSetup))
    ++I;
  DebugLoc DL;
  BuildMI(MBB, I, DL, TII.get(C166::SUBri), C166::R0)
      .addReg(C166::R0)
      .addImm(Bytes)
      .setMIFlag(MachineInstr::FrameSetup);
}

void C166FrameLowering::emitEpilogue(MachineFunction &MF,
                                     MachineBasicBlock &MBB) const {
  uint64_t Bytes = localBytes(MF);
  if (!Bytes)
    return;
  const TargetInstrInfo &TII = *MF.getSubtarget().getInstrInfo();
  MachineBasicBlock::iterator I = MBB.getFirstTerminator();
  while (I != MBB.begin() &&
         std::prev(I)->getFlag(MachineInstr::FrameDestroy))
    --I;
  DebugLoc DL = I != MBB.end() ? I->getDebugLoc() : DebugLoc();
  BuildMI(MBB, I, DL, TII.get(C166::ADDri), C166::R0)
      .addReg(C166::R0)
      .addImm(Bytes)
      .setMIFlag(MachineInstr::FrameDestroy);
}

// Saved highest first and restored lowest first, as TASKING does
// (R9, R8, R7, R6 ... R6, R7, R8, R9).
bool C166FrameLowering::spillCalleeSavedRegisters(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator MI,
    ArrayRef<CalleeSavedInfo> CSI, const TargetRegisterInfo *TRI) const {
  const TargetInstrInfo &TII = *MBB.getParent()->getSubtarget().getInstrInfo();
  DebugLoc DL = MI != MBB.end() ? MI->getDebugLoc() : DebugLoc();
  for (const CalleeSavedInfo &I : llvm::reverse(CSI)) {
    MBB.addLiveIn(I.getReg());
    BuildMI(MBB, MI, DL, TII.get(C166::PUSHU))
        .addReg(I.getReg(), RegState::Kill)
        .setMIFlag(MachineInstr::FrameSetup);
  }
  return true;
}

bool C166FrameLowering::restoreCalleeSavedRegisters(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator MI,
    MutableArrayRef<CalleeSavedInfo> CSI, const TargetRegisterInfo *TRI) const {
  const TargetInstrInfo &TII = *MBB.getParent()->getSubtarget().getInstrInfo();
  DebugLoc DL = MI != MBB.end() ? MI->getDebugLoc() : DebugLoc();
  for (const CalleeSavedInfo &I : CSI)
    BuildMI(MBB, MI, DL, TII.get(C166::POPU), I.getReg())
        .setMIFlag(MachineInstr::FrameDestroy);
  return true;
}

// The outgoing argument area is part of the frame, so the call frame
// pseudo instructions have nothing to do.
MachineBasicBlock::iterator C166FrameLowering::eliminateCallFramePseudoInstr(
    MachineFunction &MF, MachineBasicBlock &MBB,
    MachineBasicBlock::iterator I) const {
  return MBB.erase(I);
}
