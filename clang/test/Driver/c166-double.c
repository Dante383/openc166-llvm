// RUN: %clang --target=c166 -mdouble=32 -### -c %s 2>&1 | FileCheck %s
// RUN: %clang --target=c166 -mdouble=32 -dM -E %s | FileCheck --check-prefix=SINGLE %s
// RUN: %clang --target=c166 -dM -E %s | FileCheck --check-prefix=DOUBLE %s

// double is 64 bits; -mdouble=32 (TASKING's -F) makes it 32.
// CHECK: "-mdouble=32"
// SINGLE: #define _SINGLE_FP 1
// SINGLE: #define __SIZEOF_DOUBLE__ 4
// DOUBLE: #define _DOUBLE_FP 1
// DOUBLE: #define __SIZEOF_DOUBLE__ 8
