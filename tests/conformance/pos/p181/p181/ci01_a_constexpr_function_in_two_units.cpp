// [dcl.constexpr]/2: a constexpr function is implicitly inline, so a header may define it and every unit that
// includes the header may hold the definition ([basic.def.odr]/3). The other unit is
// ci01_a_constexpr_function_in_two_units.part.cpp, and the definitions below are the "header" both write. Until 1.81
// each unit emitted sq and the constexpr constructor as ordinary public functions, and the link said "already
// defined".
#include <cstdio>

constexpr int sq(int x) { return x * x; }
constexpr long cube(long x) { return x * sq((int)x); }
struct Pt { int x, y; constexpr Pt(int a, int b) : x(a), y(b) {} constexpr int sum() const { return x + y; } };
static_assert(sq(4) == 16 && Pt(2, 3).sum() == 5, "constant");

int partSum(int k);

int main() {
    volatile int k = 3;
    Pt p(k, k + 1);
    std::printf("%d %ld %d %d\n", sq(k), cube(k), p.sum(), partSum(k));
    return sq(k) + partSum(k) == 9 + (9 + 10 + 27) ? 0 : 1;
}
