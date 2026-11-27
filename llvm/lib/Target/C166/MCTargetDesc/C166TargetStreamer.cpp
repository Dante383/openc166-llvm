//===-- C166TargetStreamer.cpp - C166 target streamer -===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "C166TargetStreamer.h"
#include "llvm/MC/MCSection.h"
#include "llvm/Support/FormattedStream.h"
#include "llvm/Support/Path.h"

using namespace llvm;

C166TargetAsmStreamer::C166TargetAsmStreamer(MCStreamer &S,
                                             formatted_raw_ostream &OS)
    : MCTargetStreamer(S), OS(OS) {}

void C166TargetAsmStreamer::setModuleName(StringRef SourceFileName) {
  StringRef Base = sys::path::filename(SourceFileName);
  size_t Dot = Base.rfind('.');
  if (Dot != StringRef::npos && Dot != 0)
    Base = Base.substr(0, Dot);
  std::string Name;
  for (char C : Base)
    Name += isAlnum(C) ? toUpper(C) : '_';
  if (Name.empty())
    Name = "MODULE";
  if (isDigit(Name[0]))
    Name[0] = '_';
  ModuleName = Name;
}

void C166TargetAsmStreamer::start(raw_ostream &Out) {
  if (Started)
    return;
  Started = true;
  // No macro processing, as in Keil C166's output: LLVM's comments contain
  // '%', which would start an MPL call. C names are case-sensitive.
  Out << "$NOMACRO\n$CASE\n";
}

namespace {
struct KeilSection {
  std::string Name;
  const char *Attributes;
};
} // namespace

// Code and constants are named after the module, as TASKING names them
// ("main.c" -> MAIN_PR). Variables go into sections shared by all modules,
// which openc166 combines in module order, so the startup code finds all
// of them through ?SECTION_START?/?SECTION_SIZE?:
//   C166_BSS        zero-initialised variables, cleared by the startup code
//   C166_DATA       initialised variables
//   C166_DATA_INIT  their initial values, copied to C166_DATA at startup
static KeilSection classify(StringRef ELFName, const std::string &Module) {
  if (ELFName.starts_with(".text"))
    return {Module + "_PR", "CODE WORD PUBLIC 'CPROGRAM'"};
  if (ELFName.starts_with(".rodata"))
    return {Module + "_NC", "DATA WORD PUBLIC 'CNEARROM'"};
  if (ELFName.starts_with(".bss"))
    return {"C166_BSS", "DATA WORD PUBLIC 'CNEAR'"};
  if (ELFName.starts_with(".c166.data_init"))
    return {"C166_DATA_INIT", "DATA WORD PUBLIC 'CNEARROM'"};
  return {"C166_DATA", "DATA WORD PUBLIC 'CNEAR'"};
}

void C166TargetAsmStreamer::changeSection(const MCSection *CurSection,
                                          MCSection *Section,
                                          uint32_t SubSection,
                                          raw_ostream &Out) {
  start(Out);
  KeilSection K = classify(Section->getName(), ModuleName);
  const std::string &Name = K.Name;
  if (Name == OpenSection)
    return;
  if (!OpenSection.empty())
    Out << OpenSection << "\tENDS\n";
  Out << Name << "\tSECTION\t" << K.Attributes << '\n';
  OpenSection = Name;
}

void C166TargetAsmStreamer::finish() {
  start(OS);
  if (!OpenSection.empty())
    OS << OpenSection << "\tENDS\n";
  OpenSection.clear();
  OS << "\tEND\n";
}
