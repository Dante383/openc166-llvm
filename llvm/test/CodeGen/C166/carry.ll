; RUN: llc -mtriple=c166 -target-abi=tiny < %s | FileCheck %s

; Unsigned compares and carries as the C flag.

target datalayout = "e-m:o-p:16:16-p1:32:16-p2:32:16-p3:32:16-p4:16:16-i32:16-i64:16-f32:16-f64:16-a:8-n8:16-S16"

; y + (a < b): CMP a, b leaves a < b in C, ADDC adds it.
; CHECK-LABEL: _addlt:
; CHECK: CMP R13, R14
; CHECK-NEXT: ADDC R4, #0
; CHECK-NEXT: RET
define i16 @addlt(i16 %y, i16 %a, i16 %b) {
  %c = icmp ult i16 %a, %b
  %z = zext i1 %c to i16
  %r = add i16 %y, %z
  ret i16 %r
}

; y + (a <= b) = y + 1 - (b < a): SUBC #0FFFFH.
; CHECK-LABEL: _addle:
; CHECK: CMP R14, R13
; CHECK-NEXT: SUBC R4, #65535
; CHECK-NEXT: RET
define i16 @addle(i16 %y, i16 %a, i16 %b) {
  %c = icmp ule i16 %a, %b
  %z = zext i1 %c to i16
  %r = add i16 %y, %z
  ret i16 %r
}

; y - (a < b): SUBC #0.
; CHECK-LABEL: _sublt:
; CHECK: CMP R13, R14
; CHECK-NEXT: SUBC R4, #0
define i16 @sublt(i16 %y, i16 %a, i16 %b) {
  %c = icmp ult i16 %a, %b
  %z = zext i1 %c to i16
  %r = sub i16 %y, %z
  ret i16 %r
}

; y + sext(a >= b) = y - 1 + (a < b): ADDC #0FFFFH.
; CHECK-LABEL: _addsge:
; CHECK: CMP R13, R14
; CHECK-NEXT: ADDC R4, #65535
define i16 @addsge(i16 %y, i16 %a, i16 %b) {
  %c = icmp uge i16 %a, %b
  %z = sext i1 %c to i16
  %r = add i16 %y, %z
  ret i16 %r
}

; a > 100 is !(a < 101).
; CHECK-LABEL: _addgtk:
; CHECK: CMP R13, #101
; CHECK-NEXT: SUBC R4, #65535
define i16 @addgtk(i16 %y, i16 %a) {
  %c = icmp ugt i16 %a, 100
  %z = zext i1 %c to i16
  %r = add i16 %y, %z
  ret i16 %r
}

; Signed compares have no carry: left alone.
; CHECK-LABEL: _addslt:
; CHECK-NOT: ADDC
; CHECK: RET
define i16 @addslt(i16 %y, i16 %a, i16 %b) {
  %c = icmp slt i16 %a, %b
  %z = zext i1 %c to i16
  %r = add i16 %y, %z
  ret i16 %r
}

; The carry of an add of a constant, past a MOV: no CMP of the sum with
; the operand it was copied from.
; CHECK-LABEL: _ovk:
; CHECK: ADD [[S:R[0-9]+]], #128
; CHECK-NEXT: MOV R4, #255
; CHECK-NEXT: JMP cc_C,
define i16 @ovk(i16 %q) {
  %o = call { i16, i1 } @llvm.uadd.with.overflow.i16(i16 %q, i16 128)
  %c = extractvalue { i16, i1 } %o, 1
  %s = extractvalue { i16, i1 } %o, 0
  %h = lshr i16 %s, 8
  %r = select i1 %c, i16 255, i16 %h
  ret i16 %r
}

; A saturating add of a constant: ADD #1, no register for the 1.
; CHECK-LABEL: _satk:
; CHECK: ADD R4, #1
; CHECK-NEXT: JMP cc_NC,
; CHECK-NEXT: MOV R4, #65535
; CHECK-LABEL: _ssatk:
; CHECK: SUB R4, #5
; CHECK-NEXT: JMP cc_NV,
define i16 @satk(i16 %q) {
  %r = call i16 @llvm.uadd.sat.i16(i16 %q, i16 1)
  ret i16 %r
}
define i16 @ssatk(i16 %q) {
  %r = call i16 @llvm.ssub.sat.i16(i16 %q, i16 5)
  ret i16 %r
}

; ov || t > hi: a branch on each, not a 0/1 value tested again.
; CHECK-LABEL: _ovor:
; CHECK: ADD [[T:R[0-9]+]], {{R1[34]}}
; CHECK-NEXT: JMP cc_C, [[L:\?LBB[0-9_]+]]
; CHECK: CMP [[T]], R15
; CHECK-NEXT: JMP cc_UGT, [[L]]
; CHECK-NOT: JB
define i16 @ovor(i16 %q, i16 %a, i16 %b, i16 %hi) {
  %o = call { i16, i1 } @llvm.uadd.with.overflow.i16(i16 %a, i16 %b)
  %c = extractvalue { i16, i1 } %o, 1
  %t = extractvalue { i16, i1 } %o, 0
  %gt = icmp ugt i16 %t, %hi
  %or = select i1 %c, i1 true, i1 %gt
  br i1 %or, label %dec, label %out
dec:
  %d = add i16 %q, -1
  br label %out
out:
  %r = phi i16 [ %d, %dec ], [ %q, %0 ]
  ret i16 %r
}

declare { i16, i1 } @llvm.uadd.with.overflow.i16(i16, i16)
declare i16 @llvm.uadd.sat.i16(i16, i16)
declare i16 @llvm.ssub.sat.i16(i16, i16)
