; RUN: llc -mtriple=c166 < %s | FileCheck %s

; A negative offset from a register is a 16-bit [Rw+#data16] that wraps.

source_filename = "negative-offset.c"

; CHECK-LABEL: _before:
; CHECK:       MOV R4, [R12+#65534]
define i16 @before(ptr %p) {
  %q = getelementptr i16, ptr %p, i16 -1
  %v = load i16, ptr %q
  ret i16 %v
}
