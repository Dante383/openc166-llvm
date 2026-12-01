//===-- C166MDOperands.cpp - MDL and MDH as memory operands ---------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// A multiply or divide pseudo copies its results out of MDL and MDH
// (MOV Rn, MDH). Where the instruction straight after is the only reader,
// an ADD, SUB, AND, OR, XOR or compare, it reads the SFR as its memory
// operand instead, and the copy goes:
//
//   DIVLU R14 / MOV R5, MDH / ADD R4, R5   ->   DIVLU R14 / ADD R4, MDH
//
// Bits 8-23 of a product (MID8 straight after MUL32/MULU32) are moved as
// bytes: MOVB RL4, 0FE0FH / MOVB RH4, 0FE0CH (the high byte of MDL, the
// low byte of MDH), and the high byte of one (SHR Rn, #8) as MOVBZ Rn,
// 0FE0FH.
//
// as hand-written code does (SUB R13, MDH / CMP R13, MDH). After register
// allocation, from the kill flags.
//
//===----------------------------------------------------------------------===//

#include "C166.h"
#include "C166InstrInfo.h"
#include "C166RegisterInfo.h"
#include "C166Subtarget.h"
#include "MCTargetDesc/C166CondCode.h"
#include "MCTargetDesc/C166MCTargetDesc.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"

using namespace llvm;

namespace {

class C166MDOperands : public MachineFunctionPass {
public:
  static char ID;
  C166MDOperands() : MachineFunctionPass(ID) {}
  StringRef getPassName() const override {
    return "C166 MDL and MDH as memory operands";
  }
  bool runOnMachineFunction(MachineFunction &MF) override;
};

} // namespace

char C166MDOperands::ID = 0;

// The SFR addresses (word addresses of the short SFR area).
static constexpr int64_t MDLAddr = 0xFE0E, MDHAddr = 0xFE0C;

/// For the result operands of MI copied from MDL/MDH: (operand, address).
static SmallVector<std::pair<unsigned, int64_t>, 2>
mdResults(const MachineInstr &MI) {
  switch (MI.getOpcode()) {
  case C166::DIVL32:
  case C166::DIVL32z:
  case C166::MULDIVL:
    // Kind bit 2: the second result is V, not MDH.
    if (MI.getOperand(MI.getNumExplicitOperands() - 1).getImm() & 4)
      return {{0, MDLAddr}};
    return {{0, MDLAddr}, {1, MDHAddr}};
  case C166::MUL32:
  case C166::MULU32:
  case C166::SDIVREM16:
  case C166::UDIVREM16:
    return {{0, MDLAddr}, {1, MDHAddr}};
  case C166::MUL16:
  case C166::SDIV16:
  case C166::UDIV16:
    return {{0, MDLAddr}};
  case C166::MULHS16:
  case C166::MULHU16:
  case C166::SREM16:
  case C166::UREM16:
    return {{0, MDHAddr}};
  default:
    return {};
  }
}

static unsigned memForm(unsigned Opc) {
  switch (Opc) {
  case C166::ADDrr: return C166::ADDra;
  case C166::SUBrr: return C166::SUBra;
  case C166::ANDrr: return C166::ANDra;
  case C166::ORrr:  return C166::ORra;
  case C166::XORrr: return C166::XORra;
  default:          return 0;
  }
}

bool C166MDOperands::runOnMachineFunction(MachineFunction &MF) {
  const TargetInstrInfo *TII = MF.getSubtarget().getInstrInfo();
  bool Changed = false;
  for (MachineBasicBlock &MBB : MF) {
    for (MachineInstr &MI : MBB) {
      auto Results = mdResults(MI);
      if (Results.empty())
        continue;
      auto NI = std::next(MI.getIterator());
      while (NI != MBB.end() && NI->isDebugInstr())
        ++NI;
      if (NI == MBB.end())
        continue;
      MachineInstr &N = *NI;
      // Bits 8-23 of the product: MOVB from the bytes of MDL and MDH.
      if ((MI.getOpcode() == C166::MUL32 || MI.getOpcode() == C166::MULU32) &&
          N.getOpcode() == C166::MID8 &&
          N.getOperand(0).getReg() == MI.getOperand(0).getReg() &&
          N.getOperand(3).getReg() == MI.getOperand(1).getReg() &&
          N.getOperand(1).isDead() &&
          C166::GPRLRegClass.contains(N.getOperand(0).getReg())) {
        BuildMI(MBB, N, N.getDebugLoc(), TII->get(C166::MID8MD),
                N.getOperand(0).getReg());
        N.eraseFromParent();
        MI.getOperand(0).setIsDead();
        MI.getOperand(1).setIsDead();
        Changed = true;
        continue;
      }
      for (auto [Idx, Addr] : Results) {
        MachineOperand &Def = MI.getOperand(Idx);
        if (Def.isDead())
          continue;
        Register R = Def.getReg();
        // The high byte alone (SHR/ASHR R, #8): MOVBZ/MOVBS R, from the
        // odd address.
        if ((N.getOpcode() == C166::SHRri || N.getOpcode() == C166::ASHRri) &&
            N.getOperand(0).getReg() == R && N.getOperand(2).getImm() == 8) {
          MachineOperand *F = N.findRegisterDefOperand(C166::PSW, nullptr);
          if (F && !F->isDead())
            continue;
          BuildMI(MBB, N, N.getDebugLoc(),
                  TII->get(N.getOpcode() == C166::SHRri ? C166::MOVBZra
                                                         : C166::MOVBSra),
                  R)
              .addImm(Addr + 1);
          N.eraseFromParent();
          Def.setIsDead();
          Changed = true;
          break;
        }
        // The other result must not be the same register.
        if (unsigned Mem = memForm(N.getOpcode())) {
          MachineOperand &Src = N.getOperand(2);
          if (!Src.isReg() || Src.getReg() != R || !Src.isKill() ||
              N.getOperand(0).getReg() == R)
            continue;
          BuildMI(MBB, N, N.getDebugLoc(), TII->get(Mem),
                  N.getOperand(0).getReg())
              .addReg(N.getOperand(1).getReg(),
                      getKillRegState(N.getOperand(1).isKill()))
              .addImm(Addr);
          N.eraseFromParent();
          Def.setIsDead();
          Changed = true;
          break;
        }
        if (N.getOpcode() == C166::BRCCrr) {
          MachineOperand &A = N.getOperand(0), &B = N.getOperand(1);
          unsigned CC = N.getOperand(2).getImm();
          Register Other;
          if (B.getReg() == R && B.isKill() && A.getReg() != R) {
            Other = A.getReg();
          } else if (A.getReg() == R && A.isKill() && B.getReg() != R) {
            Other = B.getReg();
            CC = C166CC::swap(CC);
          } else {
            continue;
          }
          BuildMI(MBB, N, N.getDebugLoc(), TII->get(C166::BRCCra))
              .addReg(Other)
              .addImm(Addr)
              .addImm(CC)
              .add(N.getOperand(3));
          N.eraseFromParent();
          Def.setIsDead();
          Changed = true;
          break;
        }
      }
    }
  }
  return Changed;
}

FunctionPass *llvm::createC166MDOperands() { return new C166MDOperands(); }
