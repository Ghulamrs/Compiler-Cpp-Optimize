// [expr.new]/17 with [dcl.init]/8: what an initialiser of a new array leaves out is zeroed, and then its
// constructor runs - over storage that comes with something else in it.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

#include <string>
#include <vector>
void *operator new(std::size_t n) { void *p = std::malloc(n); std::memset(p, 0x55, n); return p; }
void *operator new[](std::size_t n) { void *p = std::malloc(n); std::memset(p, 0x55, n); return p; }
void operator delete(void *p) noexcept { std::free(p); }
void operator delete[](void *p) noexcept { std::free(p); }
struct In { std::string s; int n; };
struct D { int n; int m = 3; };
struct W { std::string s; int n; W() {} };
struct P { int a, b; };
template <int N> void dirty() { volatile char c[N]; for (int i = 0; i < N; i++) c[i] = 0x55; }
int main() {
    int n = 3;
    In *a = new In[3]{{"x", 1}}, *b = new In[n]{{"x", 1}}, *c = new In[3](), *d = new In(), *e = new In{}, *f = new In[n]();
    P *p = new P[3]{{1, 2}}, *q = new P[n]{{1, 2}};
    D *g = new D[2](), *h = new D();
    std::printf("%d %d %d %d %d %d %d\n", a[2].n, b[2].n, c[1].n, d->n, e->n, f[2].n, a[1].n);
    std::printf("%d %d %d %d %d %d\n", p[2].b, q[2].a, g[1].n, g[1].m, h->n, h->m);
    W *w1 = new W[2]();
    std::printf("%d\n", w1[1].n == 0x55555555);
    std::vector<In> v(3);
    std::printf("%d\n", v[2].n);
    dirty<4000>();
    In l[3] = {{"x", 1}}, m = {}, o = In();
    struct { In i; int k; } w = {{"y"}}, z[2] = {{{"y", 1}, 2}};
    std::printf("%d %d %d %d %d %d %d\n", l[2].n, m.n, o.n, w.i.n, w.k, z[1].i.n, z[1].k);
}
