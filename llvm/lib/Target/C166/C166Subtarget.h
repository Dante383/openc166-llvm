//===-- C166Subtarget.h - C166 subtarget information -===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_C166_C166SUBTARGET_H
#define LLVM_LIB_TARGET_C166_C166SUBTARGET_H

#include "C166FrameLowering.h"
#include "C166ISelLowering.h"
#include "C166InstrInfo.h"
#include "llvm/CodeGen/SelectionDAGTargetInfo.h"
#include "llvm/CodeGen/TargetSubtargetInfo.h"
#include <memory>
#include <string>

#define GET_SUBTARGETINFO_HEADER
#include "C166GenSubtargetInfo.inc"

namespace llvm {

class C166Subtarget : public C166GenSubtargetInfo {
  virtual void anchor();
  C166InstrInfo InstrInfo;
  C166FrameLowering FrameLowering;
  C166TargetLowering TLInfo;
  std::unique_ptr<const SelectionDAGTargetInfo> TSInfo;

public:
  C166Subtarget(const Triple &TT, const std::string &CPU,
                const std::string &FS, const TargetMachine &TM);
  ~C166Subtarget() override;

  void ParseSubtargetFeatures(StringRef CPU, StringRef TuneCPU, StringRef FS);

  const C166InstrInfo *getInstrInfo() const override { return &InstrInfo; }
  const C166FrameLowering *getFrameLowering() const override {
    return &FrameLowering;
  }
  const C166TargetLowering *getTargetLowering() const override {
    return &TLInfo;
  }
  const C166RegisterInfo *getRegisterInfo() const override {
    return &InstrInfo.getRegisterInfo();
  }
  const SelectionDAGTargetInfo *getSelectionDAGInfo() const override {
    return TSInfo.get();
  }
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_C166_C166SUBTARGET_H
