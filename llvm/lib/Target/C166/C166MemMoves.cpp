//===-- C166MemMoves.cpp - Loads straight into stores as one move ---------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// The C166 moves memory to memory through two pointers: MOV [Rd], [Rs] and
// MOV [Rd], [Rs+] (and MOVB). A load into a register that only the store
// straight after reads becomes one, as a copy loop's
//
//   MOVB RL4, [R13+] / MOVB [R12], RL4   ->   MOVB [R12], [R13+]
//
// After register allocation: the register must be dead after the store
// (no read before a write that covers it, nor live into a successor).
//
//===----------------------------------------------------------------------===//

#include "C166.h"
#include "C166InstrInfo.h"
#include "C166Subtarget.h"
#include "MCTargetDesc/C166MCTargetDesc.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"

using namespace llvm;

namespace {

class C166MemMoves : public MachineFunctionPass {
public:
  static char ID;
  C166MemMoves() : MachineFunctionPass(ID) {}
  StringRef getPassName() const override {
    return "C166 loads straight into stores as one move";
  }
  bool runOnMachineFunction(MachineFunction &MF) override;
};

} // namespace

char C166MemMoves::ID = 0;

/// Whether R (or a part of it) is read after I before all of it is written,
/// in I's block or out of it.
static bool readAfter(MachineBasicBlock::iterator I, MCRegister R,
                      const TargetRegisterInfo *TRI) {
  MachineBasicBlock &MBB = *I->getParent();
  for (auto J = std::next(I); J != MBB.end(); ++J) {
    if (J->isDebugInstr())
      continue;
    bool Covered = false;
    for (const MachineOperand &MO : J->operands()) {
      if (MO.isRegMask()) {
        if (MO.clobbersPhysReg(R))
          Covered = true;
        continue;
      }
      if (!MO.isReg() || !MO.getReg() || !TRI->regsOverlap(MO.getReg(), R))
        continue;
      if (MO.readsReg())
        return true;
      if (MO.isDef() && TRI->isSuperRegisterEq(R, MO.getReg()))
        Covered = true;
    }
    if (Covered)
      return false;
  }
  for (const MachineBasicBlock *S : MBB.successors())
    for (const auto &LI : S->liveins())
      if (TRI->regsOverlap(LI.PhysReg, R))
        return true;
  return false;
}

bool C166MemMoves::runOnMachineFunction(MachineFunction &MF) {
  const TargetInstrInfo *TII = MF.getSubtarget().getInstrInfo();
  const TargetRegisterInfo *TRI = MF.getSubtarget().getRegisterInfo();
  bool Changed = false;
  for (MachineBasicBlock &MBB : MF) {
    for (auto I = MBB.begin(); I != MBB.end();) {
      MachineInstr &L = *I++;
      unsigned Opc = L.getOpcode();
      bool Byte, PostInc;
      switch (Opc) {
      case C166::MOVrm:   Byte = false; PostInc = false; break;
      case C166::MOVBrm:  Byte = true;  PostInc = false; break;
      case C166::MOVrpi:  Byte = false; PostInc = true;  break;
      case C166::MOVBrpi: Byte = true;  PostInc = true;  break;
      default: continue;
      }
      // the load: Rd, [Rs] (memop: base, 0) or Rd, Rs (written back), [Rs+]
      Register Val = L.getOperand(0).getReg();
      Register Src;
      if (PostInc) {
        Src = L.getOperand(2).getReg();
      } else {
        const MachineOperand &Disp = L.getOperand(2);
        if (!L.getOperand(1).isReg() || !Disp.isImm() || Disp.getImm() != 0)
          continue;
        Src = L.getOperand(1).getReg();
      }
      if (I == MBB.end())
        continue;
      MachineInstr &S = *I;
      if (S.getOpcode() != (Byte ? C166::MOVBmr : C166::MOVmr))
        continue;
      const MachineOperand &SDisp = S.getOperand(1);
      if (!S.getOperand(0).isReg() || !SDisp.isImm() || SDisp.getImm() != 0 ||
          S.getOperand(2).getReg() != Val)
        continue;
      Register Dst = S.getOperand(0).getReg();
      if (!C166::GPRRegClass.contains(Src) || !C166::GPRRegClass.contains(Dst) ||
          TRI->regsOverlap(Dst, Val) || TRI->regsOverlap(Src, Val) ||
          TRI->regsOverlap(Dst, Src))
        continue;
      if (readAfter(S.getIterator(), Val, TRI))
        continue;
      MachineInstrBuilder B;
      if (PostInc)
        B = BuildMI(MBB, S, L.getDebugLoc(),
                    TII->get(Byte ? C166::MOVBmmpi : C166::MOVmmpi), Src)
                .addReg(Dst)
                .addReg(Src);
      else
        B = BuildMI(MBB, S, L.getDebugLoc(),
                    TII->get(Byte ? C166::MOVBmm : C166::MOVmm))
                .addReg(Dst)
                .addReg(Src);
      B.cloneMergedMemRefs({&L, &S});
      I = std::next(S.getIterator());
      L.eraseFromParent();
      S.eraseFromParent();
      Changed = true;
    }
  }
  return Changed;
}

FunctionPass *llvm::createC166MemMoves() { return new C166MemMoves(); }
