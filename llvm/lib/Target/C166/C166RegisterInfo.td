//===-- C166RegisterInfo.td - C166 registers -*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

class C166Reg<bits<16> num, string n> : Register<n> {
  let HWEncoding = num;
  let Namespace = "C166";
}

// General purpose word registers. Byte registers (RL0..RH7) come later as
// sub-registers of R0..R7.
foreach i = 0 - 15 in
  def R#i : C166Reg<i, "R"#i>, DwarfRegNum<[i]>;

// Processor status word: the flags that compares and ALU instructions set.
def PSW : C166Reg<0, "PSW">;

// Allocation order: caller-saved registers first (TASKING: R1-R5, R10-R15),
// then the callee-saved R6-R9. R0 is the user stack pointer and reserved.
def GPR : RegisterClass<"C166", [i16], 16,
                        (add R4, R5, R1, R2, R3, R10, R11, R12, R13, R14, R15,
                             R6, R7, R8, R9, R0)>;

def CCR : RegisterClass<"C166", [i16], 16, (add PSW)> {
  let CopyCost = -1;
  let isAllocatable = 0;
}
