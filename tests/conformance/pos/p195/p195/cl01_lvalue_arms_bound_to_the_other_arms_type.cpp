// [expr.cond]/3 and /4: an lvalue arm that binds directly to a reference to the other arm's type - the same type with
// less cv, or a class derived from the other's - makes the ?: an lvalue of that type, and no copy is made. cpp11 1.94
// copied a class arm of less cv (a reference to the ?: then held a destroyed temporary: cppparse's back end, built by
// cpp11, wrote names from freed storage) and refused a derived arm against its base.
#include <cstdio>
struct S { int v; S() : v(1) {} S(const S& o) : v(o.v) { std::printf("  copy made\n"); } ~S() { v = -1; } };
struct B { int b; B() : b(7) {} B(const B& o) : b(o.b) { std::printf("  copy of B made\n"); } };
struct Pad { int p[3]; };
struct D : Pad, B { int d; D() : d(8) {} };
static const char *who(const void *p, const void *x, const void *y) { return p == x ? "first" : p == y ? "second" : "ANOTHER"; }
int main() {
    S s; const S cs; volatile int vi = 3; int i = 4; const int ci = 5;
    for (int k = 0; k < 2; k++) {
        bool c = k == 1;
        const S &r1 = c ? s : cs;            std::printf("S : const S        -> %s\n", who(&r1, &s, &cs));
        const S &r2 = c ? cs : s;            std::printf("const S : S        -> %s\n", who(&r2, &cs, &s));
        (c ? s : s).v += 0;                  // one type: an lvalue that can be assigned
        const int &r3 = c ? i : ci;          std::printf("int : const int    -> %s\n", who(&r3, &i, &ci));
        volatile int &r4 = c ? i : vi;       std::printf("int : volatile int -> %s\n", who((const void *)&r4, &i, (const void *)&vi));
        D d; B b;
        B &r5 = c ? d : b;                   std::printf("D : B              -> %s, b %d\n", who(&r5, static_cast<B *>(&d), &b), r5.b);
        const B &r6 = c ? static_cast<const B &>(b) : static_cast<const D &>(d); std::printf("B : const D        -> %s, b %d\n", who(&r6, &b, static_cast<B *>(&d)), r6.b);
        S t = c ? s : cs;                    std::printf("by value: v %d\n", t.v);
    }
    return 0;
}
