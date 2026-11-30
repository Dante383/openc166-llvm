; RUN: llc -mtriple=c166 -target-abi=tiny < %s | FileCheck %s
; RUN: llc -mtriple=c166 -target-abi=tiny -O0 < %s | FileCheck %s --check-prefix=O0

; A 32-bit shift by a variable count is a branch on bit 4 of the count and
; 16-bit shifts, not a call to the C runtime (___lshrsi3 and friends). The
; instructions use the count's low four bits: no AND #15, and 16 - n is
; NEG n. A count that may be 0 takes the crossing bits as (hi << 1) << ~n.

target datalayout = "e-m:o-p:16:16-p1:32:16-p2:32:16-p3:32:16-p4:16:16-i32:16-i64:16-f32:16-f64:16-a:8-n8:16-S16"

; CHECK-LABEL: _shr:
; CHECK: JNB R14.4,
; CHECK-NOT: AND
; CHECK: SHR R4, R14
; CHECK: MOV R5, #0
; CHECK: SHR R12, R14
; CHECK: CPL
; CHECK: SHL {{R[0-9]+}}, #1
; CHECK-NOT: CALL
; O0-LABEL: _shr:
; O0-NOT: CALL
; O0: RET
define i32 @shr(i32 %p, i16 %s) {
  %n = zext i16 %s to i32
  %r = lshr i32 %p, %n
  ret i32 %r
}

; CHECK-LABEL: _shl:
; CHECK: JNB R14.4,
; CHECK: MOV R4, #0
; CHECK-NOT: CALL
define i32 @shl(i32 %p, i16 %s) {
  %n = zext i16 %s to i32
  %r = shl i32 %p, %n
  ret i32 %r
}

; CHECK-LABEL: _sar:
; CHECK: JNB R14.4,
; CHECK: ASHR {{R[0-9]+}}, #15
; CHECK-NOT: CALL
define i32 @sar(i32 %p, i16 %s) {
  %n = zext i16 %s to i32
  %r = ashr i32 %p, %n
  ret i32 %r
}

; 16 - x with x < 16 (16 - _prior(d)): 1..16, never 0, and the crossing
; bits shift by x itself.
; CHECK-LABEL: _shrk:
; CHECK: JNB {{R[0-9]+}}.4,
; CHECK-NOT: CPL
; CHECK-NOT: NEG
; CHECK: SHL {{R[0-9]+}}, R14
; CHECK: RET
define i32 @shrk(i32 %p, i16 %x) {
  %c = icmp ult i16 %x, 16
  call void @llvm.assume(i1 %c)
  %s = sub nuw nsw i16 16, %x
  %n = zext i16 %s to i32
  %r = lshr i32 %p, %n
  ret i32 %r
}

; Bit 4 known clear: no branch.
; CHECK-LABEL: _shrsmall:
; CHECK-NOT: JNB
; CHECK-NOT: JB
; CHECK-NOT: AND
; CHECK-NOT: XOR
; CHECK: CPL
; CHECK: RET
define i32 @shrsmall(i32 %p, i16 %s) {
  %m = and i16 %s, 15
  %n = zext i16 %m to i32
  %r = lshr i32 %p, %n
  ret i32 %r
}

declare void @llvm.assume(i1)
