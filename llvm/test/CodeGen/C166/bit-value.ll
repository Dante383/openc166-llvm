; RUN: llc -mtriple=c166 < %s | FileCheck %s

; A bit of a word as 0 or 1 ((x >> n) & 1, x & m ? 1 : 0, and their
; complements): MOV rd, #0 / BMOV (BMOVN) rd.0, x.n.

; CHECK-LABEL: _b3:
; CHECK:      MOV R4, #0
; CHECK-NEXT: BMOV R4.0, R12.3
; CHECK-LABEL: _bb:
; CHECK:      BMOV R4.0, R12.1
; CHECK-LABEL: _sel:
; CHECK:      MOV R4, #0
; CHECK-NEXT: BMOV R4.0, R12.6
; CHECK-LABEL: _nsel:
; CHECK:      MOV R4, #0
; CHECK-NEXT: BMOVN R4.0, R12.6
define noundef range(i16 0, 2) i16 @b3(i16 noundef %x) addrspace(3) {
entry:
  %shr = lshr i16 %x, 3
  %and = and i16 %shr, 1
  ret i16 %and
}
define noundef i16 @b3s(i16 noundef %x, i16 noundef %y) addrspace(3) {
entry:
  %shr = lshr i16 %x, 3
  %and = and i16 %shr, 1
  %add = add i16 %and, %y
  ret i16 %add
}
define noundef range(i8 0, 2) i8 @bb(i8 noundef zeroext %x) addrspace(3) {
entry:
  %0 = lshr i8 %x, 1
  %.lobit = and i8 %0, 1
  ret i8 %.lobit
}
define noundef range(i16 0, 2) i16 @sel(i16 noundef %x) addrspace(3) {
entry:
  %and = lshr i16 %x, 6
  %and.lobit = and i16 %and, 1
  ret i16 %and.lobit
}
define range(i16 0, 2) i16 @nsel(i16 noundef %x) addrspace(3) {
entry:
  %and = lshr i16 %x, 6
  %and.lobit = and i16 %and, 1
  %cond = xor i16 %and.lobit, 1
  ret i16 %cond
}
