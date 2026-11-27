//===-- C166InstrInfo.td - C166 instructions ---------------*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Instructions print in Keil A166 syntax, which openc166 assembles. Only the
// instructions the code generator selects are described here; encodings
// stay in openc166's instruction table. Generic JMP and CALL are used so
// that openc166 picks the short or long form that reaches the target.
//
//===----------------------------------------------------------------------===//

//===----------------------------------------------------------------------===//
// Nodes
//===----------------------------------------------------------------------===//

def SDT_C166Wrapper  : SDTypeProfile<1, 1, [SDTCisSameAs<0, 1>,
                                            SDTCisPtrTy<0>]>;
def SDT_C166Call     : SDTypeProfile<0, -1, [SDTCisVT<0, i16>]>;
def SDT_C166BrCC     : SDTypeProfile<0, 4, [SDTCisVT<0, i16>,
                                            SDTCisVT<1, i16>,
                                            SDTCisVT<2, i16>,
                                            SDTCisVT<3, OtherVT>]>;
def SDT_C166SelectCC : SDTypeProfile<1, 5, [SDTCisVT<0, i16>,
                                            SDTCisVT<1, i16>,
                                            SDTCisVT<2, i16>,
                                            SDTCisVT<3, i16>,
                                            SDTCisVT<4, i16>,
                                            SDTCisVT<5, i16>]>;

def C166ret      : SDNode<"C166ISD::RET", SDTNone,
                          [SDNPHasChain, SDNPOptInGlue, SDNPVariadic]>;
def C166Wrapper  : SDNode<"C166ISD::WRAPPER", SDT_C166Wrapper>;
def C166call     : SDNode<"C166ISD::CALL", SDT_C166Call,
                          [SDNPHasChain, SDNPOptInGlue, SDNPOutGlue,
                           SDNPVariadic]>;
// Compare and branch in one node: (lhs, rhs, condition, destination).
def C166brcc     : SDNode<"C166ISD::BRCC", SDT_C166BrCC, [SDNPHasChain]>;
// (true value, false value, lhs, rhs, condition).
def C166selectcc : SDNode<"C166ISD::SELECT_CC", SDT_C166SelectCC>;
// 32-bit add/subtract on word halves: (lo, hi) of a op (lo, hi) of b.
def SDT_C166Arith32 : SDTypeProfile<2, 4, [SDTCisVT<0, i16>, SDTCisVT<1, i16>,
                                           SDTCisVT<2, i16>, SDTCisVT<3, i16>,
                                           SDTCisVT<4, i16>, SDTCisVT<5, i16>]>;
def C166add32 : SDNode<"C166ISD::ADD32", SDT_C166Arith32>;
def C166sub32 : SDNode<"C166ISD::SUB32", SDT_C166Arith32>;

def SDT_C166CallSeqStart : SDCallSeqStart<[SDTCisVT<0, i16>,
                                           SDTCisVT<1, i16>]>;
def SDT_C166CallSeqEnd   : SDCallSeqEnd<[SDTCisVT<0, i16>, SDTCisVT<1, i16>]>;
def callseq_start : SDNode<"ISD::CALLSEQ_START", SDT_C166CallSeqStart,
                           [SDNPHasChain, SDNPOutGlue]>;
def callseq_end   : SDNode<"ISD::CALLSEQ_END", SDT_C166CallSeqEnd,
                           [SDNPHasChain, SDNPOptInGlue, SDNPOutGlue]>;

//===----------------------------------------------------------------------===//
// Operands
//===----------------------------------------------------------------------===//

def imm16 : Operand<i16> {
  let PrintMethod = "printImm16";
}

def imm4 : Operand<i16>, ImmLeaf<i16, [{ return Imm >= 0 && Imm < 16; }]>;

// [Rw] or [Rw+#data16].
def memop : Operand<i16> {
  let PrintMethod = "printMemOperand";
  let MIOperandInfo = (ops GPR, i16imm);
}

// A 16-bit data address, used directly (MOV Rw, mem).
def absaddr : Operand<i16> {
  let PrintMethod = "printAbsAddr";
}

// A word register of R0..R7 used as its low byte: R5 prints as RL5.
def GPRLlo : RegisterOperand<GPRL, "printLowByte">;

def brtarget   : Operand<OtherVT>;
def calltarget : Operand<i16>;

def cccode : Operand<i16> {
  let PrintMethod = "printCondCode";
}

def addr : ComplexPattern<iPTR, 2, "SelectAddr", [frameindex], []>;

//===----------------------------------------------------------------------===//
// Instruction classes
//===----------------------------------------------------------------------===//

class C166Inst<int size, dag outs, dag ins, string asmstr, list<dag> pattern>
    : Instruction {
  let Namespace = "C166";
  let OutOperandList = outs;
  let InOperandList = ins;
  let AsmString = asmstr;
  let Pattern = pattern;
  let Size = size;
}

class C166Pseudo<dag outs, dag ins, string asmstr, list<dag> pattern>
    : C166Inst<0, outs, ins, asmstr, pattern> {
  let isPseudo = 1;
  let isCodeGenOnly = 1;
}

//===----------------------------------------------------------------------===//
// Pseudo instructions
//===----------------------------------------------------------------------===//

let Defs = [R0], Uses = [R0] in {
def ADJCALLSTACKDOWN : C166Pseudo<(outs), (ins i16imm:$amt1, i16imm:$amt2),
                                  "; ADJCALLSTACKDOWN $amt1, $amt2",
                                  [(callseq_start timm:$amt1, timm:$amt2)]>;
def ADJCALLSTACKUP   : C166Pseudo<(outs), (ins i16imm:$amt1, i16imm:$amt2),
                                  "; ADJCALLSTACKUP $amt1, $amt2",
                                  [(callseq_end timm:$amt1, timm:$amt2)]>;
}

// The address of a stack object. eliminateFrameIndex turns it into
// MOV Rd, R0 / ADD Rd, #offset.
let Defs = [PSW] in
def FRMIDX : C166Pseudo<(outs GPR:$rd), (ins memop:$addr),
                        "; FRMIDX $rd, $addr", [(set GPR:$rd, addr:$addr)]>;

//===----------------------------------------------------------------------===//
// Moves. Every move sets the N and Z flags on the C166.
//===----------------------------------------------------------------------===//

let Defs = [PSW] in {
let isMoveReg = 1, hasSideEffects = 0 in
def MOVrr : C166Inst<2, (outs GPR:$rd), (ins GPR:$rs), "MOV\t$rd, $rs", []>;

let isReMaterializable = 1, isAsCheapAsAMove = 1, isMoveImm = 1 in
def MOVri : C166Inst<4, (outs GPR:$rd), (ins imm16:$imm), "MOV\t$rd, #$imm",
                     [(set GPR:$rd, imm:$imm)]>;

let mayLoad = 1 in {
def MOVrm  : C166Inst<4, (outs GPR:$rd), (ins memop:$addr),
                      "MOV\t$rd, $addr", [(set GPR:$rd, (load addr:$addr))]>;
def MOVBrm : C166Inst<4, (outs GPRLlo:$rd), (ins memop:$addr),
                      "MOVB\t$rd, $addr", []>;
def MOVra  : C166Inst<4, (outs GPR:$rd), (ins absaddr:$addr),
                      "MOV\t$rd, $addr", []>;
def MOVBra : C166Inst<4, (outs GPRLlo:$rd), (ins absaddr:$addr),
                      "MOVB\t$rd, $addr", []>;
}

let mayStore = 1 in {
def MOVmr  : C166Inst<4, (outs), (ins memop:$addr, GPR:$rs),
                      "MOV\t$addr, $rs", [(store GPR:$rs, addr:$addr)]>;
def MOVBmr : C166Inst<4, (outs), (ins memop:$addr, GPRLlo:$rs),
                      "MOVB\t$addr, $rs", []>;
def MOVar  : C166Inst<4, (outs), (ins absaddr:$addr, GPR:$rs),
                      "MOV\t$addr, $rs", []>;
def MOVBar : C166Inst<4, (outs), (ins absaddr:$addr, GPRLlo:$rs),
                      "MOVB\t$addr, $rs", []>;
}

def MOVBZ : C166Inst<2, (outs GPR:$rd), (ins GPRLlo:$rs), "MOVBZ\t$rd, $rs",
                     []>;
def MOVBS : C166Inst<2, (outs GPR:$rd), (ins GPRLlo:$rs), "MOVBS\t$rd, $rs",
                     []>;

// User stack push and pop, for saving registers in the prologue/epilogue.
let Defs = [R0, PSW], Uses = [R0] in {
let mayStore = 1 in
def PUSHU : C166Inst<2, (outs), (ins GPR:$rs), "MOV\t[-R0], $rs", []>;
let mayLoad = 1 in
def POPU  : C166Inst<2, (outs GPR:$rd), (ins), "MOV\t$rd, [R0+]", []>;
}
} // Defs = [PSW]

// Byte loads and stores: i8 is not a legal type, so these come as
// extending loads and truncating stores of i16. The byte instructions use
// the low half of a word register in R0..R7.
def : Pat<(i16 (extloadi8 addr:$a)), (MOVBrm addr:$a)>;
def : Pat<(i16 (zextloadi8 addr:$a)), (MOVBZ (MOVBrm addr:$a))>;
def : Pat<(i16 (sextloadi8 addr:$a)), (MOVBS (MOVBrm addr:$a))>;
def : Pat<(truncstorei8 GPR:$v, addr:$a), (MOVBmr addr:$a, GPR:$v)>;

// Accesses to a global or a fixed address go through the DPPs directly.
// "op" is the address operand as (ins ...); !setdagop puts an instruction
// in front of it.
multiclass AbsAccess<dag a, dag op> {
  def : Pat<(i16 (load a)), !setdagop(op, MOVra)>;
  def : Pat<(store GPR:$v, a), !con(!setdagop(op, MOVar), (MOVar GPR:$v))>;
  def : Pat<(i16 (extloadi8 a)), !setdagop(op, MOVBra)>;
  def : Pat<(i16 (zextloadi8 a)), (MOVBZ !setdagop(op, MOVBra))>;
  def : Pat<(i16 (sextloadi8 a)), (MOVBS !setdagop(op, MOVBra))>;
  def : Pat<(truncstorei8 GPR:$v, a),
            !con(!setdagop(op, MOVBar), (MOVBar GPR:$v))>;
}
let AddedComplexity = 10 in {
defm : AbsAccess<(C166Wrapper tglobaladdr:$g), (ins tglobaladdr:$g)>;
defm : AbsAccess<(i16 imm:$a), (ins imm:$a)>;
}

def : Pat<(sext_inreg GPR:$r, i8), (MOVBS GPR:$r)>;

// Addresses as values.
def : Pat<(C166Wrapper tglobaladdr:$g),   (MOVri tglobaladdr:$g)>;
def : Pat<(C166Wrapper texternalsym:$s),  (MOVri texternalsym:$s)>;
def : Pat<(C166Wrapper tblockaddress:$b), (MOVri tblockaddress:$b)>;
def : Pat<(C166Wrapper tjumptable:$j),    (MOVri tjumptable:$j)>;

//===----------------------------------------------------------------------===//
// Two-operand ALU instructions: Rd := Rd op Rs, Rd := Rd op #imm16.
//===----------------------------------------------------------------------===//

multiclass ALU<string mnemonic, SDNode node, bit commutable> {
  let Constraints = "$src = $rd", Defs = [PSW] in {
    let isCommutable = commutable in
    def rr : C166Inst<2, (outs GPR:$rd), (ins GPR:$src, GPR:$rs),
                      !strconcat(mnemonic, "\t$rd, $rs"),
                      [(set GPR:$rd, (node GPR:$src, GPR:$rs))]>;
    def ri : C166Inst<4, (outs GPR:$rd), (ins GPR:$src, imm16:$imm),
                      !strconcat(mnemonic, "\t$rd, #$imm"),
                      [(set GPR:$rd, (node GPR:$src, imm:$imm))]>;
  }
}

defm ADD : ALU<"ADD", add, 1>;

// x + (-n) is printed as SUB x, #n.
def NegImm : SDNodeXForm<imm, [{
  return CurDAG->getTargetConstant(-N->getSExtValue(), SDLoc(N), MVT::i16);
}]>;
def negimm : ImmLeaf<i16, [{ return Imm < 0 && Imm != -32768; }], NegImm>;
defm SUB : ALU<"SUB", sub, 0>;
defm AND : ALU<"AND", and, 1>;
defm OR  : ALU<"OR",  or,  1>;
defm XOR : ALU<"XOR", xor, 1>;

let AddedComplexity = 1 in
def : Pat<(add GPR:$a, negimm:$n), (SUBri GPR:$a, (NegImm $n))>;

let Constraints = "$src = $rd", Defs = [PSW] in {
def NEG : C166Inst<2, (outs GPR:$rd), (ins GPR:$src), "NEG\t$rd",
                   [(set GPR:$rd, (ineg GPR:$src))]>;
let AddedComplexity = 1 in
def CPL : C166Inst<2, (outs GPR:$rd), (ins GPR:$src), "CPL\t$rd",
                   [(set GPR:$rd, (not GPR:$src))]>;
}

// Shifts and rotates: by the low four bits of a register, or by #0..15.
multiclass Shift<string mnemonic, SDNode node> {
  let Constraints = "$src = $rd", Defs = [PSW] in {
    def rr : C166Inst<2, (outs GPR:$rd), (ins GPR:$src, GPR:$rs),
                      !strconcat(mnemonic, "\t$rd, $rs"),
                      [(set GPR:$rd, (node GPR:$src, GPR:$rs))]>;
    def ri : C166Inst<2, (outs GPR:$rd), (ins GPR:$src, imm16:$n),
                      !strconcat(mnemonic, "\t$rd, #$n"),
                      [(set GPR:$rd, (node GPR:$src, imm4:$n))]>;
  }
}

defm SHL  : Shift<"SHL",  shl>;
defm SHR  : Shift<"SHR",  srl>;
defm ASHR : Shift<"ASHR", sra>;
defm ROL  : Shift<"ROL",  rotl>;
defm ROR  : Shift<"ROR",  rotr>;

// 32-bit add and subtract: ADD + ADDC, SUB + SUBC. The carry passes
// through the flags, which every register copy changes, so each pair is one
// pseudo instruction until it is printed.
def ADDCrr : C166Inst<2, (outs), (ins GPR:$a, GPR:$b), "ADDC\t$a, $b", []>;
def SUBCrr : C166Inst<2, (outs), (ins GPR:$a, GPR:$b), "SUBC\t$a, $b", []>;
let Constraints = "$alo = $lo, $ahi = $hi", Defs = [PSW] in {
let isCommutable = 1 in
def ADD32 : C166Pseudo<(outs GPR:$lo, GPR:$hi),
                       (ins GPR:$alo, GPR:$ahi, GPR:$blo, GPR:$bhi), "",
                       [(set GPR:$lo, GPR:$hi,
                             (C166add32 GPR:$alo, GPR:$ahi, GPR:$blo,
                                        GPR:$bhi))]>;
def SUB32 : C166Pseudo<(outs GPR:$lo, GPR:$hi),
                       (ins GPR:$alo, GPR:$ahi, GPR:$blo, GPR:$bhi), "",
                       [(set GPR:$lo, GPR:$hi,
                             (C166sub32 GPR:$alo, GPR:$ahi, GPR:$blo,
                                        GPR:$bhi))]>;
}

//===----------------------------------------------------------------------===//
// Multiply and divide through MDH:MDL. Each is one pseudo instruction until
// it is printed, so nothing can come between the operation and reading its
// result.
//===----------------------------------------------------------------------===//

def MULrr   : C166Inst<2, (outs), (ins GPR:$a, GPR:$b), "MUL\t$a, $b", []>;
def MULUrr  : C166Inst<2, (outs), (ins GPR:$a, GPR:$b), "MULU\t$a, $b", []>;
def DIVr    : C166Inst<2, (outs), (ins GPR:$b), "DIV\t$b", []>;
def DIVUr   : C166Inst<2, (outs), (ins GPR:$b), "DIVU\t$b", []>;
def MOVtoMDL   : C166Inst<4, (outs), (ins GPR:$a), "MOV\tMDL, $a", []>;
def MOVfromMDL : C166Inst<4, (outs GPR:$rd), (ins), "MOV\t$rd, MDL", []>;
def MOVfromMDH : C166Inst<4, (outs GPR:$rd), (ins), "MOV\t$rd, MDH", []>;

let Defs = [MDL, MDH, PSW] in {
let isCommutable = 1 in {
def MUL16   : C166Pseudo<(outs GPR:$rd), (ins GPR:$a, GPR:$b), "",
                         [(set GPR:$rd, (mul GPR:$a, GPR:$b))]>;
def MULHS16 : C166Pseudo<(outs GPR:$rd), (ins GPR:$a, GPR:$b), "",
                         [(set GPR:$rd, (mulhs GPR:$a, GPR:$b))]>;
def MULHU16 : C166Pseudo<(outs GPR:$rd), (ins GPR:$a, GPR:$b), "",
                         [(set GPR:$rd, (mulhu GPR:$a, GPR:$b))]>;
}
def SDIV16  : C166Pseudo<(outs GPR:$rd), (ins GPR:$a, GPR:$b), "",
                         [(set GPR:$rd, (sdiv GPR:$a, GPR:$b))]>;
def UDIV16  : C166Pseudo<(outs GPR:$rd), (ins GPR:$a, GPR:$b), "",
                         [(set GPR:$rd, (udiv GPR:$a, GPR:$b))]>;
def SREM16  : C166Pseudo<(outs GPR:$rd), (ins GPR:$a, GPR:$b), "",
                         [(set GPR:$rd, (srem GPR:$a, GPR:$b))]>;
def UREM16  : C166Pseudo<(outs GPR:$rd), (ins GPR:$a, GPR:$b), "",
                         [(set GPR:$rd, (urem GPR:$a, GPR:$b))]>;
}

//===----------------------------------------------------------------------===//
// Control flow
//===----------------------------------------------------------------------===//

// Pieces of the compare-and-branch pseudo instructions, for printing.
def CMPrr : C166Inst<2, (outs), (ins GPR:$a, GPR:$b), "CMP\t$a, $b", []>;
def CMPri : C166Inst<4, (outs), (ins GPR:$a, imm16:$b), "CMP\t$a, #$b", []>;
def JMPcc : C166Inst<4, (outs), (ins cccode:$cc, brtarget:$dst),
                     "JMP\t$cc, $dst", []>;

let isBranch = 1, isTerminator = 1 in {
let isBarrier = 1 in
def JMP : C166Inst<4, (outs), (ins brtarget:$dst), "JMP\tcc_UC, $dst",
                   [(br bb:$dst)]>;

// CMP + JMP cc, printed as two instructions. Kept as one so that no
// register copy, which would change the flags, can come in between.
let Defs = [PSW] in {
def BRCCrr : C166Pseudo<(outs),
                        (ins GPR:$a, GPR:$b, cccode:$cc, brtarget:$dst), "",
                        [(C166brcc GPR:$a, GPR:$b, timm:$cc, bb:$dst)]>;
def BRCCri : C166Pseudo<(outs),
                        (ins GPR:$a, imm16:$b, cccode:$cc, brtarget:$dst), "",
                        [(C166brcc GPR:$a, imm:$b, timm:$cc, bb:$dst)]>;
}

let isBarrier = 1, isIndirectBranch = 1 in
def JMPI : C166Inst<2, (outs), (ins GPR:$rs), "JMPI\tcc_UC, [$rs]",
                    [(brind GPR:$rs)]>;
}

let usesCustomInserter = 1, Defs = [PSW] in {
def SELECTrr : C166Pseudo<(outs GPR:$rd),
                          (ins GPR:$t, GPR:$f, GPR:$a, GPR:$b, cccode:$cc), "",
                          [(set GPR:$rd, (C166selectcc GPR:$t, GPR:$f, GPR:$a,
                                                       GPR:$b, timm:$cc))]>;
def SELECTri : C166Pseudo<(outs GPR:$rd),
                          (ins GPR:$t, GPR:$f, GPR:$a, imm16:$b, cccode:$cc),
                          "",
                          [(set GPR:$rd, (C166selectcc GPR:$t, GPR:$f, GPR:$a,
                                                       imm:$b, timm:$cc))]>;
}

// Calls. The return address goes on the system stack; arguments and locals
// are on the user stack (R0).
let isCall = 1, Uses = [R0] in {
def CALL  : C166Inst<4, (outs), (ins calltarget:$dst, variable_ops),
                     "CALL\t$dst", []>;
def CALLI : C166Inst<2, (outs), (ins GPR:$rs, variable_ops),
                     "CALLI\tcc_UC, [$rs]", [(C166call GPR:$rs)]>;
}
def : Pat<(C166call tglobaladdr:$dst), (CALL tglobaladdr:$dst)>;
def : Pat<(C166call texternalsym:$dst), (CALL texternalsym:$dst)>;

let isReturn = 1, isTerminator = 1, isBarrier = 1, hasSideEffects = 0 in {
def RET  : C166Inst<2, (outs), (ins), "RET", [(C166ret)]>;
// Interrupt functions return with RETI (the epilogue puts it in place of
// RET).
def RETI : C166Inst<2, (outs), (ins), "RETI", []>;
}

// The multiply/divide unit in an interrupt frame: MDC is cleared (and an
// interrupted MUL/DIV restarted on RETI, as MDRIU says), then MDH and MDL
// are saved on the system stack.
let hasSideEffects = 1, Defs = [PSW] in {
def SAVEMD    : C166Inst<8, (outs), (ins),
                         "SCXT\tMDC, #0010H\n\tPUSH\tMDH\n\tPUSH\tMDL", []>;
def RESTOREMD : C166Inst<6, (outs), (ins),
                         "POP\tMDL\n\tPOP\tMDH\n\tPOP\tMDC", []>;
}

//===----------------------------------------------------------------------===//
// Bits: SFR bits and _atbit() bits, used by their A166 names (IEN, P2.3).
// They come from _sfrbit/_atbit declarations, which are _Bool variables the
// back end recognises (C166ISelDAGToDAG.cpp, isBitGlobal).
//===----------------------------------------------------------------------===//

def bitglobal : PatLeaf<(tglobaladdr), [{
  return isBitGlobal(cast<GlobalAddressSDNode>(N)->getGlobal());
}]>;
def bitsym : Operand<i16>;

let Defs = [PSW] in {
let mayLoad = 1 in
def BITLD : C166Pseudo<(outs GPR:$rd), (ins bitsym:$bit), "", []>;
let mayStore = 1 in {
def BSET  : C166Inst<2, (outs), (ins bitsym:$bit), "BSET\t$bit", []>;
def BCLR  : C166Inst<2, (outs), (ins bitsym:$bit), "BCLR\t$bit", []>;
def BMOVbr : C166Inst<4, (outs), (ins bitsym:$bit, GPR:$rs),
                      "BMOV\t$bit, $rs.0", []>;
}
def BMOVrb : C166Inst<4, (outs), (ins GPR:$rd, bitsym:$bit),
                      "BMOV\t$rd.0, $bit", []>;
}

let AddedComplexity = 20 in {
foreach ld = [zextloadi8, extloadi8] in
def : Pat<(i16 (ld (C166Wrapper bitglobal:$g))), (BITLD tglobaladdr:$g)>;
def : Pat<(truncstorei8 (i16 0), (C166Wrapper bitglobal:$g)),
          (BCLR tglobaladdr:$g)>;
def : Pat<(truncstorei8 (i16 1), (C166Wrapper bitglobal:$g)),
          (BSET tglobaladdr:$g)>;
def : Pat<(truncstorei8 GPR:$v, (C166Wrapper bitglobal:$g)),
          (BMOVbr tglobaladdr:$g, GPR:$v)>;
}
