//===-- C166CallingConv.td - C166 calling convention -*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// TASKING C166/ST10 Classic: arguments in R12-R15, results in R4/R5, R6-R9
// saved by the callee (C compiler manual v8.9, sections 3.6 and 3.15).
// Still to do: Classic puts every argument after the first stack argument
// on the stack too, never starts a 32-bit argument in R15, and passes
// float/double/struct arguments on the stack.
//
//===----------------------------------------------------------------------===//

def CC_C166 : CallingConv<[
  CCIfType<[i8], CCPromoteToType<i16>>,
  CCIfType<[i16], CCAssignToReg<[R12, R13, R14, R15]>>,
  CCIfType<[i16], CCAssignToStack<2, 2>>
]>;

def RetCC_C166 : CallingConv<[
  CCIfType<[i8], CCPromoteToType<i16>>,
  CCIfType<[i16], CCAssignToReg<[R4, R5]>>
]>;

def CSR_C166 : CalleeSavedRegs<(add R6, R7, R8, R9)>;
