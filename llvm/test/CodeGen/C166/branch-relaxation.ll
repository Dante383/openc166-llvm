; RUN: llc -mtriple=c166 < %s | FileCheck %s

; JB/JNB reach only about 256 bytes: a jump on a bit over more code than
; that becomes the opposite jump over a generic JMP.

source_filename = "branch-relaxation.c"

@S0RIR = external global i8, section ".c166.bit"

; CHECK-LABEL: _far:
; CHECK:       JB S0RIR, ?LBB0_1
; CHECK-NEXT:  JMP cc_UC, ?LBB0_2
define void @far(ptr %p) {
entry:
  %b = load volatile i8, ptr @S0RIR
  %t = icmp eq i8 %b, 0
  br i1 %t, label %done, label %body
body:
  call void asm sideeffect "NOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP\0ANOP", ""()
  br label %done
done:
  ret void
}

; Near enough: one JNB.
; CHECK-LABEL: _near:
; CHECK:       JNB S0RIR, ?LBB1_2
; CHECK-NOT:   JMP
; CHECK:       RET
define void @near(ptr %p) {
entry:
  %b = load volatile i8, ptr @S0RIR
  %t = icmp eq i8 %b, 0
  br i1 %t, label %done, label %body
body:
  store volatile i16 1, ptr %p
  br label %done
done:
  ret void
}
