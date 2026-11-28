; RUN: llc -mtriple=c166 -target-abi=huge < %s | FileCheck %s

; The huge memory model: as large, and objects may be over 64 KB. Variables
; and constants go into XDATA and XCONST sections, which may cross
; segments, and the second word of a 32-bit access through a pointer
; carries into the segment.

target datalayout = "e-m:o-P3-A4-p:32:16-p1:32:16-p2:32:16-p3:32:16-p4:16:16-i32:16-i64:16-f32:16-f64:16-a:8-n8:16-S16"

@big = constant [70000 x i8] zeroinitializer, align 2
@v = global i16 7, align 2
@z = global i32 0, align 2

; CHECK-LABEL: _at?F PROC FAR
; CHECK: EXTS R13, #1
; CHECK-NEXT: MOV R4, [R12]
; CHECK-NEXT: ADD R12, #2
; CHECK-NEXT: ADDC R13, #0
; CHECK-NEXT: EXTS R13, #1
; CHECK-NEXT: MOV R5, [R12]
define i32 @at(ptr %p) addrspace(3) {
  %v = load i32, ptr %p, align 2
  ret i32 %v
}

; CHECK: _XC SECTION XCONST WORD PUBLIC 'CHUGEROM'
; CHECK: _big:
; CHECK: C166_XDATA SECTION XDATA WORD PUBLIC 'CHUGE'
; CHECK: _v:
; CHECK: C166_XDATA_INIT SECTION XCONST WORD PUBLIC 'CHUGEROM'
; CHECK: C166_XBSS SECTION XDATA WORD PUBLIC 'CHUGE'
; CHECK: _z:
