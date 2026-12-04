// The second unit of ci01_a_constexpr_function_in_two_units.cpp: the same "header" definitions, used here too.
constexpr int sq(int x) { return x * x; }
constexpr long cube(long x) { return x * sq((int)x); }
struct Pt { int x, y; constexpr Pt(int a, int b) : x(a), y(b) {} constexpr int sum() const { return x + y; } };

int partSum(int k) {
    Pt p(k, k + 4);
    return sq(k) + p.sum() + (int)cube(k);
}
