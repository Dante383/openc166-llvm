// RUN: %clang_cc1 -triple c166 -emit-llvm -o - %s | FileCheck %s
// RUN: %clang_cc1 -triple c166 -dM -E -o - %s | FileCheck --check-prefix=DEFS %s

// Types follow TASKING C166 Classic, small memory model.

// CHECK: target datalayout = "e-m:o-P3-p:16:16-p1:32:16-p2:32:16-p3:32:16-p4:16:16-p5:32:16:16:16-i32:16-i64:16-f32:16-f64:16-a:8-n8:16-S16"
// CHECK: target triple = "c166"

int i_size = sizeof(int);       // CHECK: @i_size = global i16 2
int l_size = sizeof(long);      // CHECK: @l_size = global i16 4
int p_size = sizeof(void *);    // CHECK: @p_size = global i16 2
int d_size = sizeof(double);    // CHECK: @d_size = global i16 8
int l_align = _Alignof(long);   // CHECK: @l_align = global i16 2
int f_size = sizeof(int _far *);  // CHECK: @f_size = global i16 4
int h_size = sizeof(int _huge *); // CHECK: @h_size = global i16 4
// Functions are far in the small model: segment offset and segment.
int fn_size = sizeof(void (*)(void)); // CHECK: @fn_size = global i16 4
// size_t is 16 bits but in the huge model.
int z_size = sizeof(__SIZE_TYPE__);   // CHECK: @z_size = global i16 2

// CHECK: define{{.*}} i16 @add(i16 noundef %a, i16 noundef %b){{.*}} addrspace(3)
int add(int a, int b) { return a + b; }

// Far data (medium, large): unqualified pointers are 32-bit; locals are
// near (address space 4); medium has near functions in address space 4.
// RUN: %clang_cc1 -triple c166 -target-abi medium -emit-llvm -o - %s \
// RUN:   | FileCheck --check-prefix=MEDIUM %s
// RUN: %clang_cc1 -triple c166 -target-abi large -emit-llvm -o - %s \
// RUN:   | FileCheck --check-prefix=LARGE %s
// MEDIUM: target datalayout = "e-m:o-P4-A4-p:32:16-
// MEDIUM: @p_size = global i16 4
// MEDIUM: @fn_size = global i16 2
// MEDIUM: define{{.*}} i16 @add(i16 noundef %a, i16 noundef %b){{.*}} addrspace(4)
// RUN: %clang_cc1 -triple c166 -target-abi huge -emit-llvm -o - %s \
// RUN:   | FileCheck --check-prefix=HUGE %s
// HUGE: target datalayout = "e-m:o-P3-A4-p:32:16-
// HUGE: @fn_size = global i16 4
// HUGE: @z_size = global i16 4
// LARGE: target datalayout = "e-m:o-P3-A4-p:32:16-
// LARGE: @p_size = global i16 4
// LARGE: @fn_size = global i16 4
// LARGE: define{{.*}} i16 @add(i16 noundef %a, i16 noundef %b){{.*}} addrspace(3)

// DEFS: #define _C166 89
// DEFS: #define __C166__ 1
// DEFS: #define __INT_MAX__ 32767
// DEFS: #define __c166__ 1
