// [expr.prim.lambda]: a `[&]` capture reaches a const object as const (/16, until 1.82 it was captured as a
// non-const reference no const object binds to); a lambda written in a member function template (until 1.82 its
// operator() was read as the member template's specialization, "declares no member 'operator()'"); and a lambda
// whose parameters expand a pack of the class template around it (until 1.82 "expected a type").
#include <cstdio>

struct Box {
    int v;
    int get() const { return v; }
    int get() { return -v; }
};

int viaReference(const Box &b) {
    auto f = [&]() { return b.get(); };
    return f();
}

struct P {
    int base;
    template <typename T> int put(T v) {
        auto l = [this](T x) { return base + static_cast<int>(x); };
        auto k = []() { return 1; };
        return l(v) + k();
    }
};

template <typename... A>
struct Signal {
    int calls, total;
    Signal() : calls(0), total(0) {}
    void fire(A... a) {
        auto slot = [this](A... x) { ++calls; total += sizeof...(x); };
        slot(a...);
    }
};

int main() {
    Box b;
    b.v = 4;
    const Box &c = b;
    static const Box k = { 9 };
    int r = [&] { return c.get(); }();
    int s = [&] { return k.get(); }();
    P p;
    p.base = 10;
    Signal<int, char> sig;
    sig.fire(1, 'x');
    sig.fire(2, 'y');
    std::printf("%d %d %d %d %d %d\n", viaReference(b), r, s, p.put(3), p.put(2.5), sig.calls * 10 + sig.total);
    return 0;
}
