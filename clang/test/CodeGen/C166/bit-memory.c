// RUN: %clang --target=c166 -Os -S -o - %s | FileCheck %s

// Bits of bit-addressable memory (0FD00H-0FDFFH, bit-addressable SFRs) are
// tested and changed in place, bytes too: a byte at an odd address is the
// high byte of its word.

#include <c166.h>

#define flags (*(volatile unsigned char *)0xFD7AU)
#define flagsh (*(volatile unsigned char *)0xFD7BU)
#define wflags (*(volatile unsigned int *)0xFD7AU)
#define other (*(volatile unsigned char *)0xE000U)
void f(void);

// CHECK-LABEL: _t1:
// CHECK:       JNB 0FD7AH.2,
void t1(void) { if (flags & 0x04) f(); }

// CHECK-LABEL: _t2:
// CHECK-NEXT:  _t2?F PROC FAR
// CHECK-NEXT:  ; %bb.0:
// CHECK-NEXT:  BCLR 0FD7AH.0
// CHECK-NEXT:  RETS
void t2(void) { flags &= ~0x01; }

// CHECK-LABEL: _t3:
// CHECK:       BSET 0FD7AH.7
void t3(void) { flags |= 0x80; }

// CHECK-LABEL: _t4:
// CHECK:       JB 0FD7AH.9,
void t4(void) { if (!(flagsh & 0x02)) f(); }

// CHECK-LABEL: _t5:
// CHECK:       BCLR 0FD7AH.14
void t5(void) { flagsh &= ~0x40; }

// CHECK-LABEL: _t6:
// CHECK:       BMOVN 0FD7AH.12, 0FD7AH.12
void t6(void) { flagsh ^= 0x10; }

// CHECK-LABEL: _t7:
// CHECK:       JNB 0FD7AH.10,
void t7(void) { if (wflags & 0x400) f(); }

// _getbit and _putbit on a fixed address.
// CHECK-LABEL: _t8:
// CHECK:       JNB 0FD10H.2,
// CHECK-LABEL: _t9:
// CHECK:       BSET 0FD10H.3
void t8(void) { if (_getbit(*(volatile unsigned int *)0xFD10U, 2)) f(); }
void t9(void) { _putbit(1, *(volatile unsigned int *)0xFD10U, 3); }

// A _bitword variable by its name, not SOF.
// CHECK-LABEL: _t10:
// CHECK:       JNB _bw.3,
// CHECK:       BSET _bw.8
_bitword bw;
void t10(void) { if (bw & 8) f(); bw |= 0x100; }

// Not bit-addressable: through a register.
// CHECK-LABEL: _t11:
// CHECK:       MOVBZ R4, 0E000H
// CHECK-NEXT:  JNB R4.2,
// CHECK-LABEL: _t12:
// CHECK:       ORB 0E000H, RL4
void t11(void) { if (other & 0x04) f(); }
void t12(void) { other |= 4; }
