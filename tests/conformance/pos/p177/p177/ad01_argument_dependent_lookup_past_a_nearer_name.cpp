#include <cstdio>
#include <utility>
#include <algorithm>
namespace n { struct E { int v; }; void swap(E &, E &) { std::puts("n::swap"); } void swp(E &, E &) { std::puts("n::swp"); } void show(E) { std::puts("n::show"); } }
struct C { int v; }; void swap(C &, C &) { std::puts("::swap"); } void swp(C &, C &) { std::puts("::swp"); }
namespace lib {
    void swp(long &, long &) { std::puts("lib::swp(long)"); }
    void v1(n::E &e) { swp(e, e); }                                   // non-template caller, non-template lib::swp
    template <class T> void v2(T &a, T &b) { swp(a, b); }             // template caller, non-template lib::swp
    template <class T> void tswp(T &, T &) { std::puts("lib::tswp<T>"); }
    void v4(n::E &e, C &c);
}
namespace n { void tswp(E &, E &) { std::puts("n::tswp"); } }
void tswp(C &, C &) { std::puts("::tswp"); }
namespace lib {
    void v4(n::E &e, C &c) { tswp(e, e); tswp(c, c); }                // non-template caller, template lib::tswp
    template <class T> void v5(T &a, T &b) { tswp(a, b); }            // template caller, template lib::tswp, user's declared before
    template <class T> void v6(T &a, T &b) { using std::swap; swap(a, b); }
}
int main() {
    n::E e; C c; e.v = 1; c.v = 2;
    lib::v1(e); lib::v2(e, e); lib::v2(c, c); lib::v4(e, c); lib::v5(e, e); lib::v5(c, c); lib::v6(e, e); lib::v6(c, c);
    std::pair<n::E, C> p, q; p.swap(q);
    n::E ea[2], eb[2]; std::swap(ea, eb);
    std::iter_swap(&e, &e); std::iter_swap(&c, &c);
    return 0;
}
