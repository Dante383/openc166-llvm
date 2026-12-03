; RUN: opt -mtriple=c166 -passes=gvn -aa-pipeline=c166-aa,basic-aa -S < %s | FileCheck %s --check-prefix=IR
; Words at constant near addresses whose page offsets differ do not alias
; (C166AA): the NVM base at 0F890H is read once, not again after each store
; to 0F694H, 0F696H.

; IR-LABEL: @copy(
; IR:     load i16, ptr inttoptr (i16 -1904 to ptr)
; IR-NOT: load i16, ptr inttoptr (i16 -1904 to ptr)
; IR:     ret void
define void @copy() {
  %o1 = load i16, ptr inttoptr (i16 -1904 to ptr), align 2
  %a1 = add i16 %o1, 1458
  %p1 = inttoptr i16 %a1 to ptr
  %v1 = load i16, ptr %p1, align 2
  store i16 %v1, ptr inttoptr (i16 -2412 to ptr), align 2
  %o2 = load i16, ptr inttoptr (i16 -1904 to ptr), align 2
  %a2 = add i16 %o2, 1460
  %p2 = inttoptr i16 %a2 to ptr
  %v2 = load i16, ptr %p2, align 2
  store i16 %v2, ptr inttoptr (i16 -2410 to ptr), align 2
  ret void
}

; The same offset in the page through another DPP (0790H and 0C790H): may
; be the same word.
; IR-LABEL: @other_dpp(
; IR: load i16, ptr inttoptr (i16 1936 to ptr)
; IR: store
; IR: load i16, ptr inttoptr (i16 1936 to ptr)
define i16 @other_dpp() {
  %a = load i16, ptr inttoptr (i16 1936 to ptr), align 2
  store i16 1, ptr inttoptr (i16 -14448 to ptr), align 2
  %b = load i16, ptr inttoptr (i16 1936 to ptr), align 2
  %r = add i16 %a, %b
  ret i16 %r
}

; Overlapping: a byte inside the word.
; IR-LABEL: @overlap(
; IR: store i8
; IR: load i16, ptr inttoptr (i16 -1904 to ptr)
define i16 @overlap() {
  %a = load i16, ptr inttoptr (i16 -1904 to ptr), align 2
  store i8 1, ptr inttoptr (i16 -1903 to ptr), align 1
  %b = load i16, ptr inttoptr (i16 -1904 to ptr), align 2
  %r = add i16 %a, %b
  ret i16 %r
}
