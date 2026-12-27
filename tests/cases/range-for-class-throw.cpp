// An exception out of a turn of a range-based for destroys the loop variable, once.
#include <cstdio>

static int live = 0, refuse = -1;
struct T {
    int v;
    T(int a) : v(a) { ++live; }
    T(const T &o) : v(o.v) { if (v == refuse) throw 30; ++live; }
    ~T() { --live; }
};

static int run(int stop) {
    T a[3] = {T(1), T(2), T(3)};
    int s = 0;
    try {
        for (T t : a) { T u(8); s += t.v; if (t.v == stop) throw stop; }
    } catch (int e) { std::printf("caught %d live %d ", e, live); }
    for (T t : a) try { if (t.v == stop) throw 1; s += 100; } catch (int) { s += 1000; }
    for (T t : a) { if (t.v == refuse) std::printf("never "); s += t.v; }
    return s;
}

int main() {
    int s = run(2);
    std::printf("%d live %d\n", s, live);
    s = run(9);
    std::printf("%d live %d\n", s, live);
    refuse = 3;
    try { run(9); } catch (int e) { std::printf("out %d ", e); }
    std::printf("live %d\n", live);
}
