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
  // TASKING Classic predefines _C166 and the memory model; only the small
  // model exists so far.
  Builder.defineMacro("_C166");
  Builder.defineMacro("_MODEL", "'s'");
}
