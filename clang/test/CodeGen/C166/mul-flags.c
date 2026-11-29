// RUN: %clang --target=c166 -O2 -S -o - %s | FileCheck %s

// A 16x16->32 multiply is one MULU (MUL), both halves read from MDL/MDH.
// CHECK-LABEL: _mul:
// CHECK:       MULU R13, R12
// CHECK-NEXT:  MOV R4, MDL
// CHECK-NEXT:  MOV R5, MDH
// CHECK-NEXT:  RETS
unsigned long mul(unsigned a, unsigned b) { return (unsigned long)a * b; }
// CHECK-LABEL: _smul:
// CHECK:       MUL R13, R12
// CHECK-NEXT:  MOV R4, MDL
// CHECK-NEXT:  MOV R5, MDH
// CHECK-NEXT:  RETS
long smul(int a, int b) { return (long)a * b; }

// A zero test of the product jumps on the Z flag of MULU; the high half
// is read from MDH after the jump.
// CHECK-LABEL: _mulhi_nz:
// CHECK:       MOV R4, #7
// CHECK-NEXT:  MULU R13, R12
// CHECK-NEXT:  JMP cc_EQ,
// CHECK-NEXT:  ; %bb.1:
// CHECK-NEXT:  MOV R4, MDH
// CHECK-NOT:   CMP
// CHECK:       RETS
unsigned mulhi_nz(unsigned a, unsigned b) {
  unsigned long p = (unsigned long)a * b;
  return p == 0 ? 7 : (unsigned)(p >> 16);
}

// The halves used after the branch: 0 on the zero path, set before.
// CHECK-LABEL: _interp:
// CHECK:       MOV R6, #0
// CHECK-NEXT:  MULU R13, R12
// CHECK-NEXT:  JMP cc_EQ,
// CHECK-NEXT:  ; %bb.1:
// CHECK-NEXT:  MOV R12, MDL
// CHECK-NEXT:  MOV R6, MDH
extern unsigned g;
unsigned interp(unsigned a, unsigned b, unsigned c) {
  unsigned long p = (unsigned long)a * b;
  if (p)
    g = p / c;
  return (unsigned)(p >> 16);
}

// 32-bit signed overflow: V after ADDC, the limit only on that path.
// CHECK-LABEL: _sadd32:
// CHECK:       ADD R4, R14
// CHECK-NEXT:  ADDC R13, R15
// CHECK-NEXT:  JMP cc_NV,
// CHECK-NOT:   JB
// CHECK:       RETS
long sadd32(long a, long b) {
  long r;
  if (__builtin_add_overflow(a, b, &r))
    return r < 0 ? 0x7FFFFFFFL : (long)0x80000000UL;
  return r;
}
// CHECK-LABEL: _ssub32:
// CHECK:       SUBC R13, R15
// CHECK-NEXT:  JMP cc_NV,
long ssub32(long a, long b) {
  long r;
  if (__builtin_sub_overflow(a, b, &r))
    return r < 0 ? 0x7FFFFFFFL : (long)0x80000000UL;
  return r;
}
// The overflow as a value: V into a bit, no AND #1.
// CHECK-LABEL: _ovf32:
// CHECK:       ADDC R13, R15
// CHECK-NEXT:  MOV R4, #0
// CHECK-NEXT:  BMOV R4.0, V
// CHECK-NEXT:  RETS
int ovf32(long a, long b) { long r; return __builtin_add_overflow(a, b, &r); }

// Whether bits 8 and 7 differ: BCMP puts their XOR in N.
// CHECK-LABEL: _bits87:
// CHECK:       BCMP R12.8, R12.7
// CHECK-NEXT:  JMP cc_NN,
int bits87(int s) { return (s ^ (s >> 1)) & 0x80 ? 3 : 5; }
