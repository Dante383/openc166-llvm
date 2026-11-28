; RUN: llc -mtriple=c166 -target-abi=tiny < %s | FileCheck %s

; A struct passed by value (TASKING): a copy on the user stack, words in
; order, and every argument after it on the stack too. The callee uses the
; copy where it is.

target datalayout = "e-m:o-p:16:16-p1:32:16-p2:32:16-p3:32:16-p4:16:16-i32:16-i64:16-f32:16-f64:16-a:8-n8:16-S16"
%struct.p = type { i16, i16, i16 }
@g = global %struct.p { i16 1, i16 2, i16 3 }, align 2
; CHECK-LABEL: _take:
; CHECK: MOV R5, [R0+#6]
; CHECK-NEXT: MOV R4, [R0+#2]
define i16 @take(i16 %a, ptr byval(%struct.p) align 2 %s, i16 %b) {
  %y = getelementptr inbounds i8, ptr %s, i16 2
  %v = load i16, ptr %y, align 2
  %r = add i16 %v, %b
  ret i16 %r
}
; CHECK-LABEL: _give:
; CHECK: MOV R4, _g+4
; CHECK-NEXT: MOV [R0+#4], R4
; CHECK: MOV [R0], R4
; CHECK: MOV R4, #20
; CHECK-NEXT: MOV [R0+#6], R4
; CHECK-NEXT: MOV R12, #10
; CHECK-NEXT: CALL _take
define i16 @give() {
  %r = call i16 @take(i16 10, ptr byval(%struct.p) align 2 @g, i16 20)
  ret i16 %r
}

; A166 has no weak symbols: an ODR definition (a C++ inline function) is
; local to each module that has it, with no .weak or .hidden.
; CHECK-NOT: PUBLIC _helper
; CHECK-NOT: .weak
; CHECK-NOT: .hidden
; CHECK: _helper:
; CHECK: MOV R4, R12
define linkonce_odr hidden i16 @helper(i16 %x) {
  ret i16 %x
}
define i16 @use() {
  %r = call i16 @helper(i16 1)
  ret i16 %r
}
