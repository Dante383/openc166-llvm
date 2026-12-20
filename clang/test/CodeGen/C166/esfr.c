// RUN: %clang --target=c166 -Os -S -o - %s | FileCheck %s

// Issue 45: a short (reg or bitoff) operand naming an extended SFR (F000H-
// F1FFH: _esfr, its bits, reg167.h's XP1IC) needs EXTR before it; without
// one the C167 reaches the SFR at the same short address (BSET XP1IC.6
// alone sets CC15IC.6). One EXTR #n covers a run of up to four. Accesses
// through a 16-bit mem operand (MOV R4, XP1IC) need none, and a bit of one
// is never moved with another SFR bit in one BMOV (EXTR would move both).

#include <c166.h>
#include <reg167.h>

// CHECK-LABEL: _putb?F
// CHECK: EXTR #2
// CHECK-NEXT: BCLR XP1IC.6
// CHECK-NEXT: BSET XP1IC.6
// CHECK-NEXT: RETS
void putb(void) { _putbit(0, XP1IC, 6); _putbit(1, XP1IC, 6); }

// CHECK-LABEL: _bits?F
// CHECK: EXTR #2
// CHECK-NEXT: BSET XP1IE
// CHECK-NEXT: BCLR XP1IR
void bits(void) { XP1IE = 1; XP1IR = 0; }

// A plain SFR's bit between: not in the sequence.
// CHECK-LABEL: _mixed?F
// CHECK: EXTR #1
// CHECK-NEXT: BSET XP1IE
// CHECK-NEXT: BSET CC15IE
// CHECK-NEXT: EXTR #1
// CHECK-NEXT: BCLR XP1IR
void mixed(void) { XP1IE = 1; CC15IE = 1; XP1IR = 0; }

// At most four.
// CHECK-LABEL: _many?F
// CHECK: EXTR #4
// CHECK-NEXT: BSET XP1IE
// CHECK-NEXT: BCLR XP1IR
// CHECK-NEXT: MOV PT0, ZEROS
// CHECK-NEXT: SUB T7, ONES
// CHECK-NEXT: EXTR #1
// CHECK-NEXT: BSET XP0IE
void many(void) { XP1IE = 1; XP1IR = 0; PT0 = 0; T7++; XP0IE = 1; }

// |= of one bit: BSET.
// CHECK-LABEL: _orw?F
// CHECK: EXTR #1
// CHECK-NEXT: BSET XP1IC.6
void orw(void) { XP1IC |= 0x40; }

// A jump on a bit, the jump the last of the sequence.
// CHECK-LABEL: _wait?F
// CHECK: EXTR #1
// CHECK-NEXT: JNB XP1IR,
void wait(void) {
  while (!XP1IR)
    ;
}

// A bit read into a register: MOV, then BMOV from the bit.
// CHECK-LABEL: _rd?F
// CHECK: EXTR #2
// CHECK-NEXT: MOV R5, #0
// CHECK-NEXT: BMOV R5.0, XP1IR
int rd(void) { return XP1IR ? 3 : 5; }

// Through a 16-bit mem operand: no EXTR.
// CHECK-LABEL: _words?F
// CHECK-NOT: EXTR
// CHECK: RETS
unsigned words(unsigned v) {
  PT1 += v;
  return XP1IC;
}

// The carry of a compare into an extended SFR's bit: through a register,
// not BMOV XP1IC.6, C.
// CHECK-LABEL: _cmpput?F
// CHECK-NOT: , C
// CHECK: EXTR #1
// CHECK-NEXT: BMOV XP1IC.6, R{{[0-9]+}}.0
void cmpput(unsigned a, unsigned b) { _putbit(a < b, XP1IC, 6); }

// A plain SFR's bit into an extended one, and the other way: through a
// register, not BMOV XP1IC.6, CC15IC.3.
// CHECK-LABEL: _copy?F
// CHECK: MOV [[R:R[0-9]+]], CC15IC
// CHECK-NEXT: EXTR #1
// CHECK-NEXT: BMOV XP1IC.6, [[R]].3
void copy(void) { _putbit(_getbit(CC15IC, 3), XP1IC, 6); }
// CHECK-LABEL: _copy2?F
// CHECK-NOT: EXTR
// CHECK: MOV [[R:R[0-9]+]], XP1IC
// CHECK-NEXT: BMOV CC15IC.6, [[R]].3
void copy2(void) { _putbit(_getbit(XP1IC, 3), CC15IC, 6); }

// An address in the extended area.
// CHECK-LABEL: _at?F
// CHECK: EXTR #1
// CHECK-NEXT: BSET 0F18EH.6
void at(void) { *(volatile unsigned *)0xF18E |= 0x40; }

// ZEROS or ONES into an address there: the address is the 16-bit mem operand
// and ZEROS the reg one, so no EXTR (it would store F11CH's contents).
// CHECK-LABEL: _atzero?F
// CHECK-NOT: EXTR
// CHECK: MOV 0F16CH, ZEROS
// CHECK-NOT: EXTR
// CHECK: RETS
void atzero(void) { *(volatile unsigned *)0xF16C = 0; }
// CHECK-LABEL: _atones?F
// CHECK-NOT: EXTR
// CHECK: MOV 0F16CH, ONES
// CHECK-NOT: EXTR
// CHECK: RETS
void atones(void) { *(volatile unsigned *)0xF16C = 0xFFFF; }
// CHECK-LABEL: _atinc?F
// CHECK-NOT: EXTR
// CHECK: SUB 0F050H, ONES
// CHECK-NOT: EXTR
// CHECK: RETS
void atinc(void) { ++*(volatile unsigned *)0xF050; }
// CHECK-LABEL: _atbyte?F
// CHECK-NOT: EXTR
// CHECK: MOVB 0F16CH, ZEROS
// CHECK-NOT: EXTR
// CHECK: RETS
void atbyte(void) { *(volatile unsigned char *)0xF16C = 0; }

// Nor does it join the sequence of the bits around it.
// CHECK-LABEL: _atmixed?F
// CHECK: EXTR #1
// CHECK-NEXT: BSET 0F16CH.6
// CHECK-NEXT: MOV 0F16EH, ZEROS
// CHECK-NEXT: EXTR #1
// CHECK-NEXT: BCLR 0F178H.7
void atmixed(void) {
  *(volatile unsigned *)0xF16C |= 0x40;
  *(volatile unsigned *)0xF16E = 0;
  *(volatile unsigned *)0xF178 &= ~0x80u;
}

// _bfld and _testclear (inline assembly, %E). _bfld writes only the bytes
// its mask has bits in (issue 46).
// CHECK-LABEL: _bf?F
// CHECK: EXTR #1
// CHECK-NEXT: BFLDL DP1L, #15, #5
// CHECK-NOT: BFLD
// CHECK: RETS
// CHECK-LABEL: _bf2?F
// CHECK: EXTR #1
// CHECK-NEXT: BFLDL DP1L, #240, #80
// CHECK: EXTR #1
// CHECK-NEXT: BFLDH DP1L, #15, #10
// CHECK-LABEL: _bfp?F
// CHECK-NOT: EXTR
// CHECK: BFLDL P2, #15, #5
// CHECK-NOT: BFLD
// CHECK: BFLDH P2, #15, #10
// CHECK-NOT: BFLD
// CHECK: RETS
void bf(void) { _bfld(DP1L, 0x0F, 0x05); }
void bf2(void) { _bfld(DP1L, 0x0FF0, 0x0A50); }
void bfp(void) { _bfld(P2, 0x0F, 0x05); _bfld(P2, 0x0F00, 0x0A00); }
// CHECK-LABEL: _tc?F
// CHECK: EXTR #1
// CHECK-NEXT: JBC XP1IR,
int tc(void) { return _testclear(XP1IR); }

// A _bitword bit set from a compare: by its address (_bw.6), not NOF.
// CHECK-LABEL: _tobw?F
// CHECK: BMOVN _bw.6, Z
_bitword bw;
void tobw(unsigned v) { _putbit(v, bw, 6); }
