; RUN: llc -mtriple=c166 -O2 < %s | FileCheck %s
; A _Bool result that is the condition of the branch deciding the path
; is the constant of each path: BSET or BCLR USR0 (compiler issue 35).

@t = external global i16
@g = external global i16

; CHECK-LABEL: _set_if_longer:
; CHECK-NOT:  AND
; CHECK-NOT:  SUBC
; CHECK:      MOV NOF _g, R4
; CHECK-NEXT: BSET USR0
; CHECK-NEXT: RETS
; CHECK:      BCLR USR0
; CHECK-NEXT: RETS
define zeroext i1 @set_if_longer(i16 %v) {
entry:
  %0 = load i16, ptr @t, align 2
  %cmp = icmp uge i16 %v, %0
  %cmp1 = icmp ne i16 %v, 0
  %c = and i1 %cmp1, %cmp
  br i1 %c, label %if.end, label %return
if.end:
  store i16 %v, ptr @t, align 2
  store i16 1, ptr @g, align 2
  br label %return
return:
  ret i1 %c
}

; Not known on every edge: the value as it is.
; CHECK-LABEL: _unknown:
; CHECK:      BMOV USR0
define zeroext i1 @unknown(i16 %v, i1 %d) {
entry:
  %c = icmp ne i16 %v, 0
  br i1 %d, label %other, label %test
test:
  br i1 %c, label %if.end, label %return
if.end:
  store i16 %v, ptr @t, align 2
  br label %return
other:
  store i16 0, ptr @g, align 2
  br label %return
return:
  ret i1 %c
}
