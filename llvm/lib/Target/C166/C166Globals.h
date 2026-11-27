//===-- C166Globals.h - TASKING declarations the back end knows --*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Clang turns the TASKING keywords into sections and asm labels (see
// clang/lib/Basic/Targets/C166.cpp); these functions recognise them.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_C166_C166GLOBALS_H
#define LLVM_LIB_TARGET_C166_C166GLOBALS_H

#include "llvm/ADT/StringRef.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/GlobalObject.h"
#include "llvm/IR/GlobalValue.h"
#include <optional>

namespace llvm {
namespace C166 {

inline StringRef sectionOf(const GlobalValue *GV) {
  if (const auto *GO = dyn_cast<GlobalObject>(GV))
    return GO->getSection();
  return "";
}

/// _sfr, _esfr, _xsfr: a register used by its A166 name.
inline bool isSFR(const GlobalValue *GV) {
  return sectionOf(GV) == ".c166.sfr";
}

/// _sfrbit, or a bit from _atbit(): used by its A166 name (IEN, P2.3).
inline bool isBit(const GlobalValue *GV) {
  if (sectionOf(GV) == ".c166.bit")
    return true;
  StringRef Name = GV->getName();
  return Name.starts_with("\1") && Name.contains('.');
}

/// _bitword: a word in the bit-addressable RAM.
inline bool isBitword(const GlobalValue *GV) {
  return sectionOf(GV) == ".c166.bitword";
}

/// A number from C source: 0x1F, 31, 037, with U/L suffixes.
inline std::optional<uint64_t> parseNumber(StringRef S) {
  S = S.trim().rtrim("uUlL");
  uint64_t V;
  if (S.getAsInteger(0, V))
    return std::nullopt;
  return V;
}

/// _at(address).
inline std::optional<uint64_t> atAddress(const GlobalValue *GV) {
  StringRef Sec = sectionOf(GV);
  if (!Sec.consume_front(".c166.at."))
    return std::nullopt;
  return parseNumber(Sec);
}

/// _interrupt(n): the vector number, or -1 for a symbolic interrupt (no
/// vector, as in TASKING).
inline std::optional<int> interruptNumber(const Function &F) {
  StringRef Sec = F.getSection();
  if (!Sec.consume_front(".c166.interrupt."))
    return std::nullopt;
  Sec = Sec.trim();
  if (Sec == "-1")
    return -1;
  if (std::optional<uint64_t> N = parseNumber(Sec))
    return static_cast<int>(*N);
  return std::nullopt;
}

} // namespace C166
} // namespace llvm

#endif // LLVM_LIB_TARGET_C166_C166GLOBALS_H
