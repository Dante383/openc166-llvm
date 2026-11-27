//===-- C166InstrInfo.td - C166 instructions -*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Instructions print in Keil A166 syntax, which openc166 assembles. Only the
// instructions the code generator selects are described here; encodings
// stay in openc166's instruction table.
//
//===----------------------------------------------------------------------===//

//===----------------------------------------------------------------------===//
// Nodes
//===----------------------------------------------------------------------===//

def C166ret : SDNode<"C166ISD::RET", SDTNone,
                     [SDNPHasChain, SDNPOptInGlue, SDNPVariadic]>;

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

//===----------------------------------------------------------------------===//
// Moves. MOV sets the N and Z flags on the C166.
//===----------------------------------------------------------------------===//

let Defs = [PSW] in {
let isMoveReg = 1, hasSideEffects = 0 in
def MOVrr : C166Inst<2, (outs GPR:$rd), (ins GPR:$rs), "MOV\t$rd, $rs", []>;

let isReMaterializable = 1, isAsCheapAsAMove = 1, isMoveImm = 1 in
def MOVri : C166Inst<4, (outs GPR:$rd), (ins imm16:$imm), "MOV\t$rd, #$imm",
                     [(set GPR:$rd, imm:$imm)]>;
}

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
defm SUB : ALU<"SUB", sub, 0>;
defm AND : ALU<"AND", and, 1>;
defm OR  : ALU<"OR",  or,  1>;
defm XOR : ALU<"XOR", xor, 1>;

//===----------------------------------------------------------------------===//
// Control flow
//===----------------------------------------------------------------------===//

let isReturn = 1, isTerminator = 1, isBarrier = 1, hasSideEffects = 0 in
def RET : C166Inst<2, (outs), (ins), "RET", [(C166ret)]>;
