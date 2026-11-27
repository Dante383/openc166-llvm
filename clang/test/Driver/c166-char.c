// RUN: %clang --target=c166 -### -c %s 2>&1 | FileCheck %s
// TASKING C166 makes char unsigned.
// CHECK: "-fno-signed-char"
