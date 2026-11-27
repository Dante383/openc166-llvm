//===-- C166FrameLowering.h - C166 frame lowering -===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_C166_C166FRAMELOWERING_H
#define LLVM_LIB_TARGET_C166_C166FRAMELOWERING_H

#include "llvm/CodeGen/TargetFrameLowering.h"

namespace llvm {

/// Locals and saved registers live on the user stack, addressed through R0;
/// the system stack holds only return addresses.
class C166FrameLowering : public TargetFrameLowering {
public:
  C166FrameLowering()
      : TargetFrameLowering(TargetFrameLowering::StackGrowsDown, Align(2), 0) {
  }

  void emitPrologue(MachineFunction &MF, MachineBasicBlock &MBB) const override;
  void emitEpilogue(MachineFunction &MF, MachineBasicBlock &MBB) const override;

protected:
  bool hasFPImpl(const MachineFunction &MF) const override { return false; }
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_C166_C166FRAMELOWERING_H
