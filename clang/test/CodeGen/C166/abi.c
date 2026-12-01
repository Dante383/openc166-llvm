// RUN: %clang --target=c166 -mabi=tiny -O2 -S -o - %s | FileCheck %s
// RUN: %clang_cc1 -triple c166 -emit-llvm -o - %s | FileCheck --check-prefix=IR %s

// Results as TASKING C166 Classic returns them (manual v8.9, table 3-15),
// as the stock 5WY19 firmware shows.

// A char result is only in RL4: TASKING leaves RH4 as it is (MOVB RL4, #0),
// so the caller extends it. char arguments are extended by the caller.
// IR: declare i8 @uc()
// IR: define{{.*}} i8 @rc(i8 noundef zeroext %x)
// CHECK-LABEL: _g1:
// CHECK:       CALL _uc
// CHECK-NEXT:  MOVBZ R4, RL4
unsigned char uc(void);
int g1(void) { return uc() + 1000; }
unsigned char rc(unsigned char x) { return x + 1; }

// A _Bool (TASKING: bit) result is in USR0, PSW.6.
// IR: define{{.*}} zeroext i1 @gt(
// CHECK-LABEL: _gt:
// CHECK:       BMOV USR0, R4.0
// CHECK-NEXT:  RET
_Bool gt(int x) { return x > 3; }

// A branch on it is JB/JNB USR0; a value from it MOV/BMOV.
// CHECK-LABEL: _g2:
// CHECK:       CALL _flag
// CHECK:       JB USR0,
_bit flag(void);
int g2(void) { return flag() ? 5 : 7; }
// CHECK-LABEL: _g3:
// CHECK:       CALL _flag
// CHECK-NEXT:  MOV R[[R:[0-9]+]], #0
// CHECK-NEXT:  BMOV R[[R]].0, USR0
int g3v;
void g3(void) { g3v = flag(); }

// The bit of a word as it is (BMOV USR0, R12.6), or its complement
// (BMOVN), and a bit of a flag word straight from memory.
// CHECK-LABEL: _bit6:
// CHECK:       BMOV USR0, R12.6
// CHECK-NEXT:  RET
_Bool bit6(unsigned x) { return (x >> 6) & 1; }
// CHECK-LABEL: _nbit6:
// CHECK:       BMOVN USR0, R12.6
// CHECK-NEXT:  RET
_Bool nbit6(unsigned x) { return !(x & 0x40); }
// CHECK-LABEL: _fbit:
// CHECK:       BMOV USR0, 0FD50H.10
// CHECK-NEXT:  RET
_Bool fbit(void) { return (*(volatile unsigned *)0xFD50U >> 10) & 1; }
// CHECK-LABEL: _fbyte:
// CHECK:       BMOV USR0, 0FD50H.10
// CHECK-NEXT:  RET
_Bool fbyte(void) { return *(volatile unsigned char *)0xFD51U & 4; }

// A struct result comes back in a block the caller reserves on the user
// stack above the stack arguments; R4 points at it.
// CHECK-LABEL: _mk:
// CHECK:       MOV R4, [R0]
// CHECK:       MOV [R0+#2], R4
// CHECK:       MOV R4, R0
// CHECK-NEXT:  ADD R4, #2
// CHECK-NEXT:  RET
struct S { int a, b, c; };
struct S mk(int a, int b, int c, int d, int e) {
  struct S s = {a + e, b, c * d};
  return s;
}
