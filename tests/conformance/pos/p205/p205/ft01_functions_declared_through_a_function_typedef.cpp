#include <stdio.h>
typedef int F(int);
F f1, f2;
static F f3;
int f1(int x) { return x + 1; }
int f2(int x) { return x * 2; }
static int f3(int x) { return x - 3; }
int g(int x) { F h1, h2; return h1(x) + h2(x); }
int h1(int x) { return x + 100; }
int h2(int x) { return x + 200; }
int main() { printf("%d %d %d %d\n", f1(1), f2(2), f3(3), g(5)); return 0; }
