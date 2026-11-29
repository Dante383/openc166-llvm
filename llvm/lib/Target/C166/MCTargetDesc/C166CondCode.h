//===-- C166CondCode.h - C166 condition codes -------------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_C166_MCTARGETDESC_C166CONDCODE_H
#define LLVM_LIB_TARGET_C166_MCTARGETDESC_C166CONDCODE_H

#include "llvm/Support/ErrorHandling.h"

namespace llvm {
namespace C166CC {

/// Conditions of JMP cc after CMP a, b, by their A166 names.
enum CondCode {
  EQ,
  NE,
  ULT,
  ULE,
  UGT,
  UGE,
  SLT,
  SLE,
  SGT,
  SGE,
  N,  // negative: after an instruction that set the flags from a value
  NN, // not negative
  C,  // carry (or borrow) out of the instruction just before
  NC,
  V,  // signed overflow of the instruction just before
  NV,
};

inline const char *name(unsigned CC) {
  switch (CC) {
  case EQ:  return "cc_EQ";
  case NE:  return "cc_NE";
  case ULT: return "cc_ULT";
  case ULE: return "cc_ULE";
  case UGT: return "cc_UGT";
  case UGE: return "cc_UGE";
  case SLT: return "cc_SLT";
  case SLE: return "cc_SLE";
  case SGT: return "cc_SGT";
  case SGE: return "cc_SGE";
  case N:   return "cc_N";
  case NN:  return "cc_NN";
  case C:   return "cc_C";
  case NC:  return "cc_NC";
  case V:   return "cc_V";
  case NV:  return "cc_NV";
  }
  llvm_unreachable("unknown condition code");
}

inline CondCode reverse(unsigned CC) {
  switch (CC) {
  case EQ:  return NE;
  case NE:  return EQ;
  case ULT: return UGE;
  case ULE: return UGT;
  case UGT: return ULE;
  case UGE: return ULT;
  case SLT: return SGE;
  case SLE: return SGT;
  case SGT: return SLE;
  case SGE: return SLT;
  case N:   return NN;
  case NN:  return N;
  case C:   return NC;
  case NC:  return C;
  case V:   return NV;
  case NV:  return V;
  }
  llvm_unreachable("unknown condition code");
}

/// The condition for CMP b, a that CC is for CMP a, b. Only the
/// conditions of a compare have one.
inline CondCode swap(unsigned CC) {
  switch (CC) {
  case EQ:  return EQ;
  case NE:  return NE;
  case ULT: return UGT;
  case ULE: return UGE;
  case UGT: return ULT;
  case UGE: return ULE;
  case SLT: return SGT;
  case SLE: return SGE;
  case SGT: return SLT;
  case SGE: return SLE;
  }
  llvm_unreachable("condition without a swapped form");
}

} // namespace C166CC
} // namespace llvm

#endif // LLVM_LIB_TARGET_C166_MCTARGETDESC_C166CONDCODE_H
