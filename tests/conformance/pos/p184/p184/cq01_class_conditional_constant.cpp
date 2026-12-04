// [expr.const]/2: a `?:` whose arms are class values is a constant expression where the arm it chooses is one.
// Until 1.84 `static_assert(pw(5).r == 32, "")` over `n == 0 ? P(1) : P(pw(n - 1).r * 2)` was refused, though the
// program ran (the user trial of Setup 1.10.5).
#include <cstdio>

struct P { int r; constexpr P(int v) : r(v) {} };
constexpr P pw(int n) { return n == 0 ? P(1) : P(pw(n - 1).r * 2); }
static_assert(pw(5).r == 32, "");

struct Q { int a, b; constexpr Q(int x, int y) : a(x), b(y) {} };
constexpr Q mk(int n) { return n > 2 ? Q(n, n * n) : Q(-n, 0); }
static_assert(mk(3).b == 9 && mk(1).a == -1, "");
constexpr int bound = mk(4).a;
int table[bound];

constexpr P pick(bool b) { return b ? P(3) : P(4); }
static_assert(pick(true).r == 3 && pick(false).r == 4, "");

int main() {
    std::printf("%d %d %d %d\n", pw(5).r, mk(3).b, static_cast<int>(sizeof table / sizeof table[0]), pick(false).r);
    return 0;
}
