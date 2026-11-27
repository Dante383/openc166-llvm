; RUN: llc -mtriple=c166 < %s | FileCheck %s

; Variables live in RAM, which has no bytes in the image: they only get
; space (DSB). An initialised variable's value goes, at the same offset,
; into C166_DATA_INIT in ROM, and the startup code copies it. 32-bit values
; are two DW: A166 aligns DD to 4 bytes, which would shift the copy.

source_filename = "data.c"

@a = global i16 1234
@big = global i32 100000
@text = global [5 x i8] c"C166\00"
@zero = global i16 0
@c = constant i16 7

; CHECK:      C166_DATA SECTION DATA WORD PUBLIC 'CNEAR'
; CHECK:      _a:
; CHECK-NEXT: DSB 2
; CHECK:      C166_DATA_INIT SECTION DATA WORD PUBLIC 'CNEARROM'
; CHECK-NEXT: EVEN
; CHECK-NEXT: DW 1234

; CHECK:      _big:
; CHECK-NEXT: DSB 4
; CHECK:      C166_DATA_INIT SECTION
; CHECK-NEXT: EVEN
; CHECK-NEXT: DW 34464
; CHECK-NEXT: DW 1

; CHECK:      _text:
; CHECK-NEXT: DSB 5
; CHECK:      C166_DATA_INIT SECTION
; CHECK-NEXT: DB 67

; CHECK:      C166_BSS SECTION DATA WORD PUBLIC 'CNEAR'
; CHECK:      _zero:
; CHECK-NEXT: DSB 2

; Constants stay in ROM, in the module's own section.
; CHECK:      DATA_NC SECTION DATA WORD PUBLIC 'CNEARROM'
; CHECK:      _c:
; CHECK-NEXT: DW 7

; CHECK-NOT:  DD
