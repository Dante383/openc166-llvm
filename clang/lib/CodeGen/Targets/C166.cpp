//===- C166.cpp -----------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "ABIInfoImpl.h"
#include "TargetInfo.h"

using namespace clang;
using namespace clang::CodeGen;

//===----------------------------------------------------------------------===//
// C166 ABI Implementation: TASKING C166 Classic (C compiler manual v8.9,
// sections 3.6 and 3.15).
//===----------------------------------------------------------------------===//

namespace {

class C166ABIInfo : public DefaultABIInfo {
public:
  C166ABIInfo(CodeGenTypes &CGT) : DefaultABIInfo(CGT) {}

  /// A char result is only in RL4: TASKING leaves RH4 as it is (MOVB RL4,
  /// #0), so the caller must not take R4 as extended. Arguments are
  /// extended, as TASKING's callers do (MOVBZ R12, ...).
  ABIArgInfo classifyReturnType(QualType RetTy) const {
    QualType T = RetTy;
    if (const auto *ED = T->getAsEnumDecl())
      T = ED->getIntegerType();
    if (!T->isBooleanType() && isPromotableIntegerTypeForABI(T))
      return ABIArgInfo::getDirect();
    return DefaultABIInfo::classifyReturnType(RetTy);
  }

  void computeInfo(CGFunctionInfo &FI) const override {
    if (!getCXXABI().classifyReturnType(FI))
      FI.getReturnInfo() = classifyReturnType(FI.getReturnType());
    for (auto &I : FI.arguments())
      I.info = classifyArgumentType(I.type);
  }
};

class C166TargetCodeGenInfo : public TargetCodeGenInfo {
public:
  C166TargetCodeGenInfo(CodeGenTypes &CGT)
      : TargetCodeGenInfo(std::make_unique<C166ABIInfo>(CGT)) {}
};

} // namespace

std::unique_ptr<TargetCodeGenInfo>
CodeGen::createC166TargetCodeGenInfo(CodeGenModule &CGM) {
  return std::make_unique<C166TargetCodeGenInfo>(CGM.getTypes());
}
