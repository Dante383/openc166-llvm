//===-- C166MCExpr.h - C166 expression specifiers ---------------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_LIB_TARGET_C166_MCTARGETDESC_C166MCEXPR_H
#define LLVM_LIB_TARGET_C166_MCTARGETDESC_C166MCEXPR_H

namespace llvm {
namespace C166MCExpr {

/// Specifiers of MCSpecifierExpr, A166's address operators.
enum Specifier : unsigned {
  NONE,
  SOF, // segment offset
  SEG, // segment number
  FAR, // a whole far address in data: DW SOF x / DW SEG x
  POF, // page offset
  PAG, // page number
  FARPAGE, // a whole _far address in data: DW POF x / DW PAG x
  NOF, // near address through the DPP that holds the page (openc166)
};

} // namespace C166MCExpr
} // namespace llvm

#endif // LLVM_LIB_TARGET_C166_MCTARGETDESC_C166MCEXPR_H
