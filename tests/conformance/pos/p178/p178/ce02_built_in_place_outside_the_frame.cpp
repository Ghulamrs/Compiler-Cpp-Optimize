// [class.copy]/31 where the object is not a local: at namespace scope, a static member, a static local, an
// element of an array, a member named in a constructor's initialiser list, the object of a new-expression;
// and a class with a virtual destructor, whose copy from a derived temporary is still a copy.
#include <cstdio>
struct K {
    static int made, copied, moved, gone;
    int v;
    K(int a) : v(a) { made++; }
    K(const K &o) : v(o.v) { copied++; }
    K(K &&o) : v(o.v) { moved++; o.v = -1; }
    ~K() { gone++; }
};
int K::made = 0; int K::copied = 0; int K::moved = 0; int K::gone = 0;
static void show(const char *what) { std::printf("%-22s made %d copied %d moved %d gone %d\n", what, K::made, K::copied, K::moved, K::gone); }
K g1 = K(40);
static K g2 = K(K(41));
const K g3(K(42));
struct H { static K s; K k; H(int a) : k(K(a)) {} };
K H::s = K(43);
K &once() { static K local = K(44); return local; }
struct V { virtual ~V() {} int a; V(int x) : a(x) {} V(const V &o) : a(o.a + 100) {} };
struct D : V { D(int x) : V(x) {} D(const D &o) : V(o.a + 1000) {} };
int main() {
    show("globals");
    std::printf("%d %d %d %d\n", g1.v, g2.v, g3.v, H::s.v);
    std::printf("%d %d\n", once().v, once().v); show("static local");
    { K a[2] = { K(1), K(2) }; std::printf("%d %d\n", a[0].v, a[1].v); } show("array of temporaries");
    { H h(5); std::printf("%d\n", h.k.v); } show("member from temporary");
    { K *p = new K(K(6)); std::printf("%d\n", p->v); delete p; } show("new from temporary");
    { V v = V(7); D d = D(8); V w = D(9); std::printf("%d %d %d\n", v.a, d.a, w.a); }
    return 0;
}
