// cpp11 2.0 (taken from the Linux line, 1.99): [dcl.fct]/5 - a parameter's top-level volatile, like its const, is not
// part of the function's type. 1.97 refused the member defined without it, and found the call ambiguous.
#include <cstdio>

struct X { int m(volatile int v); };
int X::m(int v) { return v * 2; }

int g(int);
int g(volatile int);                 // the same function, declared again
int g(int v) { volatile int w = v; return w + 1; }

int main()
{
    X x;
    int (X::*pm)(int) = &X::m;
    std::printf("%d %d %d\n", x.m(4), (x.*pm)(5), g(1));
    return 0;
}
