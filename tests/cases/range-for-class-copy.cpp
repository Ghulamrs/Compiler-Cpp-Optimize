// The loop variable of a range-based for is an object of its own each turn: copied by its constructor and
// destroyed at the end of the turn, however the turn ends - [stmt.ranged]/1.
#include <cstdio>
#include <vector>

static int live = 0, copies = 0, destroyed = 0;
struct T {
    int v;
    T(int a) : v(a) { ++live; }
    T(const T &o) : v(o.v) { ++live; ++copies; }
    ~T() { --live; v = -1; }
};
struct OnlyDtor { int v; ~OnlyDtor() { v = -1; ++destroyed; } };
struct OnlyCopy { int v; OnlyCopy(int a) : v(a) {} OnlyCopy(const OnlyCopy &o) : v(o.v + 100) {} };
struct FromT {
    int w;
    FromT(const T &t) : w(t.v * 2) { ++live; }
    FromT(const FromT &o) : w(o.w) { ++live; }
    ~FromT() { --live; }
};
struct Out { int v; operator T() const { return T(v + 7); } };
struct Base { int b; Base(int a) : b(a) {} Base(const Base &o) : b(o.b) {} };
struct Derived : Base { int d; Derived(int a) : Base(a), d(a + 1) {} };
struct Holder { std::vector<int> a; };
struct Plain { int a, b; };

struct Walk {          // an iterator whose * gives a T by value
    int at;
    bool operator!=(const Walk &o) const { return at != o.at; }
    Walk &operator++() { ++at; return *this; }
    T operator*() const { return T(at * 10); }
};
struct Range { Walk begin() const { return Walk{1}; } Walk end() const { return Walk{4}; } };

static int leaves(const std::vector<T> &v, int at) {
    for (T t : v) if (t.v == at) return t.v + live;
    return -1;
}
template <class C> static int sum(const C &c) { int s = 0; for (auto x : c) s += x.v; return s; }

static void body() {
    T a[3] = {T(1), T(2), T(3)};
    copies = 0;
    for (T t : a) { std::printf("%d/%d ", t.v, live); t.v = 50; }
    std::printf("| %d %d copies %d live %d\n", a[0].v, a[2].v, copies, live);

    std::vector<T> v(a, a + 3);
    int s = 0;
    for (const auto t : v) { if (t.v == 2) continue; s += t.v; }
    std::printf("continue %d live %d\n", s, live);
    for (T t : v) { T u(9); if (t.v == 2) break; s += u.v; }
    std::printf("break %d live %d\n", s, live);
    std::printf("return %d", leaves(v, 2));
    std::printf(" live %d\n", live);
    for (T t : v) { if (t.v == 2) goto out; s += t.v; }
out:
    std::printf("goto %d live %d\n", s, live);
    for (T t : a) for (T u : v) s += t.v * u.v;
    std::printf("nested %d live %d\n", s, live);
    s = sum(v);
    std::printf("template %d live %d\n", s, live);

    for (FromT f : a) std::printf("%d ", f.w);
    std::printf("converted live %d\n", live);
    Out o[2] = {{1}, {2}};
    for (T t : o) std::printf("%d ", t.v);
    std::printf("by conversion live %d\n", live);
    Derived d[2] = {Derived(5), Derived(6)};
    for (Base b : d) std::printf("%d ", b.b);
    OnlyCopy c[2] = {OnlyCopy(1), OnlyCopy(2)};
    for (OnlyCopy x : c) std::printf("%d ", x.v);
    std::printf("\n");
    {
        OnlyDtor y[2];
        y[0].v = 3;
        y[1].v = 4;
        destroyed = 0;
        for (OnlyDtor x : y) std::printf("%d ", x.v);
        std::printf("destroyed %d\n", destroyed);
    }
    for (T t : Range()) std::printf("%d ", t.v);
    std::printf("by value live %d\n", live);
    for (T t : {T(4), T(5)}) std::printf("%d ", t.v);
    std::printf("list live %d\n", live);

    std::vector<Holder> h(2);
    h[0].a.push_back(5);
    h[1].a.push_back(6);
    for (Holder x : h) { x.a[0] = 9; x = Holder(); }
    std::printf("%d %d\n", h[0].a[0], h[1].a[0]);
    Plain p[2] = {{1, 2}, {3, 4}};
    for (Plain x : p) { x.a += x.b; std::printf("%d ", x.a); }
    std::printf("%d\n", p[0].a);
}

int main() {
    body();
    std::printf("left %d\n", live);
}
