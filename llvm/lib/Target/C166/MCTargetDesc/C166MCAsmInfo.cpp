//===-- C166MCAsmInfo.cpp - C166 asm properties -===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "C166MCAsmInfo.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

void C166MCAsmInfo::anchor() {}

C166MCAsmInfo::C166MCAsmInfo(const Triple &TT, const MCTargetOptions &Options)
    : MCAsmInfoELF(Options) {
  CodePointerSize = 2;
  CalleeSaveStackSlotSize = 2;
  IsLittleEndian = true;
  MinInstAlignment = 2;

  CommentString = ";";
  // A166 names may contain '?', not '.', so local labels start with "?L".
  InternalSymbolPrefix = "?L";

  GlobalDirective = "\tPUBLIC\t";
  HasDotTypeDotSizeDirective = false;
  HasSingleParameterDotFile = false;
  HasIdentDirective = false;
  HasFunctionAlignment = false;

  Data8bitsDirective = "\tDB\t";
  Data16bitsDirective = "\tDW\t";
  // No DD: A166 aligns DD to 4 bytes, and a label on its own line keeps
  // the address before the alignment. 32-bit values are written as two DW.
  Data32bitsDirective = nullptr;
  Data64bitsDirective = nullptr;
  ZeroDirective = "\tDSB\t";
  AsciiDirective = nullptr;
  AscizDirective = nullptr;

  // openc166 assembles the output; there is no integrated assembler.
  UseIntegratedAssembler = false;
  SupportsDebugInformation = false;
  ExceptionsType = ExceptionHandling::None;
}

bool C166MCAsmInfo::printAlignmentDirective(raw_ostream &OS, Align Alignment,
                                            std::optional<int64_t> Value,
                                            unsigned ValueSize,
                                            unsigned MaxBytesToEmit) const {
  // Words are the largest alignment the C166 needs, and A166 has only
  // EVEN. LLVM asks for more on its own (16 bytes for any large initialised
  // global), so anything above 2 bytes gets word alignment too.
  if (Alignment.value() >= 2)
    OS << "\tEVEN";
  return true;
}

bool C166MCAsmInfo::isAcceptableChar(char C) const {
  // '.' only appears in bit names (P2.3); C names never contain it.
  return isAlnum(C) || C == '_' || C == '?' || C == '.';
}
