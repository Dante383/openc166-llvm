//===-- C166TargetMachine.cpp - Define TargetMachine for C166 -===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "C166TargetMachine.h"
#include "C166.h"
#include "C166MachineFunctionInfo.h"
#include "TargetInfo/C166TargetInfo.h"
#include "C166Globals.h"
#include "llvm/CodeGen/Passes.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/Transforms/Scalar.h"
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
    : CodeGenTargetMachineImpl(T, TT.computeDataLayout(Options.MCOptions.getABIName()), TT, CPU, FS, Options,
                               RM.value_or(Reloc::Static),
                               getEffectiveCodeModel(CM, CodeModel::Small), OL),
      TLOF(std::make_unique<TargetLoweringObjectFileELF>()),
      Subtarget(TT, std::string(CPU), std::string(FS), *this) {
  // .addrsig is an ELF section that A166 has no syntax for.
  this->Options.EmitAddrsig = false;
  // One ELF section per global, which the target streamer maps back onto
  // the module's A166 sections. This keeps zero-initialised statics out of
  // ELF's .local/.comm, which A166 has no syntax for.
  this->Options.DataSections = true;
  initAsmInfo();
}

C166TargetMachine::~C166TargetMachine() = default;

MachineFunctionInfo *C166TargetMachine::createMachineFunctionInfo(
    BumpPtrAllocator &Allocator, const Function &F,
    const TargetSubtargetInfo *STI) const {
  return C166MachineFunctionInfo::create<C166MachineFunctionInfo>(Allocator,
                                                                  F, STI);
}

bool C166TargetMachine::addPassesToEmitFile(
    PassManagerBase &PM, raw_pwrite_stream &Out, raw_pwrite_stream *DwoOut,
    CodeGenFileType FileType, bool DisableVerify,
    MachineModuleInfoWrapperPass *MMIWP) {
  if (FileType == CodeGenFileType::ObjectFile)
    FileType = CodeGenFileType::AssemblyFile;
  return CodeGenTargetMachineImpl::addPassesToEmitFile(
      PM, Out, DwoOut, FileType, DisableVerify, MMIWP);
}

namespace {

/// IR changes for far data (the medium and large models).
///
/// With far data, Clang makes the address of a local va_list far, and
/// va_start, va_arg and va_end take it in that form; InferAddressSpaces
/// does not look into them. Give them the near local itself. va_arg itself
/// becomes loads and a store here (the va_list is a far pointer to the
/// next argument, which moves on by the argument's size in words): the
/// SelectionDAG would make it with 32-bit nodes after type legalisation.
class C166NearVAList : public FunctionPass {
public:
  static char ID;
  C166NearVAList() : FunctionPass(ID) {}
  StringRef getPassName() const override { return "C166 far data fixups"; }

  bool runOnFunction(Function &F) override {
    bool Changed = false;
    auto Near = [](Value *V) -> Value * {
      if (auto *C = dyn_cast<AddrSpaceCastInst>(V))
        if (C->getSrcAddressSpace() == 4)
          return C->getPointerOperand();
      return nullptr;
    };
    for (Instruction &I : make_early_inc_range(instructions(F))) {
      if (auto *VA = dyn_cast<VAArgInst>(&I)) {
        Value *P = VA->getPointerOperand();
        if (Value *N = Near(P))
          P = N;
        const DataLayout &DL = F.getDataLayout();
        IRBuilder<> B(VA);
        Type *PtrTy = B.getPtrTy(0);
        Value *Arg = B.CreateAlignedLoad(PtrTy, P, Align(2));
        Value *V = B.CreateAlignedLoad(VA->getType(), Arg, Align(2));
        uint64_t Size = alignTo(DL.getTypeStoreSize(VA->getType()), 2);
        B.CreateAlignedStore(B.CreateConstInBoundsGEP1_32(B.getInt8Ty(), Arg,
                                                          Size),
                             P, Align(2));
        V->takeName(VA);
        VA->replaceAllUsesWith(V);
        VA->eraseFromParent();
        Changed = true;
        continue;
      }
      auto *II = dyn_cast<IntrinsicInst>(&I);
      if (II && (II->getIntrinsicID() == Intrinsic::modf ||
                 II->getIntrinsicID() == Intrinsic::frexp)) {
        Changed |= callForTwoResults(II);
        continue;
      }
      if (!II || (II->getIntrinsicID() != Intrinsic::vastart &&
                  II->getIntrinsicID() != Intrinsic::vaend &&
                  II->getIntrinsicID() != Intrinsic::vacopy))
        continue;
      // vacopy(dst, src) has one pointer type for both: both must be near.
      SmallVector<Value *, 2> Args;
      for (Value *A : II->args())
        if (Value *P = Near(A))
          Args.push_back(P);
      if (Args.size() != II->arg_size())
        continue;
      IRBuilder<> B(II);
      B.CreateIntrinsic(II->getIntrinsicID(), {Args[0]->getType()}, Args);
      II->eraseFromParent();
      Changed = true;
    }
    return Changed;
  }

  /// llvm.modf and llvm.frexp as calls to modf/modff and frexp/frexpf with
  /// a far pointer to a local for the second result. The SelectionDAG would
  /// make the call with a near pointer where a far one is expected.
  static bool callForTwoResults(IntrinsicInst *II) {
    Type *FT = II->getArgOperand(0)->getType();
    if (!FT->isFloatTy() && !FT->isDoubleTy())
      return false;
    bool Modf = II->getIntrinsicID() == Intrinsic::modf;
    auto *ST = cast<StructType>(II->getType());
    Type *SecondTy = ST->getElementType(1);
    std::string Name = Modf ? "modf" : "frexp";
    if (FT->isFloatTy())
      Name += "f";
    Module &M = *II->getModule();
    const DataLayout &DL = M.getDataLayout();
    IRBuilder<> Entry(&*II->getFunction()->getEntryBlock().getFirstInsertionPt());
    AllocaInst *Slot = Entry.CreateAlloca(SecondTy, DL.getAllocaAddrSpace());
    IRBuilder<> B(II);
    Value *Far = B.CreateAddrSpaceCast(Slot, B.getPtrTy(0));
    FunctionCallee Fn = M.getOrInsertFunction(
        Name, FunctionType::get(FT, {FT, B.getPtrTy(0)}, false));
    Value *First = B.CreateCall(Fn, {II->getArgOperand(0), Far});
    Value *Second = B.CreateLoad(SecondTy, Slot);
    Value *R = B.CreateInsertValue(PoisonValue::get(ST), First, 0);
    R = B.CreateInsertValue(R, Second, 1);
    II->replaceAllUsesWith(R);
    II->eraseFromParent();
    return true;
  }
};
char C166NearVAList::ID = 0;

class C166PassConfig : public TargetPassConfig {
public:
  C166PassConfig(C166TargetMachine &TM, PassManagerBase &PM)
      : TargetPassConfig(TM, PM) {}

  C166TargetMachine &getC166TargetMachine() const {
    return getTM<C166TargetMachine>();
  }

  // With far data, unqualified pointers are far, and Clang makes the
  // address of a local (address space 4) far as soon as it is taken. Where
  // the pointer is only used to access the local, use the near one.
  void addIRPasses() override {
    if (C166::farDataModel(TM->createDataLayout())) {
      addPass(new C166NearVAList());
      addPass(createInferAddressSpacesPass(0));
    }
    if (getOptLevel() != CodeGenOptLevel::None)
      addPass(createC166OverflowSelect());
    TargetPassConfig::addIRPasses();
  }

  void addPreRegAlloc() override {
    if (getOptLevel() != CodeGenOptLevel::None)
      addPass(createC166FlagBranches());
  }

  bool addInstSelector() override {
    addPass(createC166ISelDag(getC166TargetMachine(), getOptLevel()));
    return false;
  }

  // JB/JNB reach only about 256 bytes.
  void addPreEmitPass() override { addPass(&BranchRelaxationPassID); }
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
