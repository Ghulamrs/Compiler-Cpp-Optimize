// The full-scale audit of 2026-12-16, C3 (w3\kw\reg.c, e_*.cpp): a C name that is a C6747 register's (a4, B3, b15, A0)
// was taken as the register - B3(41) gave 41 - in extern "C" functions and namespace-scope objects, whose names are
// not mangled. cpp11 2.4 and asm6x 1.9 write such a name as TI does, ||a4||.
#include <stdio.h>
extern "C" int B3(int x) { return x + 1; }
int a4 = 5; int b15 = 7; static int A0 = 3;
extern "C" { int b9 = 2; }
extern "C" int a10(int x) { return x * 2 + a4 + b15 + A0 + b9 - 2; }
int main() { printf("%d %d\n", B3(41), a10(1)); return 0; }
