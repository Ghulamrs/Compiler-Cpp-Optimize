// The full-scale audit of 2026-12-16, C13 (w3\q.cpp): `typedef int F(int); F f1, f2;` - "expected ';'" at the comma.
// Known failing until WP2.3 (cpp11 2.5).
#include <stdio.h>
typedef int F(int); F f1, f2;
int f1(int x) { return x; } int f2(int x) { return x + 1; }
int main() { printf("%d %d\n", f1(4), f2(4)); return f1(0) + f2(-1); }
