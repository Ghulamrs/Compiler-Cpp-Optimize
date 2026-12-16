// cpp11 2.2 (Fable 5.2's review of 2026-12-15): a C-style or functional cast from a base pointer or reference to a
// derived one is static_cast's downcast ([expr.cast]/4, [expr.type.conv]/1, [expr.static.cast]/2 and /11) - it walks
// back by the base's offset. 2.1 left B's subobject address unchanged. The expected output is cl's.
#include <cstdio>
struct A { int a; };
struct B { int b; };
struct D : A, B { int d; };
typedef D *DP;
typedef B *BP;
static D *pd = (D *)(B *)0x1004;
static int off(const void *p, const void *q) { return (int)((const char *)p - (const char *)q); }
int main() {
    D d; d.a = 1; d.b = 2; d.d = 3;
    B *b = &d;
    const B *cb = &d;
    D *c1 = (D *)b;
    D *c2 = static_cast<D *>(b);
    D &r1 = (D &)*b;
    D *c3 = DP(b);
    D *c4 = (D *)cb;
    BP u = BP(&d);
    B *nb = 0;
    D *nd = (D *)nb;
    D *loc = (D *)(B *)0x1004;
    std::printf("%d %d %d %d %d %d | %d %d %d\n", off(c1, &d), off(c2, &d), off(&r1, &d), off(c3, &d), off(c4, &d),
                off(u, &d), c1->d, r1.d, (int)(nd == 0));
    std::printf("%lx %lx\n", (unsigned long)(unsigned long long)pd, (unsigned long)(unsigned long long)loc);
    return 0;
}
