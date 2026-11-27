// RUN: %clang_cc1 -triple c166 -E -dM %s -o - | FileCheck %s
// RUN: not %clang_cc1 -triple c166 -fsyntax-only -DFAR %s 2>&1 \
// RUN:   | FileCheck --check-prefix=FAR %s

// CHECK: #define _C166 89
// CHECK: #define _MODEL 's'
// CHECK: #define _at(address) __attribute__((section(".c166.at." #address)))
// CHECK: #define _interrupt(number)
// CHECK: #define _near
// CHECK: #define _sfr extern volatile unsigned int __attribute__((section(".c166.sfr")))

#ifdef FAR
// FAR: error: _far is not supported yet (small memory model only)
_far int x;
#endif
