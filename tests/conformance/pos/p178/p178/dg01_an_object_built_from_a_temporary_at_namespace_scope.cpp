// [dcl.ambig.res]/1: a declaration that can be a function's is one - and `K g(K(42));` cannot be: `K(42)` is
// no parameter, so g is an object, built from a temporary. At namespace scope, as static, as const, and inside
// a function; beside the declarations that are functions.
#include <cstdio>

struct K {
    int v;
    K(int a) : v(a) {}
    K(const char *s) : v(s[0]) {}
    K(bool b) : v(b ? 1 : 0) {}
};
struct Pair { K a, b; Pair(K x, K y) : a(x), b(y) {} };

K g1(K(42));
static K g2(K(43));
const K g3(K("A"));
K g4(K(true));
Pair g5(K(1), K(2));
K f1(K());          // a function taking a pointer to a function returning K
K f2(K(x));         // a function taking a K named x
int n1(int(7));

int main() {
    K l1(K(44));
    static K l2(K(45));
    const K l3(K(nullptr == nullptr));
    std::printf("%d %d %d %d\n", g1.v, g2.v, g3.v, g4.v);
    std::printf("%d %d\n", g5.a.v, g5.b.v);
    std::printf("%d %d %d %d\n", l1.v, l2.v, l3.v, n1);
    std::printf("%d %d\n", (int)sizeof(&f1) == (int)sizeof(void (*)()), (int)sizeof(&f2) == (int)sizeof(void (*)()));
    return 0;
}
