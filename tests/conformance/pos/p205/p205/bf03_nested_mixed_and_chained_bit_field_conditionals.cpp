#include <cstdio>
struct S { int a : 20; int b : 5; unsigned c : 3; int d; } s;
int x, y;
int main() {
  s.a = 100; s.b = -3; s.c = 5; s.d = 1;
#ifdef _MSC_VER
  // cl refuses most of these (C2106); its build does each to the arm the condition chooses
  x = 77; s.a = 78;
  int r1 = (s.b = 40);
  int n1 = s.d ? (s.c > 6 ? s.a : s.b) : s.a;
  s.b = 12; s.a = 13; y += 5;
  std::printf("%d %d %d %d %d %d %d\n", x, s.a, r1, n1, s.b, y, s.c);
  s.b = 4; s.a = s.b;
  s.a = 5; s.a = 6; int c1 = s.a;
  s.a += 1; s.a += 1;
  ++s.a; ++s.a;
  --s.b; --s.b;
  s.b = 1; s.b = 3;
#else
  (s.d ? x : s.a) = 77; (s.d - 1 ? x : s.a) = 78;         // a mixed arm: an int and a bit-field
  int r1 = ((s.d ? s.b : s.a) = 40);                      // 40 in five signed bits is 8
  int n1 = s.d ? (s.c > 6 ? s.a : s.b) : s.a;             // a nested ?: read,
  (s.d ? (s.c > 6 ? s.a : s.b) : s.a) = 12;               // and written
  (s.d > 1 ? s.b : s.c > 6 ? s.b : s.a) = 13;
  (s.d ? (s.c ? y : s.b) : s.a) += 5;
  std::printf("%d %d %d %d %d %d %d\n", x, s.a, r1, n1, s.b, y, s.c);
  (s.d ? s.a : s.b) = (s.d ? s.b : s.a) = 4;              // chains
  int c1 = ((s.d ? s.a : s.b) = 5) = 6;
  ((s.d ? s.a : s.b) += 1) += 1;
  ++(++(s.d ? s.a : s.b));
  --(--(s.d, s.b));
  (s.d ? (s.b = 1) : s.a) = 3;
#endif
  std::printf("%d %d %d\n", c1, s.a, s.b);
  return 0; }
