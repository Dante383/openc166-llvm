// RUN: %clang --target=c166 -Os -S -o - %s | FileCheck %s
// RUN: %clang --target=c166 -mabi=large -Os -S -o - %s | FileCheck %s
// RUN: %clang --target=c166 -mabi=tiny -Os -S -o - %s \
// RUN:   | FileCheck %s --check-prefix=TINY

// A switch in a segmented model: a jump table in the function's own code
// section (its segment), the entries the labels' offsets in it (JMPI keeps
// CSP), read through EXTS #SEG. Before, these models had no jump tables.

int g(int);

// CHECK-LABEL: _sw:
// CHECK:       CMP R12, #7
// CHECK-NEXT:  JMP cc_UGT,
// CHECK:       SHL R12, #1
// CHECK-NEXT:  EXTS #SEG [[JT:LJTI0_0]], #1
// CHECK-NEXT:  MOV [[E:R[0-9]+]], [R12+#SOF [[JT]]]
// CHECK-NEXT:  JMPI cc_UC, {{\[}}[[E]]]
// CHECK:       ENDP
// CHECK-NEXT:  [[JT]]:
// CHECK-NEXT:  DW SOF ?LBB0_
// CHECK-COUNT-7: DW SOF ?LBB0_
// CHECK-NOT:   SECTION
// CHECK:       ENDS

// TINY-LABEL: _sw:
// TINY:       MOV [[T:R[0-9]+]], #LJTI0_0
// TINY:       JMPI cc_UC
// TINY:       SECTION DATA WORD PUBLIC 'CNEARROM'
// TINY:       DW ?LBB0_
int sw(unsigned char k, int v) {
  switch (k) {
  case 0: return g(v);
  case 1: return g(v + 1) * 3;
  case 2: return v - 7;
  case 3: return g(5);
  case 4: return v ^ 0x55;
  case 5: return g(v * 2);
  case 7: return 99;
  default: return -1;
  }
}
