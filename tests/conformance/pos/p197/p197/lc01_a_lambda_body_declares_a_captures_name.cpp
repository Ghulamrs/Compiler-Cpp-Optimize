// cpp11 2.0 (from the Linux line, 1.91): [expr.prim.lambda]/14 - a by-copy capture is a member of the closure, not a
// parameter, so the body may declare a local of its name. 1.97 refused it as a parameter declared again.
#include <cstdio>

int main()
{
    int x = 3, y = 4;
    auto f = [x](int a) { int x = a * 2; return x; };
    auto g = [=]() { int y = 10; return y + x; };
    std::printf("%d %d %d\n", f(5), g(), x + y);
    return 0;
}
