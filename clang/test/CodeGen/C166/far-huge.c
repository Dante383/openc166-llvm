// RUN: %clang --target=c166 -Os -S -o - %s | FileCheck %s

// _huge pointers: segment offset and segment, EXTS Rseg, #1. _far
// pointers: page offset and page number, EXTP Rpage, #1. Both 32 bits, low
// word first (R12 offset, R13 segment/page, as TASKING passes them).

#include <c166.h>

// CHECK-LABEL: _peek:
// CHECK:       EXTS R13, #1
// CHECK-NEXT:  MOV R4, [R12]
unsigned peek(const unsigned _huge *p) { return *p; }

// CHECK-LABEL: _pokeb:
// CHECK:       EXTS R13, #1
// CHECK-NEXT:  MOVB [R12], RL{{[0-9]}}
void pokeb(unsigned char _huge *p, unsigned char v) { *p = v; }

// CHECK-LABEL: _farword:
// CHECK:       EXTP R13, #1
// CHECK-NEXT:  MOV R4, [R12]
int farword(const int _far *p) { return *p; }

// Huge pointer arithmetic is 32-bit.
// CHECK-LABEL: _next:
// CHECK:       ADD R4,
// CHECK:       ADDC R5,
const char _huge *next(const char _huge *p, long n) { return p + n; }

// A near pointer made huge: its page comes from the DPP that selects it.
// CHECK-LABEL: _tohuge:
// CHECK:       SHR R12, #13
// CHECK:       MOV R5, [R12+#65024]
void _huge *tohuge(void *p) { return p; }

// CHECK-LABEL: _flash:
// CHECK:       MOV [[SEG:R[0-9]+]], #8
// CHECK:       MOV [[OFF:R[0-9]+]], #4096
// CHECK-NEXT:  EXTS [[SEG]], #1
// CHECK-NEXT:  MOV R4, {{\[}}[[OFF]]{{\]}}
unsigned flash(void) { return *(const unsigned _huge *)_mkhp(0x1000, 8); }
