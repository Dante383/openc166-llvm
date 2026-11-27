// RUN: %clang --target=c166 -mabi=tiny -O2 -S -o - %s | FileCheck %s

// Clang's output is A166 source that openc166 assembles: no ELF-only
// directives.

// CHECK:      $NOMACRO
// CHECK-NEXT: $CASE
// CHECK-NEXT: $MOD167
// CHECK-NEXT: $INCLUDE(REG167.INC)
// CHECK-NEXT: ASM_OUTPUT_PR SECTION CODE WORD PUBLIC 'CPROGRAM'
// CHECK-NOT:  .addrsig
// CHECK-NOT:  .section
// CHECK-NOT:  .text

// CHECK:      PUBLIC _add
// CHECK:      _add:
// CHECK:      MOV R4, R12
// CHECK-NEXT: ADD R4, R13
// CHECK-NEXT: RET
int add(int a, int b) { return a + b; }

// CHECK:      ASM_OUTPUT_PR ENDS
// CHECK-NEXT: END
