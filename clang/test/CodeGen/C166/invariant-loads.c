// RUN: %clang_cc1 -triple c166 -Os -S -o - %s | FileCheck %s
// A word at a fixed address read in a loop that stores bytes into an array
// at another fixed address: read once, before the loop, since the stores'
// addresses (C3A2H..C3AFH) never reach it.

#define CTR ((unsigned char *)0xC3A2U)
#define BASE (*(unsigned *)0xF890U)

// CHECK-LABEL: _copy:
// CHECK:       0F890H
// CHECK:       ?LBB0_
// CHECK-NOT:   0F890H
// CHECK:       RET
void copy(void) {
  for (unsigned i = 0; i < 14; i++)
    CTR[i] = *(unsigned char *)(BASE + i);
}

// A store that may reach it: read in every step.
// CHECK-LABEL: _overlap:
// CHECK:       ?LBB1_
// CHECK:       0F890H
// CHECK:       RET
void overlap(unsigned n) {
  for (unsigned i = 0; i < n; i++)
    CTR[i] = *(unsigned char *)(BASE + i);
}
