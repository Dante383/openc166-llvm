// RUN: %clang --target=c166 -Os -S -o - %s | FileCheck %s

// Issue 50: a far read from a constant segment in a copy loop. The segment
// is EXTS's own operand (no register loaded with it in every step), and
// both sides are pointers stepped once each, not base + index.
#include <c166.h>

#define PAGE0_BYTE(off) (*(const unsigned char _huge *)(unsigned long)(unsigned)(off))

// CHECK-LABEL: _copy:
// CHECK:       [[LOOP:\?LBB[0-9_]+]]:
// CHECK:       EXTS #0H, #1
// CHECK-NEXT:  MOVB [[B:RL[0-9]+]], {{\[}}[[S:R[0-9]+]]{{\]}}
// CHECK-NEXT:  MOVB {{\[}}[[D:R[0-9]+]]{{\]}}, [[B]]
// CHECK-NEXT:  ADD [[S]], #1
// CHECK-NEXT:  ADD [[D]], #1
// CHECK-NEXT:  CMPD1 [[N:R[0-9]+]], #1
// CHECK-NEXT:  JMP cc_NE, [[LOOP]]
void copy(volatile unsigned char *can, unsigned objects) {
  unsigned i;
  for (i = 0; i < 0xF0; i++)
    can[0x10 + i] = PAGE0_BYTE(objects + i);
}

// CHECK-LABEL: _copyp:
// CHECK:       [[LOOP:\?LBB[0-9_]+]]:
// CHECK:       EXTS #0H, #1
// CHECK-NEXT:  MOVB [[B:RL[0-9]+]], {{\[}}[[S:R[0-9]+]]{{\]}}
// CHECK-NEXT:  MOVB {{\[}}[[D:R[0-9]+]]{{\]}}, [[B]]
// CHECK-NEXT:  ADD
// CHECK-NEXT:  ADD
// CHECK-NEXT:  CMPD1
// CHECK-NEXT:  JMP cc_NE, [[LOOP]]
void copyp(unsigned char *dst, unsigned src, unsigned n) {
  while (n--) {
    *dst++ = PAGE0_BYTE(src);
    src++;
  }
}

// Outside a loop too, one EXTS #n each (register allocation would load
// the register again after the call).
// CHECK-LABEL: _two:
// CHECK-NOT:   MOV {{R[0-9]+}}, #3
// CHECK:       EXTS #3H, #1
// CHECK:       CALLS
// CHECK:       EXTS #3H, #1
unsigned two(unsigned a, unsigned b, unsigned (*f)(void)) {
  unsigned x = *(const unsigned _huge *)_mkhp(a, 3);
  x += f();
  return x + *(const unsigned _huge *)_mkhp(b, 3);
}

// A constant near address stays the displacement of one register
// ([Ri+#C]), not a pointer and a counter of their own: LSR sees it as a
// symbol (C166LSRAddresses), which is gone again in the output.
// CHECK-LABEL: _fill:
// CHECK:       MOV [[I:R[0-9]+]], #65520
// CHECK:       [[LOOP:\?LBB[0-9_]+]]:
// CHECK:       MOV {{\[}}[[I]]+#51740], [[V:R[0-9]+]]
// CHECK-NEXT:  MOV {{\[}}[[I]]+#51742], [[V]]
// CHECK-NEXT:  ADD [[I]], #4
// CHECK-NEXT:  JMP cc_NE, [[LOOP]]
// CHECK-NOT:   __c166_lsr_base
void fill(unsigned v) {
  unsigned i;
  for (i = 0; i < 4; i++) {
    ((volatile unsigned *)0xCA0CU)[2 * i] = v;
    ((volatile unsigned *)0xCA0CU)[2 * i + 1] = v;
  }
}
