// [dcl.init.aggr]: an aggregate whose members have constructors or destructors is filled from its list wherever it
// is written, copied by its members' copy constructors, and destroyed once.
#include <cstdio>
#include <string>
#include <vector>

static int live = 0;
struct C {
    int v;
    C(int a) : v(a) { if (a == 13) throw a; ++live; }
    C(const C &o) : v(o.v) { ++live; }
    ~C() { --live; }
};
struct In { std::string s; int n; };
struct Pair { int a, b; };
struct Out { In i; int k; };
struct Held { C c; int k; };
struct Only { int n; ~Only() { --live; } };
struct Plain { struct W { int w; W() : w(7) {} W(int a) : w(a) {} } w; int k; };

In one = {"one", 1};
In two[] = {{"two", 2}, {"a string too long to sit inside its object", 3}};
const In three[2][2] = {{{"three", 4}}, {{"x", 5}, {"y", 6}}};
namespace n { static Out four = {{"four", 7}, 8}; }
Only five = {55};
struct S { static In m; static In a[2]; };
In S::m = {"m", 9};
In S::a[2] = {{"a", 10}, {"b", 11}};

static In make(const char *s) { return {s, 12}; }
static void show(const In &i) { std::printf("%s %d, ", i.s.c_str(), i.n); }
static void taken(In i) { i.s += "!"; show(i); }
template <class T> static T local() {
    struct L { T t = T(4); std::vector<T> v; } x;
    x.v.push_back(x.t);
    return x.v[0];
}

static void body() {
    static In kept = {"kept", 0};
    static In both[] = {{"p", 1}, {"q", 2}};
    static Plain plain = {21, 22};
    kept.n++;
    both[1].n++;
    plain.k++;
    show(kept); show(both[1]);
    std::printf("%d %d\n", plain.w.w, plain.k);

    In x = make("a value that is long enough for the heap");
    Out o = {x, 5}, p = {make("made"), 6}, q = {"elided", 1, 2};
    x.s = "changed, and just as long as the first value was";
    show(o.i); show(p.i); show(q.i); show(x);
    std::printf("\n");
    In a[] = {x, make("m"), {"l", 3}}, b[2][2] = {{{"0", 0}}, {{"2", 2}, {"3", 3}}};
    In flat[] = {"f0", 0, "f1", 1, make("f2")};
    Pair pr = {1, 2}, prs[] = {pr, 3, 4, pr};
    a[1].s += "+";
    std::printf("%d %d ", static_cast<int>(sizeof flat / sizeof *flat), static_cast<int>(sizeof prs / sizeof *prs));
    show(flat[2]);
    show(a[0]); show(a[1]); show(a[2]); show(b[0][0]); show(b[0][1]); show(b[1][1]);
    std::printf("\n");
    taken({"arg", 4});
    const In &r = {"ref", 5};
    In *w = new In{"new", 6}, *many = new In[3]{{"n0", 0}, {"n1", 1}};
    Plain *pl = new Plain{8, 9};
    show(r); show(*w); show(many[1]); show(many[2]);
    std::printf("%d %d %d %d\n", pl->w.w, pl->k, local<int>(), local<char>());
    delete w; delete[] many; delete pl;
}

int main() {
    show(one); show(two[1]); show(three[0][0]); show(three[0][1]); show(three[1][1]); show(n::four.i);
    show(S::m); show(S::a[1]);
    std::printf("%d %d\n", n::four.k, five.n);
    body();
    body();
    const int before = live;
    {
        Held h = {1, 2}, all[] = {{3, 4}, {5, 6}};
        std::printf("%d %d %d\n", h.c.v, all[1].c.v, live - before);
    }
    try {
        Held bad[] = {{1, 1}, {2, 2}, {13, 3}};
        std::printf("not reached %d\n", bad[0].k);
    } catch (int e) {
        std::printf("caught %d\n", e);
    }
    std::printf("left %d\n", live - before);
}
