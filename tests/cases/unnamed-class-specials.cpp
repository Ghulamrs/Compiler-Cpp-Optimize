// A class with no name has the special members any class has: its defaults, its members' constructors, its copy
// and its destructor.
#include <cstdio>
#include <string>
#include <vector>

static int live = 0;
struct C {
    int v;
    C() : v(3) { ++live; }
    C(int a) : v(a) { ++live; }
    C(const C &o) : v(o.v + 100) { ++live; }
    C &operator=(const C &o) { v = o.v + 1000; return *this; }
    ~C() { --live; }
};

struct { int a = 5; int b; } plain;
typedef struct { int a = 6; std::string s = "typedef"; } Named, *NamedAt;
typedef const struct { int a = 16; } Fixed;
struct Out {
    int a = 1;
    struct { int a = 2; struct { int a = 3; C c; } deep; } in;
    union { int i = 4; double d; };
    typedef struct { int a = 17; } Within;
    Within w;
    int sum() const { return a + in.a + in.deep.a + in.deep.c.v + i + w.a; }
};
struct { C c; int k = 4; } both;
static struct { std::string s = "text"; } text, *at = &text;
struct { union { int u = 41; float f; }; int z = 1; } mixed;
struct { union { int u = 42; float f; } in; } apart;
namespace n { const int k = 70; struct { int a = k; C c; } inside; typedef struct { int a = k + 1; } Typed; }
template <class T> struct Box { struct { T t = T(8); C c; } in; };
typedef struct { int x, y; } Point;     // nothing to do: as it always was
static int read(NamedAt p) { return p->a; }

static void body() {
    struct { int a = 9; double d = 1.5; } l, m[2];
    static struct { int q = 11; } kept;
    struct { C c; std::vector<int> v; } o;
    struct { int a = 10; } l2;
    Named t;
    Out out;
    Box<int> bi;
    Box<char> bc;
    Out::Within w;
    n::Typed typed;
    Point p = {1, 2};
    kept.q++;
    std::printf("%d %d %d %s %d\n", plain.a, plain.b, t.a, t.s.c_str(), read(&t));
    std::printf("%d %.1f %d %d %d\n", l.a, l.d, m[1].a, l2.a, kept.q);
    std::printf("%d %d %d %d\n", out.sum(), w.a, n::inside.a, typed.a);
    std::printf("%d %d %s %d %d %d\n", both.c.v, both.k, at->s.c_str(), mixed.u, mixed.z, apart.in.u);
    std::printf("%d %d %d %d\n", bi.in.t, bi.in.c.v, bc.in.t, p.x + p.y);
    o.v.push_back(1);
    auto copy = o;
    copy.v.push_back(2);
    std::printf("copy %d %d %d\n", copy.c.v, static_cast<int>(copy.v.size()), static_cast<int>(o.v.size()));
    copy = o;
    std::printf("assigned %d %d\n", copy.c.v, static_cast<int>(copy.v.size()));
    std::vector<Named> all(2, t);
    all[0].s += " grown";
    std::printf("%s %s %s\n", all[0].s.c_str(), all[1].s.c_str(), t.s.c_str());
    for (auto x : m) std::printf("%d ", x.a);
    std::printf("\n");
}

int main() {
    const int before = live;
    body();
    body();
    Fixed *f = new Fixed();
    std::printf("left %d %d %d\n", live - before, before, f->a);
}
