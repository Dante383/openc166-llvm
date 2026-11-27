//===-- C166TargetStreamer.h - C166 target streamer -===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_C166_MCTARGETDESC_C166TARGETSTREAMER_H
#define LLVM_LIB_TARGET_C166_MCTARGETDESC_C166TARGETSTREAMER_H

#include "llvm/MC/MCStreamer.h"
#include <string>

namespace llvm {

class formatted_raw_ostream;

/// Writes the parts of an A166 source file that have no ELF counterpart:
/// the $CASE control, SECTION ... ENDS around each section, and END.
class C166TargetAsmStreamer : public MCTargetStreamer {
  formatted_raw_ostream &OS;
  std::string ModuleName = "MODULE";
  std::string OpenSection;
  bool Started = false;
  bool Segmented = false;

  void start(raw_ostream &OS);

public:
  C166TargetAsmStreamer(MCStreamer &S, formatted_raw_ostream &OS);

  /// Base of the section names, made from the source file name as TASKING
  /// does: "long file.name.c" -> "LONG_FILE_NAME".
  void setModuleName(StringRef SourceFileName);

  /// Far code (the small model): $SEGMENTED, so that code can lie above
  /// 64 KB. Near data stays in the first 64 KB with DPPn = n.
  void setSegmented(bool S) { Segmented = S; }

  void changeSection(const MCSection *CurSection, MCSection *Section,
                     uint32_t SubSection, raw_ostream &OS) override;
  void finish() override;
};

namespace C166 {
/// Whether the A166 section for Section is in ROM (code, constants and
/// initial values), where data must be bytes rather than reserved space.
bool isRomSection(const MCSection &Section);
} // namespace C166

} // namespace llvm

#endif // LLVM_LIB_TARGET_C166_MCTARGETDESC_C166TARGETSTREAMER_H
