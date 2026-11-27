//===--- C166.h - Declare C166 target feature support -----------*- C++ -*-===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file declares the Infineon C166/C167 (and ST10) TargetInfo. Types and
// predefined macros follow the TASKING C166/ST10 Classic compiler, small
// memory model.
//
//===----------------------------------------------------------------------===//

#ifndef LLVM_CLANG_LIB_BASIC_TARGETS_C166_H
#define LLVM_CLANG_LIB_BASIC_TARGETS_C166_H

#include "clang/Basic/TargetInfo.h"
#include "clang/Basic/TargetOptions.h"
#include "llvm/Support/Compiler.h"
#include "llvm/TargetParser/Triple.h"

namespace clang {
namespace targets {

class LLVM_LIBRARY_VISIBILITY C166TargetInfo : public TargetInfo {
  static const char *const GCCRegNames[];

public:
  /// The memory model, as the ABI name: "small" (the default, TASKING's
  /// small model: far code, near data) or "tiny" (near code and data).
  std::string ABI = "small";

  C166TargetInfo(const llvm::Triple &Triple, const TargetOptions &)
      : TargetInfo(Triple) {
    TLSSupported = false;
    TheCXXABI.set(TargetCXXABI::GenericItanium);
    IntWidth = 16;
    IntAlign = 16;
    LongWidth = 32;
    LongLongWidth = 64;
    LongAlign = LongLongAlign = 16;
    FloatWidth = 32;
    FloatAlign = 16;
    DoubleWidth = LongDoubleWidth = 64;
    DoubleAlign = LongDoubleAlign = 16;
    PointerWidth = 16;
    PointerAlign = 16;
    SuitableAlign = 16;
    MaxAtomicPromoteWidth = MaxAtomicInlineWidth = 16;
    SizeType = UnsignedInt;
    IntMaxType = SignedLongLong;
    IntPtrType = SignedInt;
    PtrDiffType = SignedInt;
    SigAtomicType = SignedInt;
    WCharType = UnsignedShort;
    // C names get a leading underscore, as in TASKING (and the data
    // layout's mangling).
    UserLabelPrefix = "_";
    setModel();
  }

  /// Far code (CALLS/RETS, 32-bit function pointers in address space 3)
  /// except in the tiny model.
  void setModel() {
    ProgramAddrSpace = ABI == "tiny" ? 0 : 3;
    resetDataLayout();
  }

  StringRef getABI() const override { return ABI; }
  bool setABI(const std::string &Name) override {
    if (Name != "small" && Name != "tiny")
      return false;
    ABI = Name;
    setModel();
    return true;
  }

  void getTargetDefines(const LangOptions &Opts,
                        MacroBuilder &Builder) const override;

  llvm::SmallVector<Builtin::InfosShard> getTargetBuiltins() const override {
    return {};
  }

  bool isCLZForZeroUndef() const override { return false; }

  bool allowsLargerPreferedTypeAlignment() const override { return false; }

  bool hasFeature(StringRef Feature) const override {
    return Feature == "c166";
  }

  // _far is address space 1 (page offset, page number) and _huge/_shuge
  // address space 2 (segment offset, segment): 32-bit pointers, low word
  // first, as in TASKING C166.
  // Address space 3 holds far functions: segment offset, segment.
  static bool isFarOrHuge(LangAS AS) {
    return isTargetAddressSpace(AS) && (toTargetAddressSpace(AS) == 1 ||
                                        toTargetAddressSpace(AS) == 2 ||
                                        toTargetAddressSpace(AS) == 3);
  }
  uint64_t getPointerWidthV(LangAS AS) const override {
    return isFarOrHuge(AS) ? 32 : 16;
  }
  uint64_t getPointerAlignV(LangAS AS) const override { return 16; }
  IntType getPtrDiffTypeV(LangAS AS) const override {
    return isFarOrHuge(AS) ? SignedLong : SignedInt;
  }

  // A near pointer converts to _far and _huge, a _far one to _huge.
  bool isAddressSpaceSupersetOf(LangAS A, LangAS B) const override {
    auto Num = [](LangAS AS) -> unsigned {
      return isTargetAddressSpace(AS) ? toTargetAddressSpace(AS) : 0;
    };
    if (A == B)
      return true;
    unsigned NA = Num(A), NB = Num(B);
    return (NA == 2 && (NB == 0 || NB == 1)) || (NA == 1 && NB == 0);
  }

  ArrayRef<const char *> getGCCRegNames() const override;

  ArrayRef<TargetInfo::GCCRegAlias> getGCCRegAliases() const override {
    return {};
  }

  bool validateAsmConstraint(const char *&Name,
                             TargetInfo::ConstraintInfo &Info) const override {
    return false;
  }

  std::string_view getClobbers() const override { return ""; }

  BuiltinVaListKind getBuiltinVaListKind() const override {
    return TargetInfo::CharPtrBuiltinVaList;
  }
};

} // namespace targets
} // namespace clang
#endif // LLVM_CLANG_LIB_BASIC_TARGETS_C166_H
