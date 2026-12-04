// [basic.scope.block]/2: a function's parameters are in scope in its exception-specification, where an
// unevaluated operand may name them - `noexcept(noexcept(x.swap(y)))`, the library's own spelling.
// [basic.def.odr]/2: what an unevaluated operand names is not used - a specialization named only there is not
// instantiated into the program, so what its body would call need not be defined.
// [basic.lookup.argdep]: the call in the operand finds the arguments' own function, declared after the template.
#include <cstdio>

namespace lib {
    template <class T> void swp(T &, T &) noexcept {}
    template <class T> void adl(T &a, T &b) noexcept(noexcept(swp(a, b))) { swp(a, b); }
    template <class T> struct Holder {
        void go(T &a, T &b) noexcept(noexcept(lib::adl(a, b))) { lib::adl(a, b); }
        int swap(int) { return 0; }                 // not what `swp` or `adl` name
        void twice(T &a, T &b) { lib::adl(a, b); lib::adl(b, a); }
    };
    int plain(int a, long b) noexcept(sizeof(a) < sizeof(b) || sizeof(a) == sizeof(b));
    int sized(char c) noexcept(sizeof(c) == 1);
    int never(char c) noexcept(sizeof(c) == 2);
    template <class T, class U> int both(T t, U u) noexcept(noexcept(t.f()) && noexcept(u.f()));
}
struct C { };
void swp(C &, C &) { std::puts("::swp"); }
namespace n {
    struct E { };
    void swp(E &, E &) { std::puts("n::swp"); }
}
struct D { };
struct Yes { void f() noexcept; };
struct No { void f(); };

// declared, never defined: named only where nothing is evaluated
struct Undefined { Undefined(Undefined &&); Undefined &operator=(Undefined &&); };
template <class T> int consume(T &t) { T u(static_cast<T &&>(t)); return 2; }

int main() {
    C c; D d; n::E e;
    lib::adl(c, c); lib::adl(d, d); lib::adl(e, e);
    std::printf("%d %d %d\n", (int)noexcept(lib::adl(c, c)), (int)noexcept(lib::adl(d, d)), (int)noexcept(lib::adl(e, e)));
    lib::Holder<C> hc; lib::Holder<D> hd; lib::Holder<n::E> he;
    hc.twice(c, c); hd.twice(d, d); he.twice(e, e);
    std::printf("%d %d %d\n", (int)noexcept(hc.go(c, c)), (int)noexcept(hd.go(d, d)), (int)noexcept(he.go(e, e)));
    std::printf("%d %d %d\n", (int)noexcept(lib::plain(1, 2L)), (int)noexcept(lib::sized('a')), (int)noexcept(lib::never('a')));
    std::printf("%d %d %d\n", (int)noexcept(lib::both(Yes(), Yes())), (int)noexcept(lib::both(Yes(), No())),
                (int)noexcept(lib::both(No(), No())));
    Undefined *u = 0;
    std::printf("%d %d\n", (int)sizeof(consume(*u)), (int)noexcept(consume(*u)));
    return 0;
}
