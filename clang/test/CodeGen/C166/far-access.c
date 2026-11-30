// RUN: %clang --target=c166 -O2 -S -o - %s | FileCheck %s
// RUN: %clang --target=c166 -O2 -S -emit-llvm -o - %s | FileCheck %s --check-prefix=IR

#include <c166.h>

// IR: target datalayout = "{{.*}}-p5:32:16:16:16-

// _huge arithmetic is 32-bit: the offset may carry into the segment.
// CHECK-LABEL: _disp?F
// CHECK: ADDC
// CHECK: EXTS
unsigned disp(const unsigned _huge *p) { return p[1] + p[3]; }

// _shuge: within a segment, so [Rw+#data16], and one EXTS for both.
// CHECK-LABEL: _sdisp?F
// CHECK-NOT: ADD
// CHECK: EXTS R13, #2
// CHECK-NEXT: MOV R5, [R12+#2]
// CHECK-NEXT: MOV R4, [R12+#6]
// CHECK-NOT: EXTS
// CHECK: ENDP
unsigned sdisp(const unsigned _shuge *p) { return p[1] + p[3]; }

// A byte load is two instructions (MOVB, MOVBZ); EXTS covers them up to
// the last access.
// CHECK-LABEL: _mixed?F
// CHECK: EXTS R13, #3
// CHECK-NEXT: MOVB RL{{[0-9]+}}, [R12]
// CHECK-NEXT: MOVBZ
// CHECK-NEXT: MOVB RL{{[0-9]+}}, [R12+#1]
// CHECK-NEXT: MOVBZ
// CHECK: EXTS R13, #1
// CHECK-NEXT: MOV R{{[0-9]+}}, [R12+#2]
unsigned mixed(const unsigned char _shuge *p) {
  return p[0] + (p[1] << 4) + *(const unsigned _shuge *)(p + 2);
}

// Stores too.
// CHECK-LABEL: _sstore?F
// CHECK-NOT: ADDC
// CHECK: MOV [R12+#2], R14
// CHECK: MOV [R12+#8], R{{[0-9]+}}
void sstore(int _shuge *p, int v) { p[1] = v; p[4] = v + 1; }

// A pointer made with _mkfp from a page offset and page: EXTP, no
// conversion.
// CHECK-LABEL: _far_rd?F
// CHECK-NOT: SHL
// CHECK: EXTP R13, #1
// CHECK-NEXT: MOV R4, [R12]
// CHECK-NEXT: RETS
unsigned far_rd(unsigned off, unsigned pag) {
  return *(const unsigned _far *)_mkfp(off, pag);
}

// ... also after an add on the page offset, which wraps within the page.
// CHECK-LABEL: _far_rd2?F
// CHECK-NOT: SHL
// CHECK: EXTP R13, #
// CHECK: MOV R{{[0-9]+}}, [R12+#4]
unsigned far_rd2(unsigned off, unsigned pag) {
  return *(const unsigned char _far *)_mkfp(off + 1, pag) +
         *(const unsigned _far *)_mkfp(off + 4, pag);
}

// A byte read through a far pointer is known to be zero-extended: no second
// MOVBZ, and compared as a byte.
// CHECK-LABEL: _bytes?F
// CHECK: MOVB RL[[B:[0-9]]], [R12]
// CHECK-NEXT: MOVBZ R{{[0-9]+}}, RL[[B]]
// CHECK-NEXT: CMPB RL4, RL[[B]]
unsigned bytes(const unsigned char _huge *p, unsigned x) {
  unsigned char a = p[0], b = p[1];
  x &= 0xFF;
  return x < a ? a : b - a;
}

// A _shuge pointer steps on the segment offset only.
// CHECK-LABEL: _srch?F
// CHECK-NOT: ADDC
// CHECK: SUB R12, #2
// CHECK: ENDP
unsigned srch(const unsigned _shuge *p, unsigned x) {
  do
    p--;
  while (x < *p);
  return *p;
}

// A search whose position is used after the loop: one induction variable,
// not a second one that LSR's own cost model finds worse.
// The word is compared in memory (CMP Rn, [Rw]) and read again after the
// loop.
// CHECK-LABEL: _pos?F
// CHECK: ?LBB{{[0-9_]+}}:
// CHECK: SUB R[[P:[1-3]]], #2
// CHECK-NEXT: EXTS
// CHECK-NEXT: CMP R{{[0-9]+}}, [R[[P]]]
// CHECK-NEXT: JMP cc_ULT
unsigned pos(unsigned seg, unsigned first, unsigned n, unsigned x) {
  unsigned p = first + 2 * n;
  unsigned a;
  do {
    p -= 2;
    a = *(const unsigned _huge *)_mkhp(p, seg);
  } while (x < a);
  return *(const unsigned _huge *)_mkhp(0x1000 + (p - first), seg);
}

// The position before the step is the new one minus the step after the
// loop: no copy of it in every step, and [Rw+#2] after the loop.
// CHECK-LABEL: _next?F
// CHECK: ?LBB{{[0-9_]+}}:
// CHECK: SUB R[[P:[1-3]]], #2
// CHECK-NEXT: EXTP R12, #1
// CHECK-NEXT: CMP R14, [R[[P]]]
// CHECK-NEXT: JMP cc_ULT
// CHECK: EXTP R12, #2
// CHECK-NEXT: MOV R5, [R[[P]]]
// CHECK-NEXT: MOV R4, [R[[P]]+#2]
unsigned next(unsigned pag, unsigned p, unsigned x) {
  unsigned a;
  do {
    p -= 2;
    a = *(const unsigned _far *)_mkfp(p, pag);
  } while (x < a);
  return *(const unsigned _far *)_mkfp(p + 2, pag) - a;
}

// A byte compared as a byte is not extended in the loop: it is compared in
// memory (CMPB Rb, [Rw]) and read once after the loop, where it is used
// (with the MOVBZ).
// CHECK-LABEL: _bsearch8?F
// CHECK: ?LBB{{[0-9_]+}}:
// CHECK: SUB R[[P:[1-3]]], #1
// CHECK-NEXT: EXTP R12, #1
// CHECK-NEXT: CMPB RL{{[0-9]}}, [R[[P]]]
// CHECK-NEXT: JMP cc_ULT
// CHECK: EXTP R12, #1
// CHECK-NEXT: MOVB RL[[A:[0-9]]], [R[[P]]]
// CHECK-NEXT: MOVBZ R{{[0-9]+}}, RL[[A]]
// CHECK: ENDP
unsigned bsearch8(unsigned pag, unsigned p, unsigned x, unsigned y) {
  unsigned a;
  x &= 0xFF;
  do {
    p -= 1;
    a = *(const unsigned char _far *)_mkfp(p, pag);
  } while (x < a);
  return p + y + a;
}

// A product rounded to its high word, added straight from MDH:MDL: bit 15
// of MDL into the carry, then ADDC (SUBC) with MDH.
// CHECK-LABEL: _rnd?F
// CHECK: MULU R14, R13
// CHECK-NEXT: ADD MDL, 0FE0EH
// CHECK-NEXT: ADDC R4, MDH
// CHECK-NEXT: RETS
unsigned rnd(unsigned y, unsigned a, unsigned b) {
  return y + (unsigned)(((unsigned long)a * b + 0x8000U) >> 16);
}
// CHECK-LABEL: _rnds?F
// CHECK: ADD MDL, 0FE0EH
// CHECK-NEXT: SUBC R4, MDH
unsigned rnds(unsigned y, unsigned a, unsigned b) {
  return y - (unsigned)(((unsigned long)a * b + 0x8000U) >> 16);
}
// CHECK-LABEL: _rnd0?F
// CHECK: MOV R4, #0
// CHECK-NEXT: MULU
// CHECK-NEXT: ADD MDL, 0FE0EH
// CHECK-NEXT: ADDC R4, MDH
unsigned rnd0(unsigned a, unsigned b) {
  return (unsigned)(((unsigned long)a * b + 0x8000U) >> 16);
}
