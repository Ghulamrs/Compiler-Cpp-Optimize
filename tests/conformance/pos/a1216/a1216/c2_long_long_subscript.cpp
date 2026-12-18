// The full-scale audit of 2026-12-16, C2 (w3\ll2.c): c90 on the C6747 stored a long long or double element with the
// high word of the subscript's own 64-bit or double arithmetic (mended in c90 1.19). cpp11 was right; kept here as its guard.
#include <stdio.h>
long long a[8]; double da[8]; double gd = 1e19; unsigned long long gu = 0xfffffffffffffff0ULL; long long gl = 0x1234567800000001LL; int gi = 3;
struct S { long long l; double d; } s[4], *ps = s;
static void show(const char *n, long long v) { printf("%s %08x%08x\n", n, (unsigned)(v >> 32), (unsigned)v); }
static int idx(void) { double t = gd * 2.0; return t > 1.0 ? 1 : 0; }
static int idl(void) { long long t = gl * 3; return t != 0 ? 2 : 0; }
int main(void) { long long x = 5, *p = a;
  a[gu > 5 ? 1 : 0] = 7; show("A", a[1]);
  a[gl > 5 ? 2 : 0] = -7; show("B", a[2]);
  a[(int)(gl >> 60)] = 9; show("C", a[1]);
  da[gd > 1.0 ? 1 : 0] = 2.5; printf("D %g\n", da[1]);
  da[gl > 5 ? 2 : 0] = 1.0 / 3; printf("E %.15g\n", da[2]);
  a[idx()] = 11; show("F", a[1]);
  a[idl()] = gl; show("G", a[2]);
  a[gd > 1.0 ? 3 : 0] = gl + 1; show("H", a[3]);
  a[gd > 1.0 ? 3 : 0] += 5; show("I", a[3]);
  s[gd > 1.0 ? 1 : 0].l = 13; show("J", s[1].l);
  s[gd > 1.0 ? 2 : 0].d = 0.1; printf("K %.15g\n", s[2].d);
  *(p + (gd > 1.0 ? 4 : 0)) = 15; show("L", a[4]);
  *(gd > 1.0 ? &a[5] : &a[0]) = 17; show("M", a[5]);
  ps[gl > 5 ? 3 : 0].l = gi; show("N", s[3].l);
  x = gd > 1.0 ? 19 : 0; show("O", x);
  a[6] = (gd > 1.0) + gl; show("P", a[6]);
  a[gi + (gd > 2.0)] = gi; show("Q", a[4]);
  return 0; }
