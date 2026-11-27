//===-- C166Subtarget.cpp - C166 subtarget information -===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "C166Subtarget.h"
#include "C166.h"
#include "C166SelectionDAGInfo.h"

using namespace llvm;

#define DEBUG_TYPE "c166-subtarget"

#define GET_SUBTARGETINFO_TARGET_DESC
#define GET_SUBTARGETINFO_CTOR
#include "C166GenSubtargetInfo.inc"

void C166Subtarget::anchor() {}

static StringRef defaultCPU(const std::string &CPU) {
  return CPU.empty() ? StringRef("generic") : StringRef(CPU);
}

C166Subtarget::C166Subtarget(const Triple &TT, const std::string &CPU,
                             const std::string &FS, const TargetMachine &TM)
    : C166GenSubtargetInfo(TT, defaultCPU(CPU), defaultCPU(CPU), FS),
      InstrInfo(*this), FrameLowering(), TLInfo(TM, *this),
      TSInfo(std::make_unique<C166SelectionDAGInfo>()) {}

C166Subtarget::~C166Subtarget() = default;
