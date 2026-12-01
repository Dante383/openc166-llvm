; RUN: llc -mtriple=c166 < %s | FileCheck %s

; Compare and branch stay one instruction until they are printed, so that
; no register copy (which sets the flags on the C166) can come between
; CMP and JMP. JMP is generic: openc166 picks JMPR or JMPA.

source_filename = "branch.c"

; A min or max compares non-strict (equal values give the same either way),
; as a select beside it written x >= m does, so that they share a compare.
; CHECK-LABEL: _max:
; CHECK:       CMP R4, R13
; CHECK-NEXT:  JMP cc_SGE, ?LBB0_2
define i16 @max(i16 %a, i16 %b) {
  %c = icmp sgt i16 %a, %b
  %r = select i1 %c, i16 %a, i16 %b
  ret i16 %r
}

; CHECK-LABEL: _umin:
; CHECK:       JMP cc_ULE,
define i16 @umin(i16 %a, i16 %b) {
  %c = icmp ult i16 %a, %b
  %r = select i1 %c, i16 %a, i16 %b
  ret i16 %r
}

; CHECK-LABEL: _loop:
; CHECK:       CMP R13, #0
; CHECK-NEXT:  JMP cc_EQ, ?LBB2_4
; CHECK:       ?LBB2_2:
; CHECK:       ADD R4, [R[[P:[1-3]]]+]
; CHECK-NEXT:  SUB R13, #1
; CHECK-NEXT:  JMP cc_NE, ?LBB2_2
define i16 @loop(ptr %p, i16 %n) {
entry:
  %z = icmp eq i16 %n, 0
  br i1 %z, label %done, label %body
body:
  %i = phi i16 [ 0, %entry ], [ %i1, %body ]
  %s = phi i16 [ 0, %entry ], [ %s1, %body ]
  %q = getelementptr i16, ptr %p, i16 %i
  %v = load i16, ptr %q
  %s1 = add i16 %s, %v
  %i1 = add i16 %i, 1
  %e = icmp eq i16 %i1, %n
  br i1 %e, label %done, label %body
done:
  %r = phi i16 [ 0, %entry ], [ %s1, %body ]
  ret i16 %r
}
