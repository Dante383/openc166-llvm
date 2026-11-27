// RUN: %clang --target=c166 -### %s -o out.hex 2>&1 | FileCheck %s

// "clang -c" writes an A166 module (the back end writes assembly for an
// object), and linking runs openc166 on the modules.

// CHECK: "-cc1" "-triple" "c166"
// CHECK-SAME: "-emit-obj"
// CHECK-SAME: "-internal-isystem" "{{.*}}include"
// CHECK: openc166" "{{.*}}.o" "-o" "out.hex"
