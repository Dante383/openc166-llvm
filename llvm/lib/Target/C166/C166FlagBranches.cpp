//===-- C166FlagBranches.cpp - Branches on the flags of MULU and BCMP -----===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// MUL and MULU set Z when the whole 32-bit product is zero. A branch on
// whether a 16x16->32 product is zero, which selection leaves as
//
//   %lo, %hi = MULU32 %a, %b
//   %t = ORrr %lo, %hi
//   BRCCri %t, 0, cc_EQ, %bb.zero
//
// becomes MULU a, b; JMP cc_EQ (the MULUBRZ pseudo), as in hand-written
// interpolation code. The product stays in MDH:MDL: the non-zero successor
// reads the halves it needs first thing, and where the product was zero
// both halves are 0, which is set before the multiply.
//
// And a JB/JNB on bit b of x ^ (x >> n) (or x << n) tests whether two bits
// of x differ, which BCMP x.b1, x.b2 puts in N: BCMP + JMP cc_N (BCMPBR),
// without working out the XOR.
//
//===----------------------------------------------------------------------===//

#include "C166.h"
#include "C166InstrInfo.h"
#include "C166Subtarget.h"
#include "MCTargetDesc/C166CondCode.h"
#include "MCTargetDesc/C166MCTargetDesc.h"
#include "llvm/CodeGen/MachineFunctionPass.h"
#include "llvm/CodeGen/MachineInstrBuilder.h"
#include "llvm/CodeGen/MachineRegisterInfo.h"
#include "llvm/CodeGen/MachineSSAUpdater.h"

using namespace llvm;

namespace {

class C166FlagBranches : public MachineFunctionPass {
public:
  static char ID;
  C166FlagBranches() : MachineFunctionPass(ID) {}
  StringRef getPassName() const override {
    return "C166 branches on the flags of MULU and BCMP";
  }
  bool runOnMachineFunction(MachineFunction &MF) override;

private:
  bool mulBranch(MachineBasicBlock &MBB);
  bool bitsDifferBranch(MachineBasicBlock &MBB);
  MachineRegisterInfo *MRI = nullptr;
  const TargetInstrInfo *TII = nullptr;
};

} // namespace

char C166FlagBranches::ID = 0;

/// R itself, or the register it is a copy of, with the copies on the way.
static Register throughCopies(MachineRegisterInfo &MRI, Register R,
                              SmallVectorImpl<MachineInstr *> &Copies) {
  while (R.isVirtual()) {
    MachineInstr *Def = MRI.getVRegDef(R);
    if (!Def || !Def->isCopy() || !Def->getOperand(1).getReg().isVirtual() ||
        Def->getOperand(1).getSubReg() || !MRI.hasOneNonDBGUse(R))
      break;
    Copies.push_back(Def);
    R = Def->getOperand(1).getReg();
  }
  return R;
}

/// JB/JNB t.b with t = x ^ (x >> n): BCMP x.(b + n), x.b; JMP cc_N/cc_NN.
bool C166FlagBranches::bitsDifferBranch(MachineBasicBlock &MBB) {
  MachineBasicBlock::iterator T = MBB.getFirstTerminator();
  if (T == MBB.end() ||
      (T->getOpcode() != C166::JBr && T->getOpcode() != C166::JNBr))
    return false;
  Register TReg = T->getOperand(0).getReg();
  unsigned Bit = T->getOperand(1).getImm();
  if (!TReg.isVirtual() || !MRI->hasOneNonDBGUse(TReg))
    return false;
  MachineInstr *Xor = MRI->getVRegDef(TReg);
  if (!Xor || Xor->getOpcode() != C166::XORrr || Xor->getParent() != &MBB)
    return false;
  SmallVector<MachineInstr *, 4> Copies;
  Register P = throughCopies(*MRI, Xor->getOperand(1).getReg(), Copies);
  Register Q = throughCopies(*MRI, Xor->getOperand(2).getReg(), Copies);
  if (!P.isVirtual() || !Q.isVirtual())
    return false;
  // One side is the shift of the other.
  auto ShiftOf = [&](Register S, Register X) -> std::optional<unsigned> {
    MachineInstr *Sh = MRI->getVRegDef(S);
    if (!Sh || Sh->getParent() != &MBB || !MRI->hasOneNonDBGUse(S))
      return std::nullopt;
    unsigned Opc = Sh->getOpcode();
    if (Opc != C166::SHRri && Opc != C166::SHLri && Opc != C166::ASHRri)
      return std::nullopt;
    SmallVector<MachineInstr *, 2> Inner;
    if (throughCopies(*MRI, Sh->getOperand(1).getReg(), Inner) != X)
      return std::nullopt;
    unsigned N = Sh->getOperand(2).getImm() & 15;
    int Other;
    if (Opc == C166::SHLri)
      Other = int(Bit) - int(N);
    else if (Opc == C166::SHRri)
      Other = Bit + N > 15 ? -1 : int(Bit + N);
    else
      Other = std::min(Bit + N, 15u);
    if (N == 0 || Other < 0)
      return std::nullopt;
    Copies.append(Inner.begin(), Inner.end());
    Copies.push_back(Sh);
    return unsigned(Other);
  };
  Register X = Q;
  std::optional<unsigned> Other = ShiftOf(P, Q);
  if (!Other) {
    X = P;
    Other = ShiftOf(Q, P);
  }
  if (!Other)
    return false;
  MRI->clearKillFlags(X);
  BuildMI(MBB, T, T->getDebugLoc(), TII->get(C166::BCMPBR))
      .addReg(X)
      .addImm(*Other)
      .addImm(Bit)
      .addImm(T->getOpcode() == C166::JBr ? C166CC::N : C166CC::NN)
      .add(T->getOperand(2));
  T->eraseFromParent();
  Xor->eraseFromParent();
  // The shift and copies, last first, once nothing reads them.
  for (MachineInstr *C : reverse(Copies)) {
    Register D = C->getOperand(0).getReg();
    if (MRI->use_nodbg_empty(D))
      C->eraseFromParent();
  }
  return true;
}

bool C166FlagBranches::mulBranch(MachineBasicBlock &MBB) {
  MachineBasicBlock::iterator T = MBB.getFirstTerminator();
  if (T == MBB.end() || T->getOpcode() != C166::BRCCri ||
      !T->getOperand(0).isReg() || !T->getOperand(1).isImm() ||
      T->getOperand(1).getImm() != 0)
    return false;
  unsigned CC = T->getOperand(2).getImm();
  if (CC != C166CC::EQ && CC != C166CC::NE)
    return false;
  Register TReg = T->getOperand(0).getReg();
  if (!TReg.isVirtual() || !MRI->hasOneNonDBGUse(TReg))
    return false;
  MachineInstr *Or = MRI->getVRegDef(TReg);
  if (!Or || Or->getOpcode() != C166::ORrr || Or->getParent() != &MBB)
    return false;

  SmallVector<MachineInstr *, 4> Copies;
  Register X = throughCopies(*MRI, Or->getOperand(1).getReg(), Copies);
  Register Y = throughCopies(*MRI, Or->getOperand(2).getReg(), Copies);
  if (!X.isVirtual() || !Y.isVirtual() || X == Y)
    return false;
  MachineInstr *Mul = MRI->getVRegDef(X);
  if (!Mul || Mul != MRI->getVRegDef(Y) || Mul->getParent() != &MBB ||
      (Mul->getOpcode() != C166::MULU32 && Mul->getOpcode() != C166::MUL32))
    return false;
  Register Lo = Mul->getOperand(0).getReg(), Hi = Mul->getOperand(1).getReg();

  // The successors: on a zero product, and otherwise.
  if (MBB.succ_size() != 2)
    return false;
  MachineBasicBlock *Dest = T->getOperand(3).getMBB();
  MachineBasicBlock *Other = *MBB.succ_begin() == Dest ? *MBB.succ_rbegin()
                                                      : *MBB.succ_begin();
  if (Other == Dest || Other == &MBB || Dest == &MBB)
    return false;
  MachineBasicBlock *Zero = CC == C166CC::EQ ? Dest : Other;
  MachineBasicBlock *NonZero = CC == C166CC::EQ ? Other : Dest;

  // Every other use of the halves is after the branch, and one in a PHI of
  // the non-zero successor (on the edge from here) cannot be served.
  SmallPtrSet<MachineInstr *, 4> Skip(Copies.begin(), Copies.end());
  Skip.insert(Or);
  bool NeedLo = false, NeedHi = false;
  for (Register R : {Lo, Hi})
    for (MachineInstr &U : MRI->use_nodbg_instructions(R)) {
      if (Skip.count(&U))
        continue;
      if (U.getParent() == &MBB)
        return false;
      if (U.isPHI() && U.getParent() == NonZero)
        return false;
      (R == Lo ? NeedLo : NeedHi) = true;
    }
  if ((NeedLo || NeedHi) && NonZero->pred_size() != 1)
    return false;

  const DebugLoc &DL = T->getDebugLoc();
  Register A = Mul->getOperand(2).getReg(), B = Mul->getOperand(3).getReg();
  MRI->clearKillFlags(A);
  MRI->clearKillFlags(B);
  MachineInstr *Branch =
      BuildMI(MBB, T, DL,
              TII->get(Mul->getOpcode() == C166::MUL32 ? C166::MULBRZ
                                                       : C166::MULUBRZ))
          .addReg(A)
          .addReg(B)
          .addImm(CC)
          .addMBB(Dest);
  // 0 for the halves on the zero path, set before the multiply (and taken
  // out again if no path needs it).
  MachineInstr *ZeroDef = nullptr;
  auto ZeroValue = [&]() {
    if (!ZeroDef)
      ZeroDef = BuildMI(MBB, Branch, DL, TII->get(C166::MOVri),
                        MRI->createVirtualRegister(&C166::GPRRegClass))
                    .addImm(0);
    return ZeroDef->getOperand(0).getReg();
  };

  MachineBasicBlock::iterator Top = NonZero->getFirstNonPHI();
  for (Register R : {Lo, Hi}) {
    if (!(R == Lo ? NeedLo : NeedHi))
      continue;
    Register Copy = MRI->createVirtualRegister(&C166::GPRRegClass);
    BuildMI(*NonZero, Top, DL,
            TII->get(R == Lo ? C166::MOVfromMDL : C166::MOVfromMDH), Copy);
    NonZero->addLiveIn(R == Lo ? C166::MDL : C166::MDH);

    // In the non-zero successor itself the copy is the value; elsewhere
    // it is the copy or 0, as the paths from here go.
    MachineSSAUpdater SSA(*MBB.getParent());
    SSA.Initialize(R);
    bool SSAInit = false;
    for (MachineOperand &MO :
         make_early_inc_range(MRI->use_nodbg_operands(R))) {
      MachineInstr *U = MO.getParent();
      if (Skip.count(U))
        continue;
      if (!U->isPHI() && U->getParent() == NonZero) {
        MO.setReg(Copy);
        continue;
      }
      if (!SSAInit) {
        SSA.AddAvailableValue(&MBB, ZeroValue());
        SSA.AddAvailableValue(NonZero, Copy);
        SSAInit = true;
      }
      SSA.RewriteUse(MO);
    }
  }
  (void)Zero;
  if (ZeroDef && MRI->use_nodbg_empty(ZeroDef->getOperand(0).getReg()))
    ZeroDef->eraseFromParent();

  T->eraseFromParent();
  Or->eraseFromParent();
  for (MachineInstr *C : Copies)
    C->eraseFromParent();
  Mul->eraseFromParent();
  return true;
}

bool C166FlagBranches::runOnMachineFunction(MachineFunction &MF) {
  if (skipFunction(MF.getFunction()))
    return false;
  MRI = &MF.getRegInfo();
  TII = MF.getSubtarget().getInstrInfo();
  bool Changed = false;
  for (MachineBasicBlock &MBB : MF) {
    Changed |= mulBranch(MBB);
    Changed |= bitsDifferBranch(MBB);
  }
  return Changed;
}

FunctionPass *llvm::createC166FlagBranches() { return new C166FlagBranches(); }
