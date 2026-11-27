; RUN: llc -mtriple=c166 -target-abi=tiny < %s | FileCheck %s

; An empty function becomes a RET inside the module's code section, in
; Keil A166 syntax with TASKING's leading underscore.

source_filename = "empty.c"

; CHECK:      $NOMACRO
; CHECK-NEXT: $CASE
; CHECK-NEXT: $MOD167
; CHECK-NEXT: $INCLUDE(REG167.INC)
; CHECK-NEXT: EMPTY_PR SECTION CODE WORD PUBLIC 'CPROGRAM'
; CHECK:      PUBLIC _f
; CHECK-NEXT: _f:
; CHECK:      RET
; CHECK:      EMPTY_PR ENDS
; CHECK-NEXT: END
define void @f() {
  ret void
}
