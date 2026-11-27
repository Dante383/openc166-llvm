//===--- C166.cpp - Implement C166 target feature support -----------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "C166.h"
#include "clang/Basic/MacroBuilder.h"

using namespace clang;
using namespace clang::targets;

const char *const C166TargetInfo::GCCRegNames[] = {
    "r0", "r1", "r2",  "r3",  "r4",  "r5",  "r6",  "r7",
    "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15"};

ArrayRef<const char *> C166TargetInfo::getGCCRegNames() const {
  return llvm::ArrayRef(GCCRegNames);
}

void C166TargetInfo::getTargetDefines(const LangOptions &Opts,
                                      MacroBuilder &Builder) const {
  Builder.defineMacro("__c166__");
  Builder.defineMacro("__C166__");
  // TASKING C166/ST10 Classic (C compiler manual v8.9, section 3.5).
  Builder.defineMacro("_C166", "89");
  Builder.defineMacro("_CPUTYPE", "0x167");
  Builder.defineMacro("_MODEL", "'s'");
  Builder.defineMacro("_USMLIB", "_nousm");
  // -mdouble=32 (TASKING's -F) makes double the same as float.
  if (getDoubleWidth() == 32)
    Builder.defineMacro("_SINGLE_FP");
  else
    Builder.defineMacro("_DOUBLE_FP");

  // The TASKING keywords. They are spelt with a leading underscore and a
  // lower-case letter, names that C reserves for the implementation. Each
  // marks a declaration with a section (or asm label) that the back end
  // turns into the right A166:
  //   .c166.sfr        a special function register, used by its name
  //   .c166.bit        a bit, used by its name (BSET, BCLR, BMOV, JB)
  //   NAME.n (label)   bit n of NAME, from _atbit()
  //   .c166.bitword    a word in the bit-addressable RAM
  //   .c166.at.ADDR    a variable at a fixed address, from _at()
  //   .c166.interrupt.N  an interrupt function for vector N
  Builder.defineMacro("_sfr",
                      "extern volatile unsigned int "
                      "__attribute__((section(\".c166.sfr\")))");
  Builder.defineMacro("_esfr", "_sfr");
  Builder.defineMacro("_xsfr", "_sfr");
  Builder.defineMacro("_sfrbit", "extern volatile _Bool "
                                 "__attribute__((section(\".c166.bit\")))");
  Builder.defineMacro("_esfrbit", "_sfrbit");
  Builder.defineMacro("_atbit(name, offset)", "__asm__(#name \".\" #offset)");
  Builder.defineMacro("_bit", "_Bool");
  Builder.defineMacro("_bitword",
                      "volatile unsigned int "
                      "__attribute__((section(\".c166.bitword\")))");
  Builder.defineMacro("_at(address)",
                      "__attribute__((section(\".c166.at.\" #address)))");
  Builder.defineMacro("_interrupt(number)",
                      "__attribute__((section(\".c166.interrupt.\" "
                      "#number), used))");
  // Interrupt frames push the registers they use (Classic's _using(push));
  // register bank switching is not implemented, so _using() names nothing.
  Builder.defineMacro("_using(bank)", "");
  Builder.defineMacro("_inline", "static inline __attribute__((always_inline))");
  Builder.defineMacro("_noinline", "__attribute__((noinline))");
  // The small model: all data is near.
  Builder.defineMacro("_near", "");
  Builder.defineMacro("_system", "");
  Builder.defineMacro("_iram", "");
  Builder.defineMacro("_bita", "");
  for (const char *Far : {"_far", "_huge", "_shuge", "_xnear"})
    Builder.defineMacro(Far, std::string("_Pragma(\"GCC error \\\"") + Far +
                                 " is not supported yet (small memory model "
                                 "only)\\\"\")");
}
