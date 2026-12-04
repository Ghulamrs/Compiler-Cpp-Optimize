// constexpr and special members, each refused until 1.82: an aggregate with an array member returned by a constexpr
// function was not folded; a constexpr hidden friend, or a constexpr operator of a class template, returning its
// class was "declared to return 'const struct ...'"; a constexpr call through a function-pointer template argument
// did not fold; `sizeof...(I)` in a signature was "not supported yet"; and a `= default` copy assignment beside a
// user-declared move assignment dropped out of overload resolution ([dcl.fct.def.default]).
#include <cstdio>

struct T3 { int v[3]; };
constexpr T3 make() { return T3{ { 1, 4, 9 } }; }
static constexpr T3 t3 = make();
static_assert(t3.v[2] == 9, "aggregate from a function");

struct P {
    int r;
    constexpr P(int v) : r(v) {}
    friend constexpr P operator+(P a, P b) { return P(a.r + b.r); }
};
template <int F> struct Q {
    int r;
    constexpr Q(int v) : r(v) {}
    constexpr Q operator+(Q b) const { return Q(r + b.r + F); }
};
static_assert((P(1) + P(2)).r == 3, "hidden friend");
static_assert((Q<1>(1) + Q<1>(2)).r == 4, "member of a class template");

constexpr int sq(int x) { return x * x; }
template <int (*Fn)(int)> constexpr int apply(int x) { return Fn(x); }
static_assert(apply<sq>(3) == 9, "through a function pointer");

template <class T, unsigned long N> struct Table { T v[N]; };
template <unsigned long... I> struct Seq {};
template <unsigned long... I> Table<int, sizeof...(I)> squares(Seq<I...>) { return Table<int, sizeof...(I)>{ { (int)(I * I)... } }; }

struct V {
    int x;
    V() : x(0) {}
    V(const V &) = default;
    V &operator=(const V &) = default;
    V &operator=(V &&o) { x = o.x + 100; return *this; }
};

int main() {
    V a, b;
    b.x = 3;
    a = b;
    V c;
    c = V();
    Table<int, 4> s = squares(Seq<0, 1, 2, 3>());
    std::printf("%d %d %d %d\n", t3.v[1], (P(2) + P(5)).r, (Q<16>(1) + Q<16>(2)).r, apply<sq>(5));
    std::printf("%d %d %d %d\n", s.v[3], static_cast<int>(sizeof(s) / sizeof(int)), a.x, c.x);
    return 0;
}
