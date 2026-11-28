// RUN: %clang --target=c166 -nostdlib -### %s -o out.hex 2>&1 | FileCheck %s
// RUN: env OPENC166_RUNTIME=/rt %clang --target=c166 -### %s -o out.hex 2>&1 \
// RUN:   | FileCheck --check-prefix=RT %s
// RUN: env OPENC166_RUNTIME=/rt %clang --target=c166 -nostartfiles -### %s \
// RUN:   -o out.hex 2>&1 | FileCheck --check-prefix=NOSTART %s
// RUN: %clang --target=c166 -nostdlib -### %s -o out.hex 2>&1 \
// RUN:   | FileCheck --check-prefix=NOSTD %s
// RUN: env OPENC166_RUNTIME=/rt %clang --target=c166 -mabi=large -### %s \
// RUN:   -o out.hex 2>&1 | FileCheck --check-prefix=LARGE %s

// "clang -c" writes an A166 module (the back end writes assembly for an
// object), and linking runs openc166 on the modules, with openc166's
// startup code first and its runtime as library modules.

// CHECK: "-cc1" "-triple" "c166"
// CHECK-SAME: "-emit-obj"
// CHECK-SAME: "-internal-isystem" "{{.*}}include"

// The C library's headers are in the runtime.
// RUN: env OPENC166_RUNTIME=/rt %clang --target=c166 -### -c %s 2>&1 \
// RUN:   | FileCheck --check-prefix=INC %s
// INC: "-internal-isystem" "{{.*}}include" "-internal-isystem" "/rt{{/|\\\\}}include"

// RT: openc166" "/rt{{/|\\\\}}cstart.a66" "{{.*}}.o" "--lib" "/rt{{/|\\\\}}lib" "-o" "out.hex"
// NOSTART: openc166" "{{.*}}.o" "--lib" "/rt{{/|\\\\}}lib" "-o" "out.hex"
// NOSTD: openc166" "{{.*}}.o" "-o" "out.hex"
// Other memory models: their own library, and their own startup code where
// they have one (large has none: small's).
// LARGE: openc166" "/rt{{/|\\\\}}cstart.a66" "{{.*}}.o" "--lib" "/rt{{/|\\\\}}large{{/|\\\\}}lib" "-o" "out.hex"

// -mdpp= gives openc166 the pages the DPPs hold, for near data.
// RUN: %clang --target=c166 -nostdlib -mdpp=24h,28h,25h -### %s -o out.hex 2>&1 \
// RUN:   | FileCheck --check-prefix=DPP %s
// DPP: openc166" "{{.*}}.o" "--dpp" "DPP0=24h,DPP1=28h,DPP2=25h" "-o" "out.hex"
