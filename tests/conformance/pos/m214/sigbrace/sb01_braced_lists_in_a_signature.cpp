// [dcl.init.list] in an expression over a template's parameters in a signature: a braced list as an argument,
// empty, of several elements, of lists and of a pack's expansion - Itanium's `il ... E` - and `T{...}`, `tl <type> ... E`
// (`_Z1gI1EEDTcl1filcldtfp_5exactEEEERKT_`, `_Z2t1I1EEDtdttl1Pcldtfp_5exactEE1aERKT_`, as clang names them).
// A list that does not fit drops its template, [temp.deduct]/8. Up to cpp11 2.13 the '{' was refused by name.
#include <cstdio>
#include <vector>
struct E { int exact() const { return 4; } int two() const { return 2; } };
struct P { int a; };
struct Q { int a; int b; };
struct R { P p; int c; };
struct Z { };
struct C { int n; C(int a, int b) : n(a * 10 + b) {} };
int f(P p) { return p.a; }
int f2(Q q) { return q.a * 10 + q.b; }
int f3(R r) { return r.p.a * 10 + r.c; }
int f4(Z, int k) { return 9 + k; }
int f5(P p, Q q, int k) { return p.a * 100 + q.b * 10 + k; }
int f6(C c) { return c.n; }
int f7(std::vector<int> v) { return (int)v.size(); }
template <class T> auto g(const T &v) -> decltype(f({v.exact()})) { return f({v.exact()}); }
template <class T> auto g2(const T &v) -> decltype(f2({v.exact(), v.two()})) { return f2({v.exact(), v.two()}); }
template <class T> auto g3(const T &v) -> decltype(f3({{v.exact()}, 1})) { return f3({{v.exact()}, 1}); }
template <class T> auto g4(const T &v) -> decltype(f4({}, v.two())) { return f4({}, v.two()); }
template <class T> auto g5(const T &v) -> decltype(f5({v.exact()}, {1, v.two()}, 3)) { return f5({v.exact()}, {1, v.two()}, 3); }
template <class T> auto g6(const T &v) -> decltype(f6({v.exact(), v.two()})) { return f6({v.exact(), v.two()}); }
template <class T> auto g7(const T &v) -> decltype(f7({v.exact(), v.two(), 1})) { return f7({v.exact(), v.two(), 1}); }
template <class T> auto t1(const T &v) -> decltype(P{v.exact()}.a) { return P{v.exact()}.a; }
template <class T> auto t2(const T &v) -> decltype(T{}.exact()) { return T{}.exact() + v.two(); }
template <class T> auto t3(const T &v) -> decltype(Q{v.exact(), 2}.b + int{}) { return Q{v.exact(), 2}.b + int{}; }
template <class T> auto t5(const T &v) -> decltype(R{{v.exact()}, 1}.c) { return R{{v.exact()}, 7}.c; }
struct M {
    template <class T> auto m(const T &v) -> decltype(f({v.exact()})) { return f({v.exact()}) + 1; }
    template <class T> auto n(const T &v) -> decltype(P{v.exact()}.a);
};
template <class T> auto M::n(const T &v) -> decltype(P{v.exact()}.a) { return 8; }
template <class... A> auto pk(const A &... a) -> decltype(f2({a.exact()...})) { return f2({a.exact()...}); }
template <class T> auto t6(const T &v) -> decltype(C{v.exact(), v.two()}.n) { return C{v.exact(), v.two()}.n; }
// [temp.deduct]/8: a list that does not fit drops the template, and the other is taken
template <class T> auto h1(const T &v, int) -> decltype(f({v.exact(), v.two()})) { return 1; }
template <class T> int h1(const T &, long) { return 2; }
template <class T> auto h2(const T &v, int) -> decltype(f2({v.exact(), v.two()})) { return 1; }
template <class T> int h2(const T &, long) { return 2; }
template <class T> auto h3(const T &v, int) -> decltype(P{v.exact(), v.two()}.a) { return 1; }
template <class T> int h3(const T &, long) { return 2; }
template <class T> auto h4(const T &v, int) -> decltype(f6({v.exact()})) { return 1; }
template <class T> int h4(const T &, long) { return 2; }
template <class T> auto h5(const T &v, int) -> decltype(f({v.missing()})) { return 1; }
template <class T> int h5(const T &, long) { return 2; }
int main() {
    E e;
    std::printf("%d %d %d %d %d %d %d\n", g(e), g2(e), g3(e), g4(e), g5(e), g6(e), g7(e));
    M m;
    std::printf("%d %d %d %d %d %d %d %d\n", t1(e), t2(e), t3(e), t5(e), t6(e), m.m(e), m.n(e), pk(e, e));
    std::printf("%d %d %d %d %d\n", h1(e, 0), h2(e, 0), h3(e, 0), h4(e, 0), h5(e, 0));
    return 0;
}
