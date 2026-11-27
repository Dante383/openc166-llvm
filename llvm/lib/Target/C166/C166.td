//===-- C166.td - Describe the C166 target machine -*- tablegen -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Infineon C166/C167 and ST10. The calling convention and naming follow the
// TASKING C166/ST10 Classic compiler; see docs/c-compiler-design.md in the
// openc166 repository.
//
//===----------------------------------------------------------------------===//

include "llvm/Target/Target.td"

include "C166RegisterInfo.td"
include "C166CallingConv.td"
include "C166InstrInfo.td"

defm : RemapAllTargetPseudoPointerOperands<GPR>;

def C166InstrInfo : InstrInfo;

def : Processor<"generic", NoItineraries, []>;
def : Processor<"c167", NoItineraries, []>;
def : Processor<"c167cs", NoItineraries, []>;

def C166 : Target {
  let InstructionSet = C166InstrInfo;
}
