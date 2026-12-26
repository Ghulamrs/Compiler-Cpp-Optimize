#include <cstdio>
#include <typeinfo>
#include <vector>
#include <string>
namespace {
struct Tag { int v; Tag() : v(2) {} ~Tag() { std::printf("~Tag2 "); } };
struct Holder { Tag t; int k; };
struct Shape { virtual int area() const { return 2; } virtual ~Shape() {} };
struct Square : Shape { int area() const { return 2 * 10; } };
struct Counter { static int made; Counter() { made++; } };
int Counter::made = 2 * 100;
struct Local { int next() { static int n = 2; return n++; } };
template <class T> struct Box { T t; int get() { return 2; } static int s; };
template <class T> int Box<T>::s = 2 + 5;
template <class T> int pick(T) { return 2; }
inline int inl() { static int n = 2 * 7; return n; }
struct Num { static int number() { return 2; } };
struct Err { int code; Err(int c) : code(c) {} Err(const Err &o) : code(o.code + 2) {} };
struct Root { int r; Root() : r(2) {} virtual int who() { return r; } virtual ~Root() {} };
struct Leaf : virtual Root { int l; Leaf() : l(6) {} int who() { return r * 100 + l; } };
template <class T> struct Twig : virtual Root { int pad[2]; T t; int who() { return r * 1000 + T::number(); } };
struct Copied { Tag t; Copied &operator=(const Copied &) = default; };
}
template <class T> int shared(const T &) { return sizeof(T) * 0 + T::number(); }
template <class T> struct Wide { int get() { return T::number(); } virtual int vget() { return T::number(); } virtual ~Wide() {} };
static int inner() { struct L { int v; L() : v(2 * 3) {} int get() { return v; } }; return L().get(); }
static int lam() { auto f = [](int a) { return a + 2; }; std::vector<int> v; v.push_back(f(1)); return v[0]; }
void part2() {
    { Holder h; h.k = 1; std::printf("%d ", h.t.v); Holder g(h); }
    std::printf("\n");
    Shape *s = new Square; std::printf("%d %s ", s->area(), dynamic_cast<Square *>(s) ? "yes" : "no"); delete s;
    Shape p; const Shape &r = p; std::printf("%d ", r.area());
    Counter c1, c2; std::printf("%d ", Counter::made);
    Local l; l.next(); std::printf("%d ", l.next());
    Box<int> b; std::printf("%d %d %d %d\n", b.get(), Box<int>::s, pick(1), inl());
    try { throw Err(2); } catch (const Err &e) { std::printf("err%d ", e.code >= 2); }
    std::printf("%d %d %d ", shared(Num()), Wide<Num>().get(), inner());
    Wide<Num> *w = new Wide<Num>; std::printf("%d ", w->vget()); delete w;
    std::vector<Holder> v(2); std::printf("%d %d", v[1].t.v, lam());
    Root *a = new Leaf, *twig = new Twig<Num>; std::printf(" %d %d", a->who(), twig->who()); delete a; delete twig;
    Copied m, n; m = n;
    std::printf("\n");
}
void part1();
int main() { part1(); part2(); part1(); return 0; }
