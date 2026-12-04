// [class.copy]/31: a temporary of a class that would be copied or moved into an object of that class is
// that object - a local, a by-value argument, the returned object, a temporary's own argument. The
// constructors, copies, moves and destructors are counted, and each object is built and destroyed once.
// In a loop, in nested scopes, when a later initialiser throws, and with the library's own classes.
#include <cstdio>
#include <string>
#include <vector>
#include <utility>
struct K {
    static int made, copied, moved, gone;
    int v;
    K(int a) : v(a) { made++; }
    K(const K &o) : v(o.v) { copied++; }
    K(K &&o) : v(o.v) { moved++; o.v = -1; }
    ~K() { gone++; }
};
int K::made = 0; int K::copied = 0; int K::moved = 0; int K::gone = 0;
struct Thrower { int v; Thrower(int a) : v(a) { if (a < 0) throw a; } Thrower(const Thrower &o) : v(o.v) {} ~Thrower() { std::printf("~Thrower %d\n", v); } };
static void show(const char *what) { std::printf("%-22s made %d copied %d moved %d gone %d\n", what, K::made, K::copied, K::moved, K::gone); }
int take(K k) { return k.v; }
int take2(K a, K b) { return a.v + b.v; }
K make(int a) { return K(a); }
K pick(bool first) { if (first) return K(1); return K(2); }
K g1 = K(40);
static K g2 = K(K(41));
int main() {
    show("globals");
    { K a = K(1); std::printf("%d\n", a.v); } show("K a = K(1)");
    { K a(K(2)); std::printf("%d\n", a.v); } show("K a(K(2))");
    { const K a = K(K(K(3))); std::printf("%d\n", a.v); } show("K(K(K(3)))");
    std::printf("%d\n", take(K(4))); show("take(K(4))");
    std::printf("%d\n", take2(K(5), K(6))); show("take2(K, K)");
    std::printf("%d\n", take(make(7))); show("take(make(7))");
    { K a = make(8); K b = pick(true); K c = pick(false); std::printf("%d %d %d\n", a.v, b.v, c.v); } show("from functions");
    { K a = K(9); K b = a; K c = static_cast<K &&>(a); std::printf("%d %d %d\n", a.v, b.v, c.v); } show("copy and move");
    for (int i = 0; i < 3; i++) { K a = K(10 + i); if (i == 1) continue; std::printf("%d\n", a.v); } show("in a loop");
    { K a = K(20); { K b = K(21); std::printf("%d\n", b.v); } K c = K(22); std::printf("%d %d\n", a.v, c.v); } show("scopes");

    try { Thrower t = Thrower(1); Thrower u = Thrower(-2); std::puts("not here"); } catch (int e) { std::printf("caught %d\n", e); }
    try { Thrower t = Thrower(3); take(K(50)); throw 4; } catch (int e) { std::printf("caught %d\n", e); } show("after throws");
    { std::string s = std::string("abc"); std::string t = std::string(s + "d"); std::vector<int> v = std::vector<int>(3, 7); std::pair<int, std::string> p = std::pair<int, std::string>(1, "x");
      std::printf("%s %s %d %s\n", s.c_str(), t.c_str(), (int)v.size(), p.second.c_str()); }
    return 0;
}
