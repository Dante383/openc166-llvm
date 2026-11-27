//===-- C166AsmPrinter.cpp - C166 assembly writer -===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Writes assembly in Keil A166 syntax for openc166.
//
//===----------------------------------------------------------------------===//

#include "C166.h"
#include "C166TargetMachine.h"
#include "MCTargetDesc/C166InstPrinter.h"
#include "MCTargetDesc/C166TargetStreamer.h"
#include "TargetInfo/C166TargetInfo.h"
#include "llvm/CodeGen/AsmPrinter.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/IR/Module.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"

using namespace llvm;

#define DEBUG_TYPE "asm-printer"

namespace {

class C166AsmPrinter : public AsmPrinter {
public:
  static char ID;

  C166AsmPrinter(TargetMachine &TM, std::unique_ptr<MCStreamer> Streamer)
      : AsmPrinter(TM, std::move(Streamer), ID) {}

  StringRef getPassName() const override { return "C166 Assembly Printer"; }

  bool doInitialization(Module &M) override;
  void emitInstruction(const MachineInstr *MI) override;

private:
  MCOperand lowerOperand(const MachineOperand &MO) const;
};

} // namespace

bool C166AsmPrinter::doInitialization(Module &M) {
  // The section names are made from the module name, so the target streamer
  // must know it before the first section is opened.
  if (auto *TS =
          static_cast<C166TargetAsmStreamer *>(OutStreamer->getTargetStreamer()))
    TS->setModuleName(M.getSourceFileName());
  return AsmPrinter::doInitialization(M);
}

MCOperand C166AsmPrinter::lowerOperand(const MachineOperand &MO) const {
  switch (MO.getType()) {
  case MachineOperand::MO_Register:
    if (MO.isImplicit())
      return MCOperand();
    return MCOperand::createReg(MO.getReg());
  case MachineOperand::MO_Immediate:
    return MCOperand::createImm(MO.getImm());
  case MachineOperand::MO_MachineBasicBlock:
    return MCOperand::createExpr(
        MCSymbolRefExpr::create(MO.getMBB()->getSymbol(), OutContext));
  case MachineOperand::MO_RegisterMask:
    return MCOperand();
  default:
    report_fatal_error("C166: operand kind not supported yet");
  }
}

void C166AsmPrinter::emitInstruction(const MachineInstr *MI) {
  C166_MC::verifyInstructionPredicates(MI->getOpcode(),
                                       getSubtargetInfo().getFeatureBits());
  MCInst Inst;
  Inst.setOpcode(MI->getOpcode());
  for (const MachineOperand &MO : MI->operands()) {
    MCOperand Op = lowerOperand(MO);
    if (Op.isValid())
      Inst.addOperand(Op);
  }
  EmitToStreamer(*OutStreamer, Inst);
}

char C166AsmPrinter::ID = 0;

INITIALIZE_PASS(C166AsmPrinter, "c166-asm-printer", "C166 Assembly Printer",
                false, false)

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeC166AsmPrinter() {
  RegisterAsmPrinter<C166AsmPrinter> X(getTheC166Target());
}
