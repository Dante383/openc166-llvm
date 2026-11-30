// RUN: %clang --target=c166 -O2 -S -o - %s | FileCheck %s

// Loads folded into the instructions that use them (C166FoldLoads), 0 and
// 0FFFFH stored from ZEROS and ONES, and loop counters stepped by CMPD1.

#include <c166.h>

extern unsigned v, w;
extern unsigned char b;

// CHECK-LABEL: _consts?F
// CHECK:      MOV NOF _v, ZEROS
// CHECK-NEXT: MOV NOF _w, ONES
// CHECK-NEXT: MOVB NOF _b, ZEROS
// CHECK-NEXT: RETS
void consts(void) {
  v = 0;
  w = 0xFFFF;
  b = 0;
}

// A constant half of the dividend goes into MDL/MDH from ZEROS or as #n.
// CHECK-LABEL: _frac?F
// CHECK:      MOV MDL, ZEROS
// CHECK-NEXT: MOV MDH, R12
// CHECK-NEXT: DIVLU R13
unsigned frac(unsigned x, unsigned y) { return _divu32((unsigned long)x << 16, y); }

// CHECK-LABEL: _sum?F
// CHECK:      ?LBB{{[0-9_]+}}:
// CHECK:      ADD R4, [R[[P:[1-3]]]+]
// CHECK-NEXT: CMPD1 R13, #1
// CHECK-NEXT: JMP cc_NE
unsigned sum(const unsigned *p, unsigned n) {
  unsigned s = 0;
  while (n--)
    s += *p++;
  return s;
}

// Compared with memory, the pointer in R1..R3.
// CHECK-LABEL: _scan?F
// CHECK:      ?LBB{{[0-9_]+}}:
// CHECK:      CMP R14, [R{{[1-3]}}]
// CHECK-NEXT: JMP cc_EQ
// CHECK:      CMPD1 R13, #0
// CHECK-NEXT: JMP cc_NE
unsigned scan(const unsigned *p, unsigned n, unsigned x) {
  while (n-- && *p != x)
    p++;
  return n;
}

// A byte read through a pointer and compared as a byte: CMPB with memory.
// CHECK-LABEL: _find?F
// CHECK:      ?LBB{{[0-9_]+}}:
// CHECK:      CMPB RL{{[0-9]}}, [R{{[1-3]}}]
// CHECK:      ENDP
const unsigned char *find(const unsigned char *p, unsigned char x) {
  while (x < *p)
    p--;
  return p;
}

// AND, OR, XOR, SUB with memory.
// CHECK-LABEL: _ops?F
// CHECK-DAG: AND R{{[0-9]+}}, [R{{[1-3]}}]
// CHECK-DAG: OR R{{[0-9]+}}, [R{{[1-3]}}]
// CHECK-DAG: XOR R{{[0-9]+}}, [R{{[1-3]}}]
// CHECK: ENDP
unsigned ops(const unsigned *a, const unsigned *o, const unsigned *x,
             unsigned y) {
  return ((y & *a) | *o) ^ *x;
}

// CHECK-LABEL: _diff?F
// CHECK: SUB R{{[0-9]+}}, [R{{[1-3]}}]
unsigned diff(unsigned y, const unsigned *p) { return y - *p; }

// A byte search through a far pointer: EXTP and CMPB with memory in the
// loop, no second compare after it, and the byte read once after it.
// CHECK-LABEL: _bsearch?F
// CHECK:      ?LBB{{[0-9_]+}}:
// CHECK:      SUB R[[P:[1-3]]], #1
// CHECK-NEXT: EXTP R12, #1
// CHECK-NEXT: CMPB RL[[X:[0-9]]], [R[[P]]]
// CHECK-NEXT: JMP cc_ULT
// CHECK-NOT:  CMP
// CHECK:      JMP cc_EQ
// CHECK:      EXTP R12, #1
// CHECK-NEXT: MOVB RL{{[0-9]}}, [R[[P]]]
// CHECK:      ENDP
unsigned bsearch(unsigned pag, unsigned p, unsigned x) {
  unsigned a;
  x &= 0xFF;
  do {
    p -= 1;
    a = *(const unsigned char _far *)_mkfp(p, pag);
  } while (x < a);
  if (x == a)
    return p;
  return x - a;
}

// A loop counter stepped and tested by one CMPD1 (compared before the
// step, with the limit plus 1).
// CHECK-LABEL: _fill?F
// CHECK:      CMPD1 R{{[0-9]+}}, #3
// CHECK-NEXT: JMP cc_NE
void fill(unsigned *p, unsigned n) {
  do {
    *p = n;
    p += 3;
  } while (--n != 2);
}

// Equality after the search: the byte is not read again for a compare
// that has become a CMPB (its zero-extension goes with the word compare).
// CHECK-LABEL: _eq8?F
// CHECK-NOT:  MOVB{{[[:space:]]}}
// CHECK:      ENDP
unsigned eq8(unsigned pag, unsigned p, unsigned x) {
  unsigned a;
  x &= 0xFF;
  do {
    p -= 1;
    a = *(const unsigned char _far *)_mkfp(p, pag);
  } while (x < a);
  return x == a ? 0 : p;
}
