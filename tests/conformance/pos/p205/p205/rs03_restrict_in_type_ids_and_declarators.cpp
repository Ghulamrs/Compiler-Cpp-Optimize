#include <cstdio>
#ifdef _MSC_VER
#define restrict __restrict
#endif
template <class T> struct X { T t; };
template <class A, class B> struct Y { A a; B b; };
using RA = int *restrict;
typedef int *restrict RP;
static int twice(int a) { return a * 2; }
static int call(int (*fp)(int), int a) { return fp(a); }    // not restrict: TI refuses it on a pointer to a function
static int *restrict same(int *restrict p) { return p; }
static int *restrict (*pick(void))(int *restrict) { return same; }
static auto tail(int *p) -> int *restrict { return p; }
int main() {
    int v = 3; void *vp = &v;
    int k = *(int *restrict)vp + *static_cast<int *restrict>(vp) + *reinterpret_cast<int *restrict>(vp) +
            (int)sizeof(int *restrict) - (int)sizeof(int *);
    X<int *__restrict> a; X<int *restrict> b; Y<int *restrict, int *restrict const *> y;
    a.t = &v; b.t = &v; y.a = &v; y.b = &b.t;
    int *restrict *n = new int *restrict[2]; n[0] = &v;
    RA ra = &v; RP rp = &v;
    auto f = [](int *restrict q) -> int *restrict { return q; };
    std::printf("rs03 %d %d %d %d %d %d\n", k, *a.t + *b.t + *y.a + **y.b, *n[0], *ra + *rp,
                *f(&v) + *tail(&v) + *pick()(&v), call(twice, 4));
    delete[] n;
    return 0;
}
