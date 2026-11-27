//===-- C166ISelDAGToDAG.cpp - C166 instruction selector -===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "C166.h"
#include "C166Globals.h"
#include "C166SelectionDAGInfo.h"
#include "C166TargetMachine.h"
#include "llvm/CodeGen/SelectionDAGISel.h"

using namespace llvm;

#define DEBUG_TYPE "c166-isel"

static bool isBitGlobal(const GlobalValue *GV) { return C166::isBit(GV); }
#define PASS_NAME "C166 DAG->DAG Pattern Instruction Selection"

namespace {

class C166DAGToDAGISel : public SelectionDAGISel {
public:
  C166DAGToDAGISel() = delete;
  C166DAGToDAGISel(C166TargetMachine &TM, CodeGenOptLevel OptLevel)
      : SelectionDAGISel(TM, OptLevel) {}

  void Select(SDNode *N) override;

  bool SelectAddr(SDValue Addr, SDValue &Base, SDValue &Offset);

#include "C166GenDAGISel.inc"
};

class C166DAGToDAGISelLegacy : public SelectionDAGISelLegacy {
public:
  static char ID;
  C166DAGToDAGISelLegacy(C166TargetMachine &TM, CodeGenOptLevel OptLevel)
      : SelectionDAGISelLegacy(
            ID, std::make_unique<C166DAGToDAGISel>(TM, OptLevel)) {}
};

char C166DAGToDAGISelLegacy::ID;

} // namespace

INITIALIZE_PASS(C166DAGToDAGISelLegacy, DEBUG_TYPE, PASS_NAME, false, false)

FunctionPass *llvm::createC166ISelDag(C166TargetMachine &TM,
                                      CodeGenOptLevel OptLevel) {
  return new C166DAGToDAGISelLegacy(TM, OptLevel);
}

void C166DAGToDAGISel::Select(SDNode *N) {
  if (N->isMachineOpcode()) {
    N->setNodeId(-1);
    return;
  }
  SelectCode(N);
}

/// [Rw+#data16]: a register (or a stack object) plus a constant or a
/// global's address. Plain globals and constant addresses are left to the
/// direct "MOV Rw, mem" patterns.
bool C166DAGToDAGISel::SelectAddr(SDValue Addr, SDValue &Base,
                                  SDValue &Offset) {
  SDLoc DL(Addr);
  if (auto *FIN = dyn_cast<FrameIndexSDNode>(Addr)) {
    Base = CurDAG->getTargetFrameIndex(FIN->getIndex(), MVT::i16);
    Offset = CurDAG->getTargetConstant(0, DL, MVT::i16);
    return true;
  }
  if (Addr.getOpcode() == C166ISD::WRAPPER || isa<ConstantSDNode>(Addr))
    return false;

  if (CurDAG->isBaseWithConstantOffset(Addr)) {
    auto *C = cast<ConstantSDNode>(Addr.getOperand(1));
    SDValue B = Addr.getOperand(0);
    if (auto *FIN = dyn_cast<FrameIndexSDNode>(B))
      Base = CurDAG->getTargetFrameIndex(FIN->getIndex(), MVT::i16);
    else
      Base = B;
    Offset = CurDAG->getTargetConstant(C->getSExtValue(), DL, MVT::i16);
    return true;
  }
  if (Addr.getOpcode() == ISD::ADD) {
    for (unsigned I = 0; I != 2; ++I) {
      SDValue W = Addr.getOperand(I);
      if (W.getOpcode() == C166ISD::WRAPPER &&
          isa<GlobalAddressSDNode>(W.getOperand(0))) {
        Base = Addr.getOperand(1 - I);
        Offset = W.getOperand(0);
        return true;
      }
    }
  }
  Base = Addr;
  Offset = CurDAG->getTargetConstant(0, DL, MVT::i16);
  return true;
}
