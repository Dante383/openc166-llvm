//===-- C166InstrInfo.cpp - C166 instruction information -===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "C166InstrInfo.h"
#include "C166.h"
#include "C166Subtarget.h"
#include "MCTargetDesc/C166CondCode.h"
#include "llvm/CodeGen/MachineFrameInfo.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineMemOperand.h"

using namespace llvm;

#define GET_INSTRINFO_CTOR_DTOR
#include "C166GenInstrInfo.inc"

void C166InstrInfo::anchor() {}

C166InstrInfo::C166InstrInfo(const C166Subtarget &STI)
    : C166GenInstrInfo(STI, RI, C166::ADJCALLSTACKDOWN, C166::ADJCALLSTACKUP),
      RI() {}

void C166InstrInfo::copyPhysReg(MachineBasicBlock &MBB,
                                MachineBasicBlock::iterator I,
                                const DebugLoc &DL, Register DestReg,
                                Register SrcReg, bool KillSrc,
                                bool RenamableDest, bool RenamableSrc) const {
  if (!C166::GPRRegClass.contains(DestReg, SrcReg))
    report_fatal_error("C166: cannot copy between these registers");
  // Moves change the N and Z flags.
  BuildMI(MBB, I, DL, get(C166::MOVrr), DestReg)
      .addReg(SrcReg, getKillRegState(KillSrc))
      ->addRegisterDead(C166::PSW, &RI);
}

static MachineMemOperand *stackMemOperand(MachineBasicBlock &MBB, int FI,
                                          MachineMemOperand::Flags F) {
  MachineFunction &MF = *MBB.getParent();
  const MachineFrameInfo &MFI = MF.getFrameInfo();
  return MF.getMachineMemOperand(MachinePointerInfo::getFixedStack(MF, FI), F,
                                 MFI.getObjectSize(FI),
                                 MFI.getObjectAlign(FI));
}

void C166InstrInfo::storeRegToStackSlot(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator MI, Register SrcReg,
    bool IsKill, int FrameIndex, const TargetRegisterClass *RC, Register VReg,
    MachineInstr::MIFlag Flags) const {
  DebugLoc DL = MI != MBB.end() ? MI->getDebugLoc() : DebugLoc();
  BuildMI(MBB, MI, DL, get(C166::MOVmr))
      .addFrameIndex(FrameIndex)
      .addImm(0)
      .addReg(SrcReg, getKillRegState(IsKill))
      .addMemOperand(
          stackMemOperand(MBB, FrameIndex, MachineMemOperand::MOStore))
      .setMIFlag(Flags)
      ->addRegisterDead(C166::PSW, &RI);
}

void C166InstrInfo::loadRegFromStackSlot(
    MachineBasicBlock &MBB, MachineBasicBlock::iterator MI, Register DestReg,
    int FrameIndex, const TargetRegisterClass *RC, Register VReg,
    unsigned SubReg, MachineInstr::MIFlag Flags) const {
  DebugLoc DL = MI != MBB.end() ? MI->getDebugLoc() : DebugLoc();
  BuildMI(MBB, MI, DL, get(C166::MOVrm), DestReg)
      .addFrameIndex(FrameIndex)
      .addImm(0)
      .addMemOperand(
          stackMemOperand(MBB, FrameIndex, MachineMemOperand::MOLoad))
      .setMIFlag(Flags)
      ->addRegisterDead(C166::PSW, &RI);
}

static bool isCondBranch(unsigned Opc) {
  return Opc == C166::BRCCrr || Opc == C166::BRCCri;
}

// Cond is {opcode, condition, lhs, rhs}.
bool C166InstrInfo::analyzeBranch(MachineBasicBlock &MBB,
                                  MachineBasicBlock *&TBB,
                                  MachineBasicBlock *&FBB,
                                  SmallVectorImpl<MachineOperand> &Cond,
                                  bool AllowModify) const {
  MachineBasicBlock::iterator I = MBB.end();
  while (I != MBB.begin()) {
    --I;
    if (I->isDebugInstr())
      continue;
    if (!isUnpredicatedTerminator(*I))
      break;
    if (!I->isBranch() || I->isIndirectBranch())
      return true;

    if (I->getOpcode() == C166::JMP) {
      MachineBasicBlock *Dest = I->getOperand(0).getMBB();
      if (!AllowModify) {
        TBB = Dest;
        continue;
      }
      while (std::next(I) != MBB.end())
        std::next(I)->eraseFromParent();
      Cond.clear();
      FBB = nullptr;
      if (MBB.isLayoutSuccessor(Dest)) {
        TBB = nullptr;
        I->eraseFromParent();
        I = MBB.end();
        continue;
      }
      TBB = Dest;
      continue;
    }

    assert(isCondBranch(I->getOpcode()) && "unknown branch");
    if (!Cond.empty())
      return true;
    FBB = TBB;
    TBB = I->getOperand(3).getMBB();
    Cond.push_back(MachineOperand::CreateImm(I->getOpcode()));
    Cond.push_back(I->getOperand(2));
    Cond.push_back(I->getOperand(0));
    Cond.push_back(I->getOperand(1));
  }
  return false;
}

unsigned C166InstrInfo::insertBranch(MachineBasicBlock &MBB,
                                     MachineBasicBlock *TBB,
                                     MachineBasicBlock *FBB,
                                     ArrayRef<MachineOperand> Cond,
                                     const DebugLoc &DL,
                                     int *BytesAdded) const {
  assert(TBB && "insertBranch must not be told to insert a fallthrough");
  if (BytesAdded)
    *BytesAdded = 0;
  if (Cond.empty()) {
    BuildMI(&MBB, DL, get(C166::JMP)).addMBB(TBB);
    if (BytesAdded)
      *BytesAdded = 4;
    return 1;
  }
  MachineInstrBuilder MIB = BuildMI(&MBB, DL, get(Cond[0].getImm()))
                                .addReg(Cond[2].getReg());
  if (Cond[3].isReg())
    MIB.addReg(Cond[3].getReg());
  else
    MIB.addImm(Cond[3].getImm());
  MIB.addImm(Cond[1].getImm()).addMBB(TBB);
  unsigned Count = 1;
  if (FBB) {
    BuildMI(&MBB, DL, get(C166::JMP)).addMBB(FBB);
    ++Count;
  }
  if (BytesAdded)
    *BytesAdded = Count == 1 ? 8 : 12;
  return Count;
}

unsigned C166InstrInfo::removeBranch(MachineBasicBlock &MBB,
                                     int *BytesRemoved) const {
  unsigned Count = 0;
  MachineBasicBlock::iterator I = MBB.end();
  while (I != MBB.begin()) {
    --I;
    if (I->isDebugInstr())
      continue;
    if (I->getOpcode() != C166::JMP && !isCondBranch(I->getOpcode()))
      break;
    I->eraseFromParent();
    I = MBB.end();
    ++Count;
  }
  if (BytesRemoved)
    *BytesRemoved = Count * 8;
  return Count;
}

bool C166InstrInfo::reverseBranchCondition(
    SmallVectorImpl<MachineOperand> &Cond) const {
  Cond[1].setImm(C166CC::reverse(Cond[1].getImm()));
  return false;
}
