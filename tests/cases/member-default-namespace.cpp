// A member's default value is read in its class's scope and namespace, wherever the object is built.
#include <cstdio>
#include <vector>

const int n = 1;
struct G { int v = n; };
namespace s {
const int n = 20;
struct I { enum O { A, B }; };
inline int twice(int a) { return a * 2; }
struct M { I::O o = I::B; int v = n + twice(1); };
namespace deep { const int k = 7; struct D { int a = k + n; struct In { int b = k; } in; }; }
template <class T> struct Q { T t = T(n); M m; int size = sizeof(T); };
template <class T, int N> struct R { int size = sizeof(T) * N; T last = T(N); };
template <class T, int N> struct R<T *, N> { int size = N; T last = T(N + n); };
template <class... Ts> struct S { int count = sizeof...(Ts); };
int own() { std::vector<M> m(2); return m[1].o * 100 + m[1].v; }
int local() { struct L { int a = n; }; std::vector<L> l(2); return l[1].a; }
}
template <class T> struct Wrap { T held; int w; Wrap() : w(3) {} };
namespace other {
const int n = 500, k = 600;
struct U { s::M m; s::deep::D d; };
template <class T> int through() { s::Q<char> q; T w = T(); return q.size * 10 + (q.t == 20) + (w == 0); }
int all() { U u; std::vector<s::deep::D> d(1); Wrap<s::M> w; G g; return u.m.v + u.d.a + d[0].in.b + w.held.v + g.v; }
}
int main() {
    s::M m;
    s::Q<double> q;
    std::vector<G> g(1);
    std::printf("%d %d %d\n", m.v, s::own(), other::all());
    std::printf("%d %d %d\n", static_cast<int>(q.t), q.size, other::through<int>());
    std::vector<s::R<short, 3> > r(1);
    s::R<char *, 4> rp;
    std::vector<s::S<int, char, long> > c(1);
    std::printf("%d %d %d %d %d\n", r[0].size, r[0].last, rp.size, static_cast<int>(rp.last), c[0].count);
    std::printf("%d %d\n", s::local(), g[0].v);
}
