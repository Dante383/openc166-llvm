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
  switch (Opc) {
  case C166::BRCCrr:
  case C166::BRCCri:
  case C166::JBb:
  case C166::JNBb:
  case C166::JBr:
  case C166::JNBr:
    return true;
  default:
    return false;
  }
}

// Cond is {opcode, the branch's operands except the destination}.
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

    if (!isCondBranch(I->getOpcode()) || !Cond.empty())
      return true;
    FBB = TBB;
    unsigned N = I->getNumExplicitOperands();
    TBB = I->getOperand(N - 1).getMBB();
    Cond.push_back(MachineOperand::CreateImm(I->getOpcode()));
    for (unsigned Op = 0; Op + 1 < N; ++Op)
      Cond.push_back(I->getOperand(Op));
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
  unsigned Count = 0, Bytes = 0;
  if (Cond.empty()) {
    BuildMI(&MBB, DL, get(C166::JMP)).addMBB(TBB);
    Count = 1;
  } else {
    MachineInstrBuilder MIB = BuildMI(&MBB, DL, get(Cond[0].getImm()));
    for (const MachineOperand &Op : Cond.drop_front()) {
      if (Op.isReg())
        MIB.addReg(Op.getReg());
      else
        MIB.add(Op);
    }
    MIB.addMBB(TBB);
    Count = 1;
    if (FBB) {
      BuildMI(&MBB, DL, get(C166::JMP)).addMBB(FBB);
      ++Count;
    }
  }
  for (MachineInstr &MI : llvm::reverse(MBB.terminators())) {
    if (Count == 0)
      break;
    Bytes += getInstSizeInBytes(MI);
    --Count;
  }
  if (BytesAdded)
    *BytesAdded = Bytes;
  return Cond.empty() ? 1 : (FBB ? 2 : 1);
}

unsigned C166InstrInfo::removeBranch(MachineBasicBlock &MBB,
                                     int *BytesRemoved) const {
  unsigned Count = 0, Bytes = 0;
  MachineBasicBlock::iterator I = MBB.end();
  while (I != MBB.begin()) {
    --I;
    if (I->isDebugInstr())
      continue;
    if (I->getOpcode() != C166::JMP && !isCondBranch(I->getOpcode()))
      break;
    Bytes += getInstSizeInBytes(*I);
    I->eraseFromParent();
    I = MBB.end();
    ++Count;
  }
  if (BytesRemoved)
    *BytesRemoved = Bytes;
  return Count;
}

bool C166InstrInfo::reverseBranchCondition(
    SmallVectorImpl<MachineOperand> &Cond) const {
  switch (Cond[0].getImm()) {
  case C166::BRCCrr:
  case C166::BRCCri:
    Cond[3].setImm(C166CC::reverse(Cond[3].getImm()));
    return false;
  case C166::JBb:
    Cond[0].setImm(C166::JNBb);
    return false;
  case C166::JNBb:
    Cond[0].setImm(C166::JBb);
    return false;
  case C166::JBr:
    Cond[0].setImm(C166::JNBr);
    return false;
  case C166::JNBr:
    Cond[0].setImm(C166::JBr);
    return false;
  }
  return true;
}

// Upper bounds: generic JMP and CALL may become the short forms.
unsigned C166InstrInfo::getInstSizeInBytes(const MachineInstr &MI) const {
  switch (MI.getOpcode()) {
  case TargetOpcode::INLINEASM:
  case TargetOpcode::INLINEASM_BR: {
    const MachineFunction &MF = *MI.getMF();
    return getInlineAsmLength(MI.getOperand(0).getSymbolName(),
                              MF.getTarget().getMCAsmInfo());
  }
  case C166::BRCCrr:
    return 2 + 4;
  case C166::BRCCri:
    return 4 + 4;
  case C166::MUL16:
  case C166::MULHS16:
  case C166::MULHU16:
    return 2 + 4;
  case C166::SDIV16:
  case C166::UDIV16:
  case C166::SREM16:
  case C166::UREM16:
    return 4 + 2 + 4;
  case C166::ADD32:
  case C166::SUB32:
    return 2 + 2;
  case C166::ADD32ri:
  case C166::SUB32ri:
    return (MI.getOperand(4).getImm() & 0xFFFF) == 0 ? 4 : 4 + 4;
  case C166::BITLD:
    return 4 + 4;
  case C166::MOVBZrpi:
  case C166::MOVBSrpi:
    return 2 + 2;
  case C166::FLDhw: case C166::FLDfw:
  case C166::FSThw: case C166::FSThb: case C166::FSTfw: case C166::FSTfb:
    return 2 + 2;
  case C166::FLDhbz: case C166::FLDhbs: case C166::FLDfbz: case C166::FLDfbs:
    return 2 + 2 + 2;
  case C166::FLDAhw: case C166::FLDAhbz: case C166::FLDAhbs:
  case C166::FLDAfw: case C166::FLDAfbz: case C166::FLDAfbs:
  case C166::FSTAhw: case C166::FSTAhb: case C166::FSTAfw: case C166::FSTAfb:
    return 4 + 4;
  default:
    return get(MI.getOpcode()).getSize();
  }
}

bool C166InstrInfo::isBranchOffsetInRange(unsigned BranchOpc,
                                          int64_t BrOffset) const {
  switch (BranchOpc) {
  case C166::JBb:
  case C166::JNBb:
  case C166::JBr:
  case C166::JNBr:
    // A signed 8-bit word offset from the next instruction, 4 bytes on;
    // a little margin for the estimate.
    return BrOffset - 4 >= -250 && BrOffset - 4 <= 250;
  default:
    // CMP + generic JMP: openc166 picks the form that reaches.
    return true;
  }
}

MachineBasicBlock *
C166InstrInfo::getBranchDestBlock(const MachineInstr &MI) const {
  return MI.getOperand(MI.getNumExplicitOperands() - 1).getMBB();
}
