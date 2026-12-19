// A function the name finds hides a namespace's template that is not reachable there:
// Compiler++'s `negate` in an unnamed namespace beside the std::negate <functional>
// declares, and n::plus beside std::plus. std::negate stays reachable qualified.
#include <algorithm>
#include <functional>
#include <cstdio>

namespace {
int negate(int v) { return -v; }
}

namespace n {
int plus(int a) { return a + 100; }
int use() { return plus(1); }
}

int main() {
    int a = negate(5);
    std::negate<int> neg;
    int b = neg(7);
    std::printf("%d %d %d\n", a, b, n::use());
    return 0;
}
