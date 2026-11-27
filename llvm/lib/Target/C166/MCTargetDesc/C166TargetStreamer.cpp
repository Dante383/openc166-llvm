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
  const char *Suffix;
  const char *Attributes;
};
} // namespace

// Section names and classes after TASKING Classic's (C compiler manual,
// "Naming convention"), for the small memory model.
static KeilSection classify(StringRef ELFName) {
  if (ELFName.starts_with(".text"))
    return {"_PR", "CODE WORD PUBLIC 'CPROGRAM'"};
  if (ELFName.starts_with(".rodata"))
    return {"_NC", "DATA WORD PUBLIC 'CNEARROM'"};
  if (ELFName.starts_with(".bss"))
    return {"_NB", "DATA WORD PUBLIC 'CNEAR'"};
  return {"_NI", "DATA WORD PUBLIC 'CINITIRAM'"};
}

void C166TargetAsmStreamer::changeSection(const MCSection *CurSection,
                                          MCSection *Section,
                                          uint32_t SubSection,
                                          raw_ostream &Out) {
  start(Out);
  KeilSection K = classify(Section->getName());
  std::string Name = ModuleName + K.Suffix;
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
