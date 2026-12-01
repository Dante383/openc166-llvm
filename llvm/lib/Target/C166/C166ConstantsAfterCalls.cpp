//===-- C166ConstantsAfterCalls.cpp - Constants loaded again after calls --===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A constant used both before and after a call is one MOV Rn, #data16 shared
// by all its uses, which keeps it in a register the call preserves (R6-R9):
// a save and restore of that register, and a MOV per use. MOV Rn, #data16 is
// as long as a save, so the constant is loaded again after the call instead
// (compiler issue 36):
//
//   MOV [-R0], R6               MOV R12, #420
//   MOV R6, #420                MOV R13, #1
//   MOV R12, R6         ->      CALLS _w
//   CALLS _w                    MOV R12, #420
//   MOV R12, R6                 CALLS _s
//   CALLS _s
//   MOV R6, [R0+]
//
// Greedy register allocation rematerializes a constant only when it spills
// or splits it, which it doesn't for a range in one block that a free
// callee-saved register takes. Here, before register allocation (in SSA
// form): a use after a call in its block, or in another block, gets a copy
// of the MOV after the last call before it (or at the top of its block).
//
//===----------------------------------------------------------------------===//

#include "C166.h"
#include "C166InstrInfo.h"
#include "C166Subtarget.h"
#include "MCTargetDesc/C166MCTargetDesc.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/Support/CommandLine.h"

using namespace llvm;

namespace {

class C166ConstantsAfterCalls : public MachineFunctionPass {
public:
  static char ID;
  C166ConstantsAfterCalls() : MachineFunctionPass(ID) {}
  StringRef getPassName() const override {
    return "C166 constants loaded again after calls";
  }
  bool runOnMachineFunction(MachineFunction &MF) override;
};

} // namespace

char C166ConstantsAfterCalls::ID = 0;

static cl::opt<bool> Enable("c166-constants-after-calls", cl::Hidden,
                            cl::init(true),
                            cl::desc("Load constants again after calls"));

/// The point after the last call before I in its block, or its block's
/// first non-PHI if there is none; null if there is no call before I and
/// I is in Def's block (no call in between).
static MachineBasicBlock::iterator afterCall(MachineInstr &I,
                                             MachineInstr &Def,
                                             bool &Crosses) {
  MachineBasicBlock *B = I.getParent();
  bool SameBlock = B == Def.getParent();
  for (auto It = I.getIterator(); It != B->begin();) {
    --It;
    if (SameBlock && &*It == &Def)
      break;
    if (It->isCall()) {
      Crosses = true;
      return std::next(It);
    }
  }
  if (SameBlock)
    return B->end();
  // Another block: the def's block calls after the def, or this one before
  // the use's run of call-free instructions (the top of it here).
  for (auto It = std::next(Def.getIterator()); It != Def.getParent()->end();
       ++It)
    if (It->isCall())
      Crosses = true;
  return B->getFirstNonPHI();
}

bool C166ConstantsAfterCalls::runOnMachineFunction(MachineFunction &MF) {
  MachineRegisterInfo &MRI = MF.getRegInfo();
  if (!Enable || !MRI.isSSA())
    return false;
  // Only where something is called.
  bool HasCall = false;
  for (MachineBasicBlock &B : MF)
    for (MachineInstr &I : B)
      HasCall |= I.isCall();
  if (!HasCall)
    return false;
  SmallVector<MachineInstr *, 16> Consts;
  for (MachineBasicBlock &B : MF)
    for (MachineInstr &I : B)
      if (I.getOpcode() == C166::MOVri && I.getOperand(0).getReg().isVirtual())
        Consts.push_back(&I);
  bool Changed = false;
  for (MachineInstr *Def : Consts) {
    Register R = Def->getOperand(0).getReg();
    // One copy per insertion point.
    DenseMap<MachineInstr *, Register> AtPoint;
    DenseMap<MachineBasicBlock *, Register> AtEnd;
    SmallVector<MachineOperand *, 8> Uses;
    for (MachineOperand &U : MRI.use_nodbg_operands(R))
      Uses.push_back(&U);
    for (MachineOperand *U : Uses) {
      MachineInstr &UI = *U->getParent();
      if (UI.isPHI() || U->isTied() || U->getSubReg())
        continue;
      bool Crosses = false;
      MachineBasicBlock::iterator At = afterCall(UI, *Def, Crosses);
      if (!Crosses)
        continue;
      MachineBasicBlock *B = UI.getParent();
      Register &New = At == B->end() ? AtEnd[B] : AtPoint[&*At];
      if (!New) {
        New = MRI.createVirtualRegister(MRI.getRegClass(R));
        MachineInstr *C = MF.CloneMachineInstr(Def);
        C->getOperand(0).setReg(New);
        B->insert(At, C);
      }
      U->setReg(New);
      Changed = true;
    }
    if (MRI.use_nodbg_empty(R))
      Def->eraseFromParent();
  }
  return Changed;
}

FunctionPass *llvm::createC166ConstantsAfterCalls() {
  return new C166ConstantsAfterCalls();
}
