// A call through a constant function pointer (a function at a fixed
// address) is a direct CALLS seg, off (JMPS at the end of a function; CALLA
// in near code), not __c166_icall.
// RUN: %clang --target=c166 -O2 -S -o - %s | FileCheck %s
// RUN: %clang --target=c166 -mabi=tiny -O2 -S -o - %s | FileCheck --check-prefix=NEAR %s

typedef void (*tp_fn)(unsigned char);
typedef int (*tp_g)(int, int);

// CHECK-LABEL: _tail?F PROC FAR
// CHECK: MOV R12, #0
// CHECK-NEXT: JMPS 8, 45302
// CHECK-NEXT: _tail?F ENDP
// NEAR-LABEL: _tail:
// NEAR: CALLA cc_UC, 45302
void tail(void) { ((tp_fn)0x8B0F6UL)(0); }

// CHECK-LABEL: _ret?F PROC FAR
// CHECK: MOV R13, #3
// CHECK-NEXT: CALLS 8, 45302
// CHECK-NEXT: ADD R4, #1
// CHECK-NEXT: RETS
int ret(int a) { return ((tp_g)0x8B0F6UL)(a, 3) + 1; }

// CHECK-LABEL: _seg0?F PROC FAR
// CHECK: JMPS 0, 4660
void seg0(void) { ((tp_fn)0x1234UL)(2); }

// Not a constant: through __c166_icall.
extern tp_fn hook;
// CHECK-LABEL: _viaptr?F PROC FAR
// CHECK: JMPS SEG ___c166_icall, SOF ___c166_icall
// NEAR-LABEL: _viaptr:
// NEAR: CALLI cc_UC, [R{{[0-9]+}}]
void viaptr(void) { hook(3); }

// CHECK-NOT: CALLS SEG ___c166_icall
