// [class.friend]/6-7 and [basic.lookup.unqual]/9: a friend function defined inside its class is in the class's
// lexical scope - its body finds the class's static members by their bare names, declared before it or after - and
// [temp.friend]: a friend function template may be defined there too, a class template's parameters bound as its
// specialization has them. Until 1.82 the static members were "not declared - a prototype must come first", and the
// friend template was "not supported yet".
#include <cstdio>

struct Q {
    int v;
    static int clamp(int x) { return x > 100 ? 100 : x; }
    friend int sum(Q a, Q b) { return clamp(a.v + b.v); }
    friend int twice(Q a) { return helper(a.v); }
    static int helper(int x) { return 2 * x; }
};

template <int P>
struct Mod {
    int v;
    explicit Mod(int x) : v(((x % P) + P) % P) {}
    static int norm(int x) { return ((x % P) + P) % P; }
    friend Mod operator+(Mod a, Mod b) { return Mod(norm(a.v + b.v)); }
    template <class T> friend Mod operator*(Mod a, T k) { return Mod(norm(a.v * static_cast<int>(k))); }
    template <int R = P> friend int order(Mod) { return R; }
};

struct S {
    int n;
    template <class T> friend T scaled(const S &s, T k) { return static_cast<T>(s.n) * k; }
};

int main() {
    Q a, b;
    a.v = 70;
    b.v = 50;
    Mod<7> m(3), n(6);
    Mod<5> p(4);
    S s;
    s.n = 3;
    std::printf("%d %d\n", sum(a, b), twice(a));
    std::printf("%d %d %d %d\n", (m + n).v, (m * 4).v, (p * 2L).v, (p + p).v);
    std::printf("%d %d %g %d\n", order(m), order(p), scaled(s, 1.5), scaled(s, 2));
    return 0;
}
