#include <cstdio>
struct S { int a : 20; int b : 5; unsigned c : 3; int d; } s;
struct T { unsigned u : 3; } t, *pt = &t;
int main() {
  s.a = 100; s.b = -3; s.c = 5; s.d = 1;
  int x = s.d ? s.a : s.b;
  int y = (s.d ? s.a : s.a) + 1;
  int w = s.d ? s.a : s.d;
  (s.d ? s.a : s.b) = 7;
  (s.d - 1 ? s.a : s.b) += 4;
  int z = (s.a, s.b);
  (s.d, s.a) = 11;
  (s.d, s.c) += 6;
  (s.a = 3) = 9;
  ++(++s.b);
  (s.c += 1) += 1;
#ifdef _MSC_VER
  int p1 = s.d ? s.a++ : s.b++;
  int p2 = s.d ? ++s.a : ++s.b;
#else
  int p1 = (s.d ? s.a : s.b)++;
  int p2 = ++(s.d ? s.a : s.b);
#endif
  int p3 = t.u++; t.u++; t.u++; t.u++; t.u++; t.u++; t.u++;
  int p4 = pt->u--;
  unsigned m = (s.d ? s.c : s.c) = 13;
  std::printf("%d %d %d %d %d %d %d %d\n", x, y, w, z, s.a, s.b, s.c, s.d);
  std::printf("%d %d %d %d %u %u\n", p1, p2, p3, p4, t.u, m);
  return 0; }
