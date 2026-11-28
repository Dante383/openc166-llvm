//===-- C166CallingConv.td - C166 calling convention -*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// TASKING C166/ST10 Classic (C compiler manual v8.9, sections 3.6 and 3.15).
// Arguments are assigned in C++ (CC_C166 in C166ISelLowering.cpp), because
// Classic's rules depend on what came before: once one argument is on the
// stack, all later ones are too.
//
//===----------------------------------------------------------------------===//

def RetCC_C166 : CallingConv<[
  CCIfType<[i8], CCPromoteToType<i16>>,
  CCIfType<[i16], CCAssignToReg<[R4, R5]>>
]>;

def CSR_C166 : CalleeSavedRegs<(add R6, R7, R8, R9)>;

// An interrupt function saves every register it uses (R0 is the user stack
// pointer of the interrupted code, which it shares).
def CSR_C166_Interrupt : CalleeSavedRegs<(add (sequence "R%u", 1, 15))>;

// An interrupt function with _using(bank) runs in a register bank of its
// own, so it saves no registers.
def CSR_C166_Bank : CalleeSavedRegs<(add)>;
