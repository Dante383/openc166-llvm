// RUN: %clang --target=c166 -Os -S -o - %s | FileCheck %s

// A loop over a constant array by rows (i + 60 * m): a pointer stepped by
// 60 and a counter, not i + 60 * m (MOV, ADD) in every step, nor a MUL.
// LSR counts the sum of a base add as a register.

#define MAPS ((unsigned char *)0xF395)

// CHECK-LABEL: _clamp:
// CHECK:       Child Loop
// CHECK:       [[LOOP:\?LBB[0-9_]+]]:
// CHECK:       MOVB [[B:RL[0-9]+]], {{\[}}[[P:R[0-9]+]]{{\]}}
// CHECK-NOT:   MUL
// CHECK:       MOVB {{\[}}[[P]]{{\]}}, [[B]]
// CHECK-NEXT:  ADD [[P]], #60
// CHECK-NEXT:  CMPD1 R{{[0-9]+}}, #1
// CHECK-NEXT:  JMP cc_NE, [[LOOP]]
void clamp(unsigned char inc) {
  unsigned i, m;
  for (i = 0; i < 0x3C; i++)
    for (m = 0; m < 4; m++) {
      unsigned char *p = &MAPS[m * 0x3C + i];
      *p += inc;
      if (*p > 0x80)
        *p = 0x80;
    }
}
