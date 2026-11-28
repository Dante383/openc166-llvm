//===-- C166MachineFunctionInfo.h - C166 per-function state -----*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_C166_C166MACHINEFUNCTIONINFO_H
#define LLVM_LIB_TARGET_C166_C166MACHINEFUNCTIONINFO_H

#include "llvm/CodeGen/MachineFunction.h"
#include <optional>

namespace llvm {

class C166MachineFunctionInfo : public MachineFunctionInfo {
  /// Frame index of the first variadic argument on the user stack.
  int VarArgsFrameIndex = 0;
  /// TASKING's return block (a struct or double result): the fixed object
  /// above the stack arguments, whose address the function returns in R4.
  std::optional<int> RetBlockFrameIndex;

public:
  C166MachineFunctionInfo(const Function &F, const TargetSubtargetInfo *STI) {}

  MachineFunctionInfo *
  clone(BumpPtrAllocator &Allocator, MachineFunction &DestMF,
        const DenseMap<MachineBasicBlock *, MachineBasicBlock *> &Src2DstMBB)
      const override {
    return DestMF.cloneInfo<C166MachineFunctionInfo>(*this);
  }

  int getVarArgsFrameIndex() const { return VarArgsFrameIndex; }
  void setVarArgsFrameIndex(int FI) { VarArgsFrameIndex = FI; }
  std::optional<int> getRetBlockFrameIndex() const { return RetBlockFrameIndex; }
  void setRetBlockFrameIndex(int FI) { RetBlockFrameIndex = FI; }
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_C166_C166MACHINEFUNCTIONINFO_H
