; RUN: llc -mtriple=c166 -target-abi=tiny < %s | FileCheck %s

; A 32 / 16-bit division whose quotient an assumption bounds to 16 bits
; (c166.h's _divu32, _modu32, _div32, _mod32) is one DIVLU/DIVL: quotient
; from MDL, remainder from MDH, both from the same division, and a product
; divided where MULU left it. / and % of 16-bit values share one DIVU.

target datalayout = "e-m:o-p:16:16-p1:32:16-p2:32:16-p3:32:16-p4:16:16-i32:16-i64:16-f32:16-f64:16-a:8-n8:16-S16"

; CHECK-LABEL: _qr:
; CHECK: MOV MDL, R12
; CHECK-NEXT: MOV MDH, R13
; CHECK-NEXT: DIVLU R14
; CHECK-NOT: DIV
; CHECK-NOT: MUL
; CHECK-NOT: CALL
; CHECK: RET
define i16 @qr(i32 %n, i16 %d) {
  %dz = zext i16 %d to i32
  %q = udiv i32 %n, %dz
  %c = icmp ult i32 %q, 65536
  call void @llvm.assume(i1 %c)
  %q16 = trunc i32 %q to i16
  %n16 = trunc i32 %n to i16
  %qd = mul i16 %q16, %d
  %s = add i16 %q16, %n16
  %r = sub i16 %s, %qd
  ret i16 %r
}

; The remainder alone (x - q * y): MDH.
; CHECK-LABEL: _rem:
; CHECK: DIVLU R14
; CHECK-NEXT: MOV R4, MDH
define i16 @rem(i32 %n, i16 %d) {
  %dz = zext i16 %d to i32
  %q = udiv i32 %n, %dz
  %c = icmp ult i32 %q, 65536
  call void @llvm.assume(i1 %c)
  %q16 = trunc i32 %q to i16
  %n16 = trunc i32 %n to i16
  %qd = mul i16 %q16, %d
  %r = sub i16 %n16, %qd
  ret i16 %r
}

; Signed, the bound as two assumptions.
; CHECK-LABEL: _sq:
; CHECK: DIVL R14
; CHECK-NOT: CALL
define i16 @sq(i32 %n, i16 %d) {
  %ds = sext i16 %d to i32
  %q = sdiv i32 %n, %ds
  %c1 = icmp sgt i32 %q, -32769
  call void @llvm.assume(i1 %c1)
  %c2 = icmp slt i32 %q, 32768
  call void @llvm.assume(i1 %c2)
  %q16 = trunc i32 %q to i16
  ret i16 %q16
}

; x << 16: MOV MDL, ZEROS.
; CHECK-LABEL: _hi:
; CHECK: MOV MDL, ZEROS
; CHECK-NEXT: MOV MDH, R12
; CHECK-NEXT: DIVLU R13
define i16 @hi(i16 %a, i16 %d) {
  %az = zext i16 %a to i32
  %n = shl nuw i32 %az, 16
  %dz = zext i16 %d to i32
  %q = udiv i32 %n, %dz
  %c = icmp ult i32 %q, 65536
  call void @llvm.assume(i1 %c)
  %q16 = trunc i32 %q to i16
  ret i16 %q16
}

; CHECK-LABEL: _muldiv:
; CHECK: MULU {{R1[23]}}, {{R1[23]}}
; CHECK-NEXT: DIVLU R14
; CHECK-NEXT: MOV R4, MDL
define i16 @muldiv(i16 %a, i16 %b, i16 %d) {
  %az = zext i16 %a to i32
  %bz = zext i16 %b to i32
  %n = mul nuw i32 %az, %bz
  %dz = zext i16 %d to i32
  %q = udiv i32 %n, %dz
  %c = icmp ult i32 %q, 65536
  call void @llvm.assume(i1 %c)
  %q16 = trunc i32 %q to i16
  ret i16 %q16
}

; A quotient known to fit without an assumption (InstCombine drops one
; that is): (x >> 1) / (d | 8000H).
; CHECK-LABEL: _known:
; CHECK: DIVLU
; CHECK-NOT: CALL
define i16 @known(i32 %n, i16 %d) {
  %x = lshr i32 %n, 1
  %dd = or i16 %d, -32768
  %dz = zext i16 %dd to i32
  %q = udiv i32 %x, %dz
  %q16 = trunc i32 %q to i16
  ret i16 %q16
}

; Without the bound: the C runtime, which divides all 32 bits.
; CHECK-LABEL: _nobound:
; CHECK: CALL ___udivsi3
define i16 @nobound(i32 %n, i16 %d) {
  %dz = zext i16 %d to i32
  %q = udiv i32 %n, %dz
  %q16 = trunc i32 %q to i16
  ret i16 %q16
}

; CHECK-LABEL: _qr16:
; CHECK: MOV MDL, R12
; CHECK-NEXT: DIVU R13
; CHECK-NEXT: MOV {{R[0-9]+}}, MDL
; The remainder read where it is added: ADD Rn, MDH (0FE0CH).
; CHECK-NEXT: ADD {{R[0-9]+}}, 0FE0CH
; CHECK-NOT: DIV
; CHECK: RET
define i16 @qr16(i16 %m, i16 %d) {
  %q = udiv i16 %m, %d
  %r = urem i16 %m, %d
  %s = add i16 %q, %r
  ret i16 %s
}

declare void @llvm.assume(i1)
