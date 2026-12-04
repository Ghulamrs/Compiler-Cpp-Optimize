// [except.spec]/1: the constant expression of a noexcept-specification is read with the template's arguments
// bound - a pack's too, and a non-type parameter's. [expr.prim.lambda]/5: a lambda's exception-specification is
// its call operator's.
#include <cstdio>
#include <tuple>
#include <utility>
struct Quiet { void go() noexcept; };
struct Loud { void go(); };
template <class... T> void all(T &... t) noexcept(sizeof...(T) < 3);
template <class H, class... T> void first(H &h, T &...) noexcept(noexcept(h.go()));
template <class... T> int count(const T &...) noexcept { return (int)sizeof...(T); }
template <class T, int N> void sized(T (&)[N]) noexcept(N < 4);
template <int N> void by() noexcept(N > 0);
struct Thrower { Thrower(Thrower &&); Thrower &operator=(Thrower &&); };
int main() {
    auto quiet = []() noexcept { return 1; };
    auto loud = [](int v) { if (v < 0) throw v; return v; };
    auto mut = [quiet]() mutable noexcept { return quiet() + 1; };
    auto never = []() throw() { return 3; };
    std::printf("%d %d %d %d | %d %d %d\n", (int)noexcept(quiet()), (int)noexcept(loud(1)), (int)noexcept(mut()), (int)noexcept(never()), quiet(), mut(), never());
    Quiet q; Loud l; int i = 0; int a3[3], a5[5];
    std::tuple<int, double> t; std::tuple<Thrower, int> *tt = 0;
    std::printf("%d %d %d\n", (int)noexcept(all(i, i)), (int)noexcept(all(i, i, i)), (int)noexcept(all()));
    std::printf("%d %d %d\n", (int)noexcept(first(q, i, l)), (int)noexcept(first(l, q)), (int)noexcept(count(1, 2, 3)));
    std::printf("%d %d %d %d\n", (int)noexcept(sized(a3)), (int)noexcept(sized(a5)), (int)noexcept(by<1>()), (int)noexcept(by<0>()));
    std::printf("%d %d %d\n", (int)noexcept(std::swap(t, t)), (int)noexcept(std::swap(*tt, *tt)), (int)noexcept(t.swap(t)));
    return 0;
}
