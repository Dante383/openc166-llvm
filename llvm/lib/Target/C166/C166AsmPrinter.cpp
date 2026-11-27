//===-- C166AsmPrinter.cpp - C166 assembly writer -------------------------===//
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
#include "C166Globals.h"
#include "C166TargetMachine.h"
#include "MCTargetDesc/C166InstPrinter.h"
#include "MCTargetDesc/C166TargetStreamer.h"
#include "TargetInfo/C166TargetInfo.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/CodeGen/AsmPrinter.h"
#include "llvm/BinaryFormat/ELF.h"
#include "llvm/CodeGen/MachineInstr.h"
#include "llvm/CodeGen/TargetLoweringObjectFileImpl.h"
#include "llvm/IR/DebugInfoMetadata.h"
#include "llvm/IR/Module.h"
#include "llvm/MC/MCContext.h"
#include "llvm/MC/MCSectionELF.h"
#include "llvm/MC/MCExpr.h"
#include "llvm/MC/MCInst.h"
#include "llvm/MC/MCStreamer.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"
#include <set>
#include <vector>

using namespace llvm;

#define DEBUG_TYPE "asm-printer"

namespace {

class C166AsmPrinter : public AsmPrinter {
  /// Names defined elsewhere that this module uses, as "name : TYPE".
  SetVector<std::string, std::vector<std::string>, std::set<std::string>>
      Externals;
  /// Interrupt functions with a vector: (number, symbol).
  std::vector<std::pair<int, MCSymbol *>> Vectors;
  /// The source position of the last line marker written.
  const DIFile *MarkerFile = nullptr;
  unsigned MarkerLine = 0;

public:
  static char ID;

  C166AsmPrinter(TargetMachine &TM, std::unique_ptr<MCStreamer> Streamer)
      : AsmPrinter(TM, std::move(Streamer), ID) {}

  StringRef getPassName() const override { return "C166 Assembly Printer"; }

  bool doInitialization(Module &M) override;
  void emitInstruction(const MachineInstr *MI) override;
  void emitFunctionBodyEnd() override;
  void emitGlobalVariable(const GlobalVariable *GV) override;
  void emitFixedVariable(const GlobalVariable *GV);
  void emitEndOfAsmFile(Module &M) override;
  void emitFunctionEntryLabel() override;
  bool PrintAsmOperand(const MachineInstr *MI, unsigned OpNo,
                       const char *ExtraCode, raw_ostream &OS) override;

private:
  MCSymbol *symbolFor(const GlobalValue *GV);
  MCOperand lowerOperand(const MachineOperand &MO);
  MCOperand lowerSymbol(const MCSymbol *Sym, int64_t Offset);
  void lowerInstruction(const MachineInstr *MI, MCInst &Inst);
  void emit(unsigned Opcode, ArrayRef<MCOperand> Ops);
  bool expandPseudo(const MachineInstr *MI);
  void emitLineMarker(const MachineInstr *MI);
};

} // namespace

bool C166AsmPrinter::doInitialization(Module &M) {
  // A166 names cannot contain '.', which LLVM uses in the names it makes up
  // (.str, f.counter for a static local). Those names are private to the
  // module, so they can be changed.
  for (GlobalValue &GV : M.global_values()) {
    if (!GV.hasLocalLinkage() || !GV.getName().contains('.'))
      continue;
    std::string Name = GV.getName().str();
    std::replace(Name.begin(), Name.end(), '.', '?');
    GV.setName(Name);
  }

  // The section names are made from the module name, so the target streamer
  // must know it before the first section is opened.
  if (auto *TS =
          static_cast<C166TargetAsmStreamer *>(OutStreamer->getTargetStreamer()))
    TS->setModuleName(M.getSourceFileName());
  return AsmPrinter::doInitialization(M);
}

/// The A166 name of a global. SFRs and SFR bits are used by the names the
/// register file gives them (P2, IEN, P2.3); a bit of a C variable from
/// _atbit(bw, 3) is "_bw.3". Names defined elsewhere get an EXTRN.
MCSymbol *C166AsmPrinter::symbolFor(const GlobalValue *GV) {
  if (C166::isSFR(GV) || (C166::isBit(GV) && !GV->getName().contains('.')))
    return OutContext.getOrCreateSymbol(GV->getName());
  StringRef Name = GV->getName();
  if (Name.starts_with("\1") && Name.contains('.')) {
    auto [Base, Bit] = Name.drop_front().split('.');
    const GlobalValue *BaseGV = GV->getParent()->getNamedValue(Base);
    if (!BaseGV || C166::isSFR(BaseGV))
      return OutContext.getOrCreateSymbol(Base + "." + Bit);
    MCSymbol *BaseSym = getSymbol(BaseGV);
    if (BaseGV->isDeclaration())
      Externals.insert(BaseSym->getName().str() + " : WORD");
    return OutContext.getOrCreateSymbol(BaseSym->getName() + "." + Bit);
  }
  MCSymbol *Sym = getSymbol(GV);
  if (GV->isDeclaration())
    Externals.insert(Sym->getName().str() +
                     (isa<Function>(GV) ? " : NEAR" : " : WORD"));
  return Sym;
}

// Operands of inline assembly: %0 prints a register, a number or a
// symbol (with "i"(&var), the A166 name of var).
bool C166AsmPrinter::PrintAsmOperand(const MachineInstr *MI, unsigned OpNo,
                                     const char *ExtraCode, raw_ostream &OS) {
  if (ExtraCode && ExtraCode[0])
    return AsmPrinter::PrintAsmOperand(MI, OpNo, ExtraCode, OS);
  const MachineOperand &MO = MI->getOperand(OpNo);
  switch (MO.getType()) {
  case MachineOperand::MO_Register:
    OS << C166InstPrinter::getRegisterName(MO.getReg());
    return false;
  case MachineOperand::MO_Immediate:
    OS << MO.getImm();
    return false;
  case MachineOperand::MO_GlobalAddress:
    OS << symbolFor(MO.getGlobal())->getName();
    if (MO.getOffset())
      OS << '+' << MO.getOffset();
    return false;
  default:
    return true;
  }
}

void C166AsmPrinter::emitFunctionEntryLabel() {
  AsmPrinter::emitFunctionEntryLabel();
  std::optional<int> N = C166::interruptNumber(MF->getFunction());
  if (!N)
    return;
  // A166 wants RETI inside an interrupt procedure (PROC TASK).
  OutStreamer->emitRawText(CurrentFnSym->getName() + "?T\tPROC\tTASK");
  if (*N >= 0)
    Vectors.push_back({*N, CurrentFnSym});
}

MCOperand C166AsmPrinter::lowerSymbol(const MCSymbol *Sym, int64_t Offset) {
  const MCExpr *Expr = MCSymbolRefExpr::create(Sym, OutContext);
  if (Offset)
    Expr = MCBinaryExpr::createAdd(
        Expr, MCConstantExpr::create(Offset, OutContext), OutContext);
  return MCOperand::createExpr(Expr);
}

MCOperand C166AsmPrinter::lowerOperand(const MachineOperand &MO) {
  switch (MO.getType()) {
  case MachineOperand::MO_Register:
    if (MO.isImplicit())
      return MCOperand();
    return MCOperand::createReg(MO.getReg());
  case MachineOperand::MO_Immediate:
    return MCOperand::createImm(MO.getImm());
  case MachineOperand::MO_MachineBasicBlock:
    return lowerSymbol(MO.getMBB()->getSymbol(), 0);
  case MachineOperand::MO_GlobalAddress:
    return lowerSymbol(symbolFor(MO.getGlobal()), MO.getOffset());
  case MachineOperand::MO_ExternalSymbol: {
    MCSymbol *Sym = GetExternalSymbolSymbol(MO.getSymbolName());
    Externals.insert(Sym->getName().str() + " : NEAR");
    return lowerSymbol(Sym, MO.getOffset());
  }
  case MachineOperand::MO_BlockAddress:
    return lowerSymbol(GetBlockAddressSymbol(MO.getBlockAddress()),
                       MO.getOffset());
  case MachineOperand::MO_JumpTableIndex:
    return lowerSymbol(GetJTISymbol(MO.getIndex()), 0);
  case MachineOperand::MO_ConstantPoolIndex:
    return lowerSymbol(GetCPISymbol(MO.getIndex()), MO.getOffset());
  case MachineOperand::MO_RegisterMask:
    return MCOperand();
  default:
    report_fatal_error("C166: operand kind not supported yet");
  }
}

void C166AsmPrinter::lowerInstruction(const MachineInstr *MI, MCInst &Inst) {
  Inst.setOpcode(MI->getOpcode());
  for (const MachineOperand &MO : MI->operands()) {
    MCOperand Op = lowerOperand(MO);
    if (Op.isValid())
      Inst.addOperand(Op);
  }
}

void C166AsmPrinter::emit(unsigned Opcode, ArrayRef<MCOperand> Ops) {
  MCInst Inst;
  Inst.setOpcode(Opcode);
  for (const MCOperand &Op : Ops)
    Inst.addOperand(Op);
  EmitToStreamer(*OutStreamer, Inst);
}

/// The pseudo instructions that stand for a short sequence, kept whole so
/// that nothing could come between the parts.
bool C166AsmPrinter::expandPseudo(const MachineInstr *MI) {
  auto Op = [&](unsigned I) { return lowerOperand(MI->getOperand(I)); };
  switch (MI->getOpcode()) {
  case C166::BRCCrr:
  case C166::BRCCri:
    emit(MI->getOpcode() == C166::BRCCrr ? C166::CMPrr : C166::CMPri,
         {Op(0), Op(1)});
    emit(C166::JMPcc, {Op(2), Op(3)});
    return true;
  case C166::BITLD:
    emit(C166::MOVri, {Op(0), MCOperand::createImm(0)});
    emit(C166::BMOVrb, {Op(0), Op(1)});
    return true;
  case C166::ADD32:
  case C166::SUB32: {
    bool Add = MI->getOpcode() == C166::ADD32;
    emit(Add ? C166::ADDrr : C166::SUBrr, {Op(0), Op(0), Op(4)});
    emit(Add ? C166::ADDCrr : C166::SUBCrr, {Op(1), Op(5)});
    return true;
  }
  case C166::MUL16:
  case C166::MULHS16:
  case C166::MULHU16: {
    bool Signed = MI->getOpcode() != C166::MULHU16;
    emit(Signed ? C166::MULrr : C166::MULUrr, {Op(1), Op(2)});
    emit(MI->getOpcode() == C166::MUL16 ? C166::MOVfromMDL : C166::MOVfromMDH,
         {Op(0)});
    return true;
  }
  case C166::SDIV16:
  case C166::UDIV16:
  case C166::SREM16:
  case C166::UREM16: {
    unsigned Opc = MI->getOpcode();
    bool Signed = Opc == C166::SDIV16 || Opc == C166::SREM16;
    bool Rem = Opc == C166::SREM16 || Opc == C166::UREM16;
    emit(C166::MOVtoMDL, {Op(1)});
    emit(Signed ? C166::DIVr : C166::DIVUr, {Op(2)});
    emit(Rem ? C166::MOVfromMDH : C166::MOVfromMDL, {Op(0)});
    return true;
  }
  default:
    return false;
  }
}

/// "# 42 "main.c"" whenever the source line changes, so that openc166 maps
/// the code to the C source (docs/compatibility.md, "Line markers").
void C166AsmPrinter::emitLineMarker(const MachineInstr *MI) {
  const DebugLoc &DL = MI->getDebugLoc();
  if (!DL || DL.getLine() == 0)
    return;
  const DIFile *File = DL->getFile();
  if (File == MarkerFile && DL.getLine() == MarkerLine)
    return;
  MarkerFile = File;
  MarkerLine = DL.getLine();
  std::string Name;
  for (char C : File->getFilename()) {
    if (C == '\\' || C == '"')
      Name += '\\';
    Name += C;
  }
  OutStreamer->emitRawText("# " + utostr(MarkerLine) + " \"" + Name + "\"");
}

void C166AsmPrinter::emitInstruction(const MachineInstr *MI) {
  C166_MC::verifyInstructionPredicates(MI->getOpcode(),
                                       getSubtargetInfo().getFeatureBits());
  emitLineMarker(MI);
  if (expandPseudo(MI))
    return;
  MCInst Inst;
  lowerInstruction(MI, Inst);
  EmitToStreamer(*OutStreamer, Inst);
}

void C166AsmPrinter::emitFunctionBodyEnd() {
  if (C166::interruptNumber(MF->getFunction()))
    OutStreamer->emitRawText(CurrentFnSym->getName() + "?T\tENDP");
  // What follows the function is not C source any more.
  if (MarkerFile)
    OutStreamer->emitRawText("# 0");
  MarkerFile = nullptr;
  MarkerLine = 0;
}

/// Variables live in RAM, which has no bytes in the image.
/// Zero-initialised ones only get space, in C166_BSS.
/// Initialised variables also need their values in ROM. The
/// variable gets its space in C166_DATA (RAM) and its value goes, at the
/// same offset, into C166_DATA_INIT (ROM). Both sections are combined
/// across modules in the same order, so the startup code copies one onto
/// the other in one go.
void C166AsmPrinter::emitGlobalVariable(const GlobalVariable *GV) {
  // _sfrbit and _atbit() bits are names of bits that exist elsewhere: no
  // storage.
  if (C166::isBit(GV) || C166::isSFR(GV))
    return;
  if (!GV->isDeclarationForLinker() && GV->hasInitializer() &&
      (C166::isBitword(GV) || C166::atAddress(GV))) {
    emitFixedVariable(GV);
    return;
  }
  if (GV->isDeclarationForLinker() || !GV->hasInitializer() ||
      GV->hasSection()) {
    AsmPrinter::emitGlobalVariable(GV);
    return;
  }
  const TargetLoweringObjectFile &TLOF = getObjFileLowering();
  SectionKind Kind = TLOF.getKindForGlobal(GV, TM);
  if (!Kind.isData() && !Kind.isBSS()) {
    AsmPrinter::emitGlobalVariable(GV);
    return;
  }

  const DataLayout &DL = GV->getDataLayout();
  MCSymbol *Sym = getSymbol(GV);
  uint64_t Size = DL.getTypeAllocSize(GV->getValueType());
  Align Alignment = getGVAlignment(GV, DL);

  OutStreamer->switchSection(TLOF.SectionForGlobal(GV, Kind, TM));
  emitVisibility(Sym, GV->getVisibility(), true);
  emitLinkage(GV, Sym);
  emitAlignment(Alignment, GV);
  OutStreamer->emitLabel(Sym);
  // Only space: RAM has no bytes in the image. Zero-initialised variables
  // are cleared by the startup code.
  OutStreamer->emitZeros(Size);
  if (Kind.isBSS())
    return;

  OutStreamer->switchSection(
      OutContext.getELFSection(".c166.data_init", ELF::SHT_PROGBITS, 0));
  emitAlignment(Alignment, GV);
  emitGlobalConstant(DL, GV->getInitializer());
}

/// _bitword variables (in the bit-addressable RAM, cleared at startup like
/// C166_BSS) and _at() variables (a section AT the address: space for a
/// variable, the bytes for a constant).
void C166AsmPrinter::emitFixedVariable(const GlobalVariable *GV) {
  const DataLayout &DL = GV->getDataLayout();
  MCSymbol *Sym = getSymbol(GV);
  uint64_t Size = DL.getTypeAllocSize(GV->getValueType());
  bool Rom = GV->isConstant();
  bool Zero = GV->getInitializer()->isNullValue();
  std::string Section;
  if (C166::isBitword(GV)) {
    if (!Zero)
      report_fatal_error("C166: a _bitword cannot have an initial value");
    Section = ".c166.bitword";
  } else {
    if (!Rom && !Zero)
      report_fatal_error("C166: _at() variables cannot have an initial "
                         "value; make them const or leave them out");
    Section = (Rom ? ".c166.at.rom." : ".c166.at.ram.") +
              utohexstr(*C166::atAddress(GV));
  }
  OutStreamer->switchSection(
      OutContext.getELFSection(Section, ELF::SHT_PROGBITS, 0));
  emitLinkage(GV, Sym);
  if (C166::isBitword(GV))
    emitAlignment(Align(2), GV);
  OutStreamer->emitLabel(Sym);
  if (Rom)
    emitGlobalConstant(DL, GV->getInitializer());
  else
    OutStreamer->emitZeros(Size);
}

void C166AsmPrinter::emitEndOfAsmFile(Module &M) {
  // Interrupt vectors: JMPS to the function at 4 * number.
  for (auto [N, Sym] : Vectors) {
    OutStreamer->switchSection(OutContext.getELFSection(
        ".c166.vector." + utostr(N), ELF::SHT_PROGBITS, ELF::SHF_EXECINSTR));
    OutStreamer->emitRawText("\tJMPS\tSEG " + Sym->getName() + ", " +
                             Sym->getName());
  }

  // Data that is only read or written by address still needs its EXTRN.
  for (const GlobalVariable &GV : M.globals())
    if (GV.isDeclaration() && !GV.use_empty() && !C166::isSFR(&GV) &&
        !C166::isBit(&GV))
      Externals.insert(getSymbol(&GV)->getName().str() + " : WORD");
  for (const std::string &E : Externals)
    OutStreamer->emitRawText("\tEXTRN\t" + E);
}

char C166AsmPrinter::ID = 0;

INITIALIZE_PASS(C166AsmPrinter, "c166-asm-printer", "C166 Assembly Printer",
                false, false)

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeC166AsmPrinter() {
  RegisterAsmPrinter<C166AsmPrinter> X(getTheC166Target());
}
