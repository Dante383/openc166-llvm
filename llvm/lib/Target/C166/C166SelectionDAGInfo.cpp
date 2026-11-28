//===-- C166SelectionDAGInfo.cpp - C166 SelectionDAG info -===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "C166SelectionDAGInfo.h"
#include "C166Globals.h"
#include "C166ISelLowering.h"
#include "llvm/CodeGen/SelectionDAG.h"
#include "llvm/IR/DerivedTypes.h"

#define GET_SDNODE_DESC
#include "C166GenSDNodeInfo.inc"

using namespace llvm;

C166SelectionDAGInfo::C166SelectionDAGInfo()
    : SelectionDAGGenTargetInfo(C166GenSDNodeInfo) {}

C166SelectionDAGInfo::~C166SelectionDAGInfo() = default;

/// A call to Name(Args...) with far pointers for the near ones (16-bit
/// values where a pointer is expected), or nothing if the model has near
/// data or all the pointers are far already.
static SDValue callWithFarPointers(SelectionDAG &DAG, const SDLoc &DL,
                                   SDValue Chain, const char *Name,
                                   SDValue Dst, SDValue Second, bool SecondPtr,
                                   SDValue Size) {
  if (!C166::farDataModel(DAG.getDataLayout()))
    return SDValue();
  if (Dst.getValueType() != MVT::i16 &&
      (!SecondPtr || Second.getValueType() != MVT::i16))
    return SDValue();
  auto Far = [&](SDValue P) {
    if (P.getValueType() != MVT::i16)
      return P;
    auto [Off, Seg] = C166::nearToFar(P, DAG, DL);
    return DAG.getNode(ISD::BUILD_PAIR, DL, MVT::i32, Off, Seg);
  };
  LLVMContext &Ctx = *DAG.getContext();
  Type *PtrTy = PointerType::get(Ctx, 0);
  Type *IntTy = Type::getInt16Ty(Ctx);
  // int is 16-bit, and so is size_t but in the huge model.
  bool Huge = C166::hugeModel(DAG.getTarget());
  Type *SizeTy = Huge ? Type::getInt32Ty(Ctx) : IntTy;
  auto Word = [&](SDValue V) { return DAG.getZExtOrTrunc(V, DL, MVT::i16); };
  auto Size_ = [&](SDValue V) {
    return DAG.getZExtOrTrunc(V, DL, Huge ? MVT::i32 : MVT::i16);
  };
  TargetLowering::ArgListTy Args;
  Args.emplace_back(Far(Dst), PtrTy);
  Args.emplace_back(SecondPtr ? Far(Second) : Word(Second),
                    SecondPtr ? PtrTy : IntTy);
  Args.emplace_back(Size_(Size), SizeTy);
  const TargetLowering &TLI = DAG.getTargetLoweringInfo();
  TargetLowering::CallLoweringInfo CLI(DAG);
  CLI.setDebugLoc(DL).setChain(Chain).setLibCallee(
      CallingConv::C, PtrTy, DAG.getExternalSymbol(Name, MVT::i16),
      std::move(Args));
  return TLI.LowerCallTo(CLI).second;
}

SDValue C166SelectionDAGInfo::EmitTargetCodeForMemcpy(
    SelectionDAG &DAG, const SDLoc &DL, SDValue Chain, SDValue Dst,
    SDValue Src, SDValue Size, Align, Align, bool, bool AlwaysInline,
    MachinePointerInfo, MachinePointerInfo) const {
  // A copy that must be inline (a struct passed by value) is LLVM's.
  if (AlwaysInline)
    return SDValue();
  return callWithFarPointers(DAG, DL, Chain, "memcpy", Dst, Src, true, Size);
}

SDValue C166SelectionDAGInfo::EmitTargetCodeForMemmove(
    SelectionDAG &DAG, const SDLoc &DL, SDValue Chain, SDValue Dst,
    SDValue Src, SDValue Size, Align, Align, bool, MachinePointerInfo,
    MachinePointerInfo) const {
  return callWithFarPointers(DAG, DL, Chain, "memmove", Dst, Src, true, Size);
}

SDValue C166SelectionDAGInfo::EmitTargetCodeForMemset(
    SelectionDAG &DAG, const SDLoc &DL, SDValue Chain, SDValue Dst,
    SDValue Value, SDValue Size, Align, bool, bool AlwaysInline,
    MachinePointerInfo) const {
  if (AlwaysInline)
    return SDValue();
  return callWithFarPointers(DAG, DL, Chain, "memset", Dst, Value, false,
                             Size);
}
