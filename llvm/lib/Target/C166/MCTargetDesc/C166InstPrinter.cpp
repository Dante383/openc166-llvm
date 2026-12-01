//===-- C166InstPrinter.cpp - Print C166 instructions -===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "C166InstPrinter.h"
#include "C166CondCode.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/MC/MCAsmInfo.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCInst.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

#define DEBUG_TYPE "asm-printer"

#include "C166GenAsmWriter.inc"

void C166InstPrinter::printRegName(raw_ostream &OS, MCRegister Reg) {
  OS << getRegisterName(Reg);
}

void C166InstPrinter::printInst(const MCInst *MI, uint64_t Address,
                                StringRef Annot, const MCSubtargetInfo &STI,
                                raw_ostream &O) {
  printInstruction(MI, Address, O);
  printAnnotation(O, Annot);
}

void C166InstPrinter::printOperand(const MCInst *MI, unsigned OpNo,
                                   raw_ostream &O) {
  const MCOperand &Op = MI->getOperand(OpNo);
  if (Op.isReg()) {
    printRegName(O, Op.getReg());
    return;
  }
  if (Op.isImm()) {
    O << Op.getImm();
    return;
  }
  assert(Op.isExpr() && "unknown operand kind");
  MAI.printExpr(O, *Op.getExpr());
}

// A 16-bit immediate, printed unsigned so that A166 never sees a value
// outside 0..0FFFFH.
void C166InstPrinter::printImm16(const MCInst *MI, unsigned OpNo,
                                 raw_ostream &O) {
  const MCOperand &Op = MI->getOperand(OpNo);
  if (Op.isImm()) {
    O << static_cast<uint16_t>(Op.getImm());
    return;
  }
  printOperand(MI, OpNo, O);
}

// [Rw] or [Rw+#data16]; the offset is printed unsigned, as A166 wants it.
void C166InstPrinter::printMemOperand(const MCInst *MI, unsigned OpNo,
                                      raw_ostream &O) {
  const MCOperand &Base = MI->getOperand(OpNo);
  const MCOperand &Disp = MI->getOperand(OpNo + 1);
  O << '[';
  printRegName(O, Base.getReg());
  if (Disp.isImm()) {
    if (static_cast<uint16_t>(Disp.getImm()) != 0)
      O << "+#" << static_cast<uint16_t>(Disp.getImm());
  } else {
    O << "+#";
    MAI.printExpr(O, *Disp.getExpr());
  }
  O << ']';
}

// A data address used directly: a number or a symbol, without '#'.
void C166InstPrinter::printAbsAddr(const MCInst *MI, unsigned OpNo,
                                   raw_ostream &O) {
  const MCOperand &Op = MI->getOperand(OpNo);
  if (!Op.isImm()) {
    MAI.printExpr(O, *Op.getExpr());
    return;
  }
  // A166 hexadecimal: 0E79DH.
  std::string Hex = utohexstr(static_cast<uint16_t>(Op.getImm()));
  if (!isDigit(Hex[0]))
    O << '0';
  O << Hex << 'H';
}

void C166InstPrinter::printCondCode(const MCInst *MI, unsigned OpNo,
                                    raw_ostream &O) {
  O << C166CC::name(MI->getOperand(OpNo).getImm());
}

// The low byte of R0..R7: R5 -> RL5.
void C166InstPrinter::printLowByte(const MCInst *MI, unsigned OpNo,
                                   raw_ostream &O) {
  StringRef Name = getRegisterName(MI->getOperand(OpNo).getReg());
  assert(Name.size() == 2 && Name[0] == 'R' && Name[1] < '8' &&
         "byte access needs R0..R7");
  O << "RL" << Name[1];
}

void C166InstPrinter::printHighByte(const MCInst *MI, unsigned OpNo,
                                    raw_ostream &O) {
  StringRef Name = getRegisterName(MI->getOperand(OpNo).getReg());
  assert(Name.size() == 2 && Name[0] == 'R' && Name[1] < '8' &&
         "byte access needs R0..R7");
  O << "RH" << Name[1];
}
