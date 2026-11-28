//===-- C166MCAsmInfo.h - C166 asm properties -===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_C166_MCTARGETDESC_C166MCASMINFO_H
#define LLVM_LIB_TARGET_C166_MCTARGETDESC_C166MCASMINFO_H

#include "llvm/MC/MCAsmInfoELF.h"

namespace llvm {

class Triple;

/// Assembly in Keil A166 syntax, for openc166. Sections are printed by
/// C166TargetAsmStreamer, which knows which section is open.
class C166MCAsmInfo : public MCAsmInfoELF {
  void anchor() override;

public:
  explicit C166MCAsmInfo(const Triple &TT, const MCTargetOptions &Options);

  MCSection *getStackSection(MCContext &Ctx, bool Exec) const override {
    return nullptr;
  }

  /// A166 names: letters, digits, '_' and '?', and '.' in bit names.
  bool isAcceptableChar(char C) const override;

  void printSpecifierExpr(raw_ostream &OS,
                          const MCSpecifierExpr &Expr) const override;
  bool printDataValue(raw_ostream &OS, const MCExpr &Value,
                      unsigned Size) const override;
  void printOperandOf(raw_ostream &OS, const MCExpr &E) const;

  bool printFill(raw_ostream &OS, const MCSection *Section, uint64_t NumBytes,
                 uint8_t Value) const override;
  bool printAlignmentDirective(raw_ostream &OS, Align Alignment,
                               std::optional<int64_t> Value,
                               unsigned ValueSize,
                               unsigned MaxBytesToEmit) const override;
};

} // namespace llvm

#endif // LLVM_LIB_TARGET_C166_MCTARGETDESC_C166MCASMINFO_H
