// The full-scale audit of 2026-12-16, C1 (w3\red\H.c): at -O2 on the C6747 cpp11 2.3 renamed the address of
// `STW ..., *B10++(4)` to the copy's source and dropped the copy, so the stepped pointer landed in a register the
// next `LDW *B10` did not read: a load at address 0. Mended in cpp11 2.4 (C6xSched.cpp, forwardMoves).
#include <stdio.h>
int g6 = 7; int ar0[8] = { 1, 2, 3, 4, 5, 6, 7, 8 }; short ar2[8] = { -127, -1, 23474, 0, 256, 1, 5, 2 };
int fn0(unsigned p0) {
    int i0 = 0, k = 100 / g6;
    do { int *p = &ar0[1]; *p = ar2[p0 & 7]; p++; *p = *p ^ 1; } while (++i0 < 6);
  return 5 + k; }
int main(void) { printf("%d %d %d\n", fn0(1), ar0[1], ar0[2]); return 0; }
