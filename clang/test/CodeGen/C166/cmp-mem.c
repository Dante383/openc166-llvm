// RUN: %clang --target=c166 -O2 -S -o - %s | FileCheck %s
// RUN: %clang --target=c166 -Os -S -o - %s | FileCheck %s --check-prefix=OS

extern unsigned char uc1, uc2;
extern signed char sc1, sc2;
extern unsigned w1, w2;
unsigned char getb(void);
void g(void);
#define FIXB (*(const unsigned char *)0x364)
#define FIXW (*(const unsigned *)0x6C8)

// A word in memory is the second operand of CMP, either way round.
// CHECK-LABEL: _cw:
// CHECK:       MOV R4, NOF _w1
// CHECK-NEXT:  CMP R4, 6C8H
// CHECK-NEXT:  JMP cc_ULT,
void cw(void) { if (w1 >= FIXW) g(); }
// CHECK-LABEL: _cw_swapped:
// CHECK:       ADD R4, NOF _w1
// CHECK-NEXT:  CMP R4, 6C8H
// CHECK-NEXT:  JMP cc_UGE,
void cw_swapped(void) { if (FIXW > w1 + 1) g(); }

// Bytes compare as bytes, with the second one from memory. Zero-extended
// bytes compare unsigned, also as ints.
// CHECK-LABEL: _cb:
// CHECK:       MOVBZ R4, NOF _uc1
// CHECK-NEXT:  CMPB RL4, 364H
// CHECK-NEXT:  JMP cc_UGE,
void cb(void) { if (uc1 < FIXB) g(); }
// CHECK-LABEL: _cbs:
// CHECK:       MOVBS R4, NOF _sc1
// CHECK-NEXT:  CMPB RL4, NOF _sc2
// CHECK-NEXT:  JMP cc_SGE,
void cbs(void) { if (sc1 < sc2) g(); }
// A char result is RL4 alone: no MOVBZ before the CMPB.
// CHECK-LABEL: _cbcall:
// CHECK:       CALLS SEG _getb, SOF _getb
// CHECK-NEXT:  CMPB RL4, NOF _uc2
// CHECK-NEXT:  JMP cc_NE,
void cbcall(void) { if (getb() == uc2) g(); }
// CHECK-LABEL: _cbimm:
// CHECK:       CALLS SEG _getb, SOF _getb
// CHECK-NEXT:  CMPB RL4, #41
void cbimm(void) { if (getb() > 40) g(); }
// A test for 0: CMPB of the byte (a MOVB that loaded it would have set Z
// itself; a call's result has no flags).
// CHECK-LABEL: _cbzero:
// CHECK:       CMPB RL4, #0
// CHECK-NEXT:  JMP cc_{{EQ|NE}},
void cbzero(void) { if (getb() == 0) g(); }
// A byte read through a pointer and tested for 0: the MOVB sets Z, no
// MOVBZ and no CMPB.
// CHECK-LABEL: _pbzero:
// CHECK:       MOVB RL4, [R12+#5]
// CHECK-NEXT:  JMP cc_{{EQ|NE}},
void pbzero(unsigned char *p, unsigned *q) { if (p[5] == 0) *q = 0; }
// The same in a select.
// CHECK-LABEL: _sel:
// CHECK:       MOVBZ [[R:R[0-9]+]], NOF _uc1
// CHECK-NEXT:  CMPB RL{{[0-9]+}}, NOF _uc2
// CHECK-NEXT:  JMP cc_UGT,
unsigned sel(unsigned a) { return uc1 > uc2 ? a : 7; }

// MOV Rn, MDH sets Z: no CMP Rn, #0 after it.
// CHECK-LABEL: _hi0:
// CHECK:       MULU R13, R12
// CHECK-NEXT:  JMP cc_EQ,
// CHECK:       MOV [[HI:R[0-9]+]], MDH
// CHECK-NEXT:  JMP cc_EQ,
unsigned hi0(unsigned a, unsigned b, unsigned c) {
  unsigned long p = (unsigned long)a * b;
  if (p == 0)
    return c;
  unsigned hi = p >> 16;
  if (hi == 0)
    return c + 1;
  return c + ((unsigned)p >> 15) + hi;
}

// A compare the block before has just made is not made again.
// CHECK-LABEL: _three:
// CHECK:       CMP R1{{[23]}}, R1{{[23]}}
// CHECK-NEXT:  JMP cc_U{{[LG][ET]}},
// CHECK-NOT:   CMP
// CHECK:       RETS
long three(unsigned a, unsigned b, long x) {
  if (a > b)
    return x + a;
  if (a == b)
    return 0x8000;
  return x - b;
}

// x ^ (x >> 1): one BCMP, first; the select of the limit (a branch on
// bit 7) only where the sum overflowed a byte.
// CHECK-LABEL: _sat8:
// CHECK:       BCMP R12.8, R12.7
// CHECK-NEXT:  JMP cc_N,
// CHECK-NOT:   BCMP
// CHECK:       JNB R12.7,
// CHECK:       MOV R4, #127
// CHECK:       RETS
// OS-LABEL:    _sat8:
// OS:          BCMP R12.8, R12.7
// OS-NOT:      BCMP
// OS:          RETS
unsigned sat8(unsigned a, unsigned b) {
  unsigned s = a + b;
  if ((s ^ (s >> 1)) & 0x80)
    return s & 0x80 ? 0x7F : 0x80;
  return s;
}

// char variables are EXTRN ... : BYTE.
// CHECK-DAG:   EXTRN _uc1 : BYTE
// CHECK-DAG:   EXTRN _sc2 : BYTE
// CHECK-DAG:   EXTRN _w1 : WORD
