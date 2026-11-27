//===-- C166TargetMachine.cpp - Define TargetMachine for C166 -===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "C166TargetMachine.h"
#include "C166.h"
#include "TargetInfo/C166TargetInfo.h"
#include "llvm/CodeGen/Passes.h"
#include "llvm/CodeGen/TargetLoweringObjectFileImpl.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/Compiler.h"

using namespace llvm;

C166TargetMachine::C166TargetMachine(const Target &T, const Triple &TT,
                                     StringRef CPU, StringRef FS,
                                     const TargetOptions &Options,
                                     std::optional<Reloc::Model> RM,
                                     std::optional<CodeModel::Model> CM,
                                     CodeGenOptLevel OL, bool JIT)
    : CodeGenTargetMachineImpl(T, TT.computeDataLayout(), TT, CPU, FS, Options,
                               RM.value_or(Reloc::Static),
                               getEffectiveCodeModel(CM, CodeModel::Small), OL),
      TLOF(std::make_unique<TargetLoweringObjectFileELF>()),
      Subtarget(TT, std::string(CPU), std::string(FS), *this) {
  // .addrsig is an ELF section that A166 has no syntax for.
  this->Options.EmitAddrsig = false;
  initAsmInfo();
}

C166TargetMachine::~C166TargetMachine() = default;

namespace {

class C166PassConfig : public TargetPassConfig {
public:
  C166PassConfig(C166TargetMachine &TM, PassManagerBase &PM)
      : TargetPassConfig(TM, PM) {}

  C166TargetMachine &getC166TargetMachine() const {
    return getTM<C166TargetMachine>();
  }

  bool addInstSelector() override {
    addPass(createC166ISelDag(getC166TargetMachine(), getOptLevel()));
    return false;
  }
};

} // namespace

TargetPassConfig *C166TargetMachine::createPassConfig(PassManagerBase &PM) {
  return new C166PassConfig(*this, PM);
}

extern "C" LLVM_EXTERNAL_VISIBILITY void LLVMInitializeC166Target() {
  RegisterTargetMachine<C166TargetMachine> X(getTheC166Target());
  PassRegistry &PR = *PassRegistry::getPassRegistry();
  initializeC166AsmPrinterPass(PR);
  initializeC166DAGToDAGISelLegacyPass(PR);
}
