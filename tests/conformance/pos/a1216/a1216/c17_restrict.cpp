// The full-scale audit of 2026-12-16, C17 (w3\in1.c): `restrict` refused by both compilers. C++ has no `restrict`;
// `__restrict` is the spelling cl and TI's cl6x both take in C++, a qualifier with no meaning to a program's output.
// Known failing until WP2.3 (cpp11 2.5), which also takes TI's `restrict` and `__restrict__`.
#include <stdio.h>
static void add(short *__restrict d, const short *__restrict a, const short *__restrict b, int n)
{ for (int i = 0; i < n; i++) d[i] = (short)(a[i] + b[i]); }
int main() { short x[4] = { 1, 2, 3, 4 }, y[4] = { 10, 20, 30, 40 }, z[4]; add(z, x, y, 4);
  printf("%d %d %d %d\n", z[0], z[1], z[2], z[3]); return 0; }
