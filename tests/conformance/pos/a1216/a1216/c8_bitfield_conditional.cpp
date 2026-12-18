// The full-scale audit of 2026-12-16, C8 (w3\bf1.cpp): `c ? s.a : s.b` and `(s.d, s.a)` with bit-field arms - "codegen: 'a' is a
// bit-field and has no address", with no file or line. Known failing until WP2.3 (cpp11 2.5).
#include <cstdio>
struct S { int a : 20; int b : 5; unsigned c : 3; int d; } s;
int main() { s.a = 100; s.b = -3; s.c = 5; s.d = 1;
  int x = s.d ? s.a : s.b;
  int y = (s.d ? s.a : s.a) + 1;
  (s.d ? s.a : s.b) = 7;
  int z = (s.a, s.b);
  (s.d, s.a) = 11;
  std::printf("%d %d %d %d %d %d %d\n", x, y, z, s.a, s.b, s.c, s.d); return 0; }
