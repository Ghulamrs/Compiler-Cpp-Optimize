// A virtual call's result is a class prvalue like any call's ([expr.call]/10): the variable it initialises, the
// reference it binds and the parameter it is passed to are that object. Until 1.81 a virtual call - lowered as
// (the object's address saved, the call) - was not seen as a call: its result's bytes were copied into another
// temporary, the variable was moved from the copy, and the result was destroyed under the copy.
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

static int made = 0, gone = 0;
struct H {
    int *p;
    explicit H(int v) : p(new int(v)) { made++; }
    H(const H &o) : p(new int(*o.p)) { made++; }
    H(H &&o) : p(o.p) { o.p = 0; made++; }
    H &operator=(H &&o) { int *q = p; p = o.p; o.p = q; return *this; }
    ~H() { if (p) *p = -1; delete p; gone++; }
    int get() const { return p ? *p : -2; }
};

struct Shape {
    virtual ~Shape() {}
    virtual std::string name() const { return "a shape whose name is longer than the small buffer"; }
    virtual std::vector<int> points() const { std::vector<int> v; v.push_back(1); v.push_back(2); return v; }
    virtual std::unique_ptr<int> owned() const { return std::unique_ptr<int>(new int(42)); }
    virtual H handle(int k) const { H h(k); return h; }
    virtual H twice(const H &h) const { return H(h.get() * 2); }
};
struct Square : Shape {
    std::string name() const { return "a square whose name is longer than the small buffer"; }
    H handle(int k) const { return H(k + 100); }
};
struct Other { virtual ~Other() {} int pad; };
struct Both : Other, Square {};

static int length(std::string s) { return (int)s.size(); }
static int value(H h) { return h.get(); }

int main() {
    Square sq;
    Both both;
    const Shape &r = sq;
    const Shape &rb = both;
    {
        std::string n = r.name();
        std::vector<int> v = r.points();
        std::unique_ptr<int> u = r.owned();
        H h = r.handle(1);
        H t = r.twice(h);
        const H &bound = r.handle(2);
        std::printf("%s|%d|%d|%d|%d|%d\n", n.c_str(), (int)v.size(), *u, h.get(), t.get(), bound.get());
        std::printf("%d %d %d\n", length(r.name()), value(r.handle(3)), r.handle(4).get());
        H fromBase = rb.handle(5);
        std::string nb = rb.name();
        std::printf("%d %d\n", fromBase.get(), (int)nb.size());
        H assigned(0);
        assigned = r.handle(6);
        std::vector<std::string> names;
        names.push_back(r.name());
        names.push_back(rb.name());
        std::printf("%d %d %d\n", assigned.get(), (int)names[0].size(), (int)names[1].size());
        for (int i = 0; i < 3; i++) { H loop = r.twice(r.handle(i)); if (loop.get() != 2 * (i + 100)) std::printf("loop %d\n", i); }
    }
    std::printf("made == gone: %d\n", made == gone);
    return made == gone ? 0 : 1;
}
