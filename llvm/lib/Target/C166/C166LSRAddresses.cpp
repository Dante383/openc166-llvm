//===-- C166LSRAddresses.cpp - Constant addresses as symbols for LSR ------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Loop strength reduction takes a constant address, (char *)0D69AH, for a
// register: [Ri+#0D69AH] costs it a register more than a pointer stepped on
// its own, and two registers, which C166 cannot add in an address, are what
// such a loop needs. So LSR was told register + register is free (and took
// a + i for free where a is a register: a MOV and an ADD before every
// access, compiler issue 50).
//
// A symbol (a global) LSR folds into the address as it is, [Ri+#sym]. So
// before LSR, a constant near address in a loop becomes one: @base + 0D69AH,
// with @base an external byte; after it, the constant again (@base is 0).
// Register + register is then not an addressing mode (C166ISelLowering).
//
//===----------------------------------------------------------------------===//

#include "C166.h"
#include "llvm/Analysis/ConstantFolding.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/GlobalVariable.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Module.h"
#include "llvm/Pass.h"

using namespace llvm;

static std::string baseName(unsigned AS) {
  return "__c166_lsr_base" + std::to_string(AS);
}

namespace {

class C166LSRAddresses : public FunctionPass {
public:
  static char ID;
  C166LSRAddresses() : FunctionPass(ID) {}
  StringRef getPassName() const override {
    return "C166 constant addresses as symbols for LSR";
  }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
    AU.addRequired<LoopInfoWrapperPass>();
    AU.addPreserved<LoopInfoWrapperPass>();
  }
  bool runOnFunction(Function &F) override;
};

class C166LSRAddressesRestore : public FunctionPass {
public:
  static char ID;
  C166LSRAddressesRestore() : FunctionPass(ID) {}
  StringRef getPassName() const override {
    return "C166 constant addresses back after LSR";
  }
  void getAnalysisUsage(AnalysisUsage &AU) const override {
    AU.setPreservesCFG();
  }
  bool runOnFunction(Function &F) override;
};

} // namespace

char C166LSRAddresses::ID = 0;
char C166LSRAddressesRestore::ID = 0;

/// inttoptr (i16 C) to a 16-bit pointer: C and the address space.
static std::optional<std::pair<ConstantInt *, unsigned>>
constantAddress(Value *V, const DataLayout &DL) {
  auto *CE = dyn_cast<ConstantExpr>(V);
  if (!CE || CE->getOpcode() != Instruction::IntToPtr)
    return std::nullopt;
  auto *C = dyn_cast<ConstantInt>(CE->getOperand(0));
  unsigned AS = CE->getType()->getPointerAddressSpace();
  if (!C || DL.getPointerSizeInBits(AS) != 16 || C->getBitWidth() != 16)
    return std::nullopt;
  return std::make_pair(C, AS);
}

bool C166LSRAddresses::runOnFunction(Function &F) {
  if (skipFunction(F))
    return false;
  LoopInfo &LI = getAnalysis<LoopInfoWrapperPass>().getLoopInfo();
  if (LI.empty())
    return false;
  Module &M = *F.getParent();
  const DataLayout &DL = M.getDataLayout();
  LLVMContext &Ctx = F.getContext();
  Type *I8 = Type::getInt8Ty(Ctx);
  bool Changed = false;
  for (BasicBlock &BB : F) {
    if (!LI.getLoopFor(&BB))
      continue;
    for (Instruction &I : BB) {
      // A call's operands are left alone (a constant function pointer is
      // called directly).
      if (isa<CallBase>(I))
        continue;
      for (Use &U : I.operands()) {
        auto CA = constantAddress(U.get(), DL);
        if (!CA)
          continue;
        auto [C, AS] = *CA;
        std::string Name = baseName(AS);
        GlobalVariable *Base = M.getGlobalVariable(Name, true);
        if (!Base)
          Base = new GlobalVariable(M, I8, false, GlobalValue::ExternalLinkage,
                                    nullptr, Name, nullptr,
                                    GlobalValue::NotThreadLocal, AS);
        U.set(ConstantExpr::getGetElementPtr(I8, Base, C));
        Changed = true;
      }
    }
  }
  return Changed;
}

bool C166LSRAddressesRestore::runOnFunction(Function &F) {
  Module &M = *F.getParent();
  const DataLayout &DL = M.getDataLayout();
  bool Changed = false;
  // Function passes run one function at a time: what uses @base is this
  // function, and @base goes with it.
  for (unsigned AS : {0u, 1u, 2u, 3u, 4u, 5u}) {
    GlobalVariable *Base = M.getGlobalVariable(baseName(AS), true);
    if (!Base)
      continue;
    Base->replaceAllUsesWith(
        ConstantPointerNull::get(PointerType::get(F.getContext(), AS)));
    Base->eraseFromParent();
    Changed = true;
  }
  if (!Changed)
    return false;
  // getelementptr (i8, null, C) as inttoptr C again (constant folding), as
  // the rest of the back end knows constant addresses.
  for (BasicBlock &BB : F)
    for (Instruction &I : BB)
      for (Use &U : I.operands())
        if (auto *CE = dyn_cast<ConstantExpr>(U.get()))
          if (Constant *Folded = ConstantFoldConstant(CE, DL))
            if (Folded != CE)
              U.set(Folded);
  return true;
}

FunctionPass *llvm::createC166LSRAddresses() { return new C166LSRAddresses(); }
FunctionPass *llvm::createC166LSRAddressesRestore() {
  return new C166LSRAddressesRestore();
}
