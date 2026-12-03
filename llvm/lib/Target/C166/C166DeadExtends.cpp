//===-- C166DeadExtends.cpp - Byte extensions nothing reads the top of ----===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// MOVBZ Rw, RLw (MOVBS) makes the word of a byte: a PHI of a byte read and a
// constant, stored as a byte after the join, keeps it although only RLw is
// read before Rw is written again:
//
//   MOVB RL4, [R5+#1601] / MOVBZ R4, RL4  join: MOVB conf_vs, RL4
//
// After register allocation, an extension of a register into itself whose
// flags nothing reads goes when no path from it reads the high byte (or
// the word) before writing it.
//
//===----------------------------------------------------------------------===//

#include "C166.h"
#include "C166InstrInfo.h"
#include "C166Subtarget.h"
#include "MCTargetDesc/C166MCTargetDesc.h"
#include "C166RegisterInfo.h"
#include "llvm/ADT/SmallPtrSet.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/TargetRegisterInfo.h"

using namespace llvm;

namespace {

class C166DeadExtends : public MachineFunctionPass {
public:
  static char ID;
  C166DeadExtends() : MachineFunctionPass(ID) {}
  StringRef getPassName() const override {
    return "C166 byte extensions nothing reads the top of";
  }
  bool runOnMachineFunction(MachineFunction &MF) override;
};

} // namespace

char C166DeadExtends::ID = 0;

enum class Fate { Read, Dead, Unknown };

/// What the instruction does with W outside its low byte L: reads it (or
/// the flags MOVBZ set, through a word compare), writes all of it first.
enum class ByteKind { None, Byte, Extend };

/// Byte instructions, whose register operands are their low bytes: MOVB,
/// CMPB, ADDB and the like (a write leaves the high byte), and MOVBZ/MOVBS
/// (a write of the whole word from a byte).
static ByteKind byteKind(const MachineInstr &MI, const TargetInstrInfo *TII) {
  StringRef N = TII->getName(MI.getOpcode());
  if (N.starts_with("MOVBZ") || N.starts_with("MOVBS"))
    return ByteKind::Extend;
  for (StringRef P : {"MOVB", "CMPB", "ADDB", "SUBB", "ANDB", "ORB", "XORB",
                      "BRCCB", "NEGB", "CPLB"})
    if (N.starts_with(P))
      return ByteKind::Byte;
  return ByteKind::None;
}

static bool isByteOperand(const MachineInstr &MI, unsigned Idx,
                          const TargetInstrInfo *TII) {
  if (Idx >= MI.getDesc().getNumOperands())
    return false;
  const TargetRegisterClass *RC = TII->getRegClass(MI.getDesc(), Idx);
  return RC == &C166::GPRLRegClass;
}

static Fate fateAt(const MachineInstr &MI, Register W, Register L,
                   const TargetRegisterInfo *TRI) {
  const TargetInstrInfo *TII = MI.getMF()->getSubtarget().getInstrInfo();
  ByteKind Kind = byteKind(MI, TII);
  for (const MachineOperand &O : MI.operands()) {
    if (O.isRegMask() && O.clobbersPhysReg(W))
      continue; // checked after the uses
    if (!O.isReg() || !O.getReg() || !O.readsReg())
      continue;
    if (O.getReg() == L || !TRI->regsOverlap(O.getReg(), W))
      continue;
    // A byte instruction's byte operand (GPRL, printed as its low byte)
    // reads RLw, though Rw is written there after coalescing (MOVB x, R4
    // stores RL4); an address register ([R4+#d], GPR) is a word read.
    if (O.getReg() == W && !O.isImplicit() && Kind != ByteKind::None &&
        isByteOperand(MI, O.getOperandNo(), TII))
      continue;
    return Fate::Read;
  }
  if (MI.isReturn() || MI.isCall() || MI.hasUnmodeledSideEffects())
    for (const MachineOperand &O : MI.operands())
      if (O.isReg() && O.isImplicit() && O.isUse() &&
          TRI->regsOverlap(O.getReg(), W))
        return Fate::Read;
  for (const MachineOperand &O : MI.operands()) {
    if (O.isRegMask() && O.clobbersPhysReg(W))
      return Fate::Dead;
    if (O.isReg() && O.isDef() && !O.getSubReg() &&
        !(Kind == ByteKind::Byte && isByteOperand(MI, O.getOperandNo(), TII)) &&
        TRI->isSuperRegisterEq(W, O.getReg()) && !MI.readsRegister(W, TRI))
      return Fate::Dead;
  }
  if (MI.isReturn())
    return Fate::Dead; // the high byte of a value not returned
  return Fate::Unknown;
}

/// Whether some path from I on reads W's high byte before writing W.
static bool highRead(MachineBasicBlock &MBB, MachineBasicBlock::iterator I,
                     Register W, Register L, const TargetRegisterInfo *TRI,
                     SmallPtrSetImpl<MachineBasicBlock *> &Seen,
                     unsigned &Budget) {
  for (; I != MBB.end(); ++I) {
    if (I->isDebugInstr())
      continue;
    if (!Budget--)
      return true;
    switch (fateAt(*I, W, L, TRI)) {
    case Fate::Read:
      return true;
    case Fate::Dead:
      return false;
    case Fate::Unknown:
      break;
    }
  }
  for (MachineBasicBlock *S : MBB.successors()) {
    bool Live = false;
    for (MCRegAliasIterator A(W, TRI, true); A.isValid() && !Live; ++A)
      Live = S->isLiveIn(*A);
    if (!Live)
      continue;
    if (!Seen.insert(S).second)
      continue;
    if (highRead(*S, S->begin(), W, L, TRI, Seen, Budget))
      return true;
  }
  return false;
}

bool C166DeadExtends::runOnMachineFunction(MachineFunction &MF) {
  if (!MF.getRegInfo().tracksLiveness())
    return false;
  const TargetRegisterInfo *TRI = MF.getSubtarget().getRegisterInfo();
  bool Changed = false;
  for (MachineBasicBlock &MBB : MF)
    for (MachineInstr &MI : make_early_inc_range(MBB)) {
      if (MI.getOpcode() != C166::MOVBZ && MI.getOpcode() != C166::MOVBS)
        continue;
      // (The source is RLw, or Rw itself after coalescing.)
      Register W = MI.getOperand(0).getReg(), S = MI.getOperand(1).getReg();
      if (!W.isPhysical() || (S != W && TRI->getSubReg(W, sub_lo) != S.asMCReg()))
        continue;
      Register L = TRI->getSubReg(W, sub_lo);
      // Its flags read by nothing.
      int PSW = MI.findRegisterDefOperandIdx(C166::PSW, TRI);
      if (PSW < 0 || !MI.getOperand(PSW).isDead())
        continue;
      SmallPtrSet<MachineBasicBlock *, 8> Seen;
      unsigned Budget = 200;
      if (highRead(MBB, std::next(MI.getIterator()), W, L, TRI, Seen, Budget))
        continue;
      MI.eraseFromParent();
      Changed = true;
    }
  return Changed;
}

FunctionPass *llvm::createC166DeadExtends() { return new C166DeadExtends(); }
