#include <cstdio>
struct S { int a : 4; int b : 4; int d; } s;
int main() { s.a = 3; s.b = -2; s.d = 0; const int &k = (s.d ? s.a : s.b); const int &m = (s.a = 5); const int &n = (s.d, s.a); s.a = 1; s.b = 1;
  std::printf("%d %d %d\n", k, m, n); return 0; }
