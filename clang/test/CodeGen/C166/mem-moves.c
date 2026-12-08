// RUN: %clang --target=c166 -Os -S -o - %s | FileCheck %s

// A load straight into a store of a register read nowhere else is one move
// memory to memory (C166MemMoves).

// CHECK-LABEL: _copy:
// CHECK:       [[LOOP:\?LBB[0-9_]+]]:
// CHECK:       MOVB {{\[}}[[D:R[0-9]+]]{{\]}}, {{\[}}[[S:R[0-9]+]]+{{\]}}
// CHECK-NEXT:  ADD [[D]], #1
// CHECK-NEXT:  CMPD1
// CHECK-NEXT:  JMP cc_NE, [[LOOP]]
void copy(unsigned char *d, const unsigned char *s, unsigned n) {
  while (n--)
    *d++ = *s++;
}

// CHECK-LABEL: _move:
// CHECK:       MOV {{\[}}R12{{\]}}, {{\[}}R13{{\]}}
// CHECK-NEXT:  RET
void move(int *d, const int *s) { *d = *s; }

// The value read again after the store: a load and a store.
// CHECK-LABEL: _keep:
// CHECK:       MOV [[V:R[0-9]+]], {{\[}}R13{{\]}}
// CHECK-NEXT:  MOV {{\[}}R12{{\]}}, [[V]]
int keep(int *d, const int *s) { return *d = *s; }
