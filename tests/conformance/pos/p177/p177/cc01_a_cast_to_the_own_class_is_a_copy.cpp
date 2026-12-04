// [expr.static.cast]/4: `static_cast<T>(e)` is `T t(e);` - a cast of an object to its own class, or to a base
// of it, makes a temporary by the copy constructor; what is done to the temporary is not done to the object.
#include <cstdio>

struct K {
    int v;
    K(int a) : v(a) {}
    K(const K &o) : v(o.v + 100) { std::puts("copy K"); }
    ~K() { std::printf("~K %d\n", v); }
    void set(int a) { v = a; }
    int get() const { return v; }
};
struct B {
    int b;
    B() : b(1) {}
    B(const B &o) : b(o.b + 10) { std::puts("copy B"); }
    int get() const { return b; }
};
struct D : B { int d; D() : d(2) {} };
struct P { int p; int get() const { return p; } };
struct Q : P { int q; };

int main() {
    K k(1);
    std::puts("a"); std::printf("%d\n", static_cast<K>(k).v);
    std::puts("b"); std::printf("%d\n", ((K)k).v);
    std::puts("c"); static_cast<K>(k).set(7);
    std::printf("%d\n", k.v);
    std::puts("d"); ((K)k).set(8);
    std::printf("%d\n", k.v);
    std::puts("e"); const K &r = static_cast<K>(k);
    std::printf("%d %d\n", r.v, k.v);
    std::puts("f"); std::printf("%d\n", static_cast<const K>(k).get());

    D d; Q q; q.p = 5; q.q = 6;
    std::puts("g"); std::printf("%d\n", static_cast<B>(d).b);
    std::puts("h"); std::printf("%d\n", ((B)d).b);
    std::puts("i"); std::printf("%d\n", static_cast<B>(d).get());
    std::puts("j"); std::printf("%d %d\n", static_cast<P>(q).p, ((P)q).get());
    std::printf("%d\n", d.b);
    std::puts("end");
    return 0;
}
