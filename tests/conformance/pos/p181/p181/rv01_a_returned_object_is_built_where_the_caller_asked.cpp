// [class.copy]/31-32: an object of class type returned by value is built where the caller's object is, or moved
// or copied there by a constructor - never moved by its bytes. Self records the address its constructor ran at,
// and every destructor checks it still lives there; std::map, std::set and std::list keep a node inside the
// object, which their nodes point back at. Until 1.81 cpp11 built the returned object in the callee's frame and
// copied its bytes to the caller's: every map returned by value walked on past its end.
#include <cstdio>
#include <list>
#include <map>
#include <memory>
#include <set>
#include <string>

static int made = 0, gone = 0, moved = 0;
static int bad = 0;

struct Self {
    Self *self;
    int v;
    explicit Self(int x) : self(this), v(x) { made++; }
    Self(const Self &o) : self(this), v(o.v) { made++; }
    Self(Self &&o) : self(this), v(o.v) { made++; moved++; o.v = -1; }
    Self &operator=(Self &&o) { v = o.v; o.v = -1; return *this; }
    ~Self() { if (self != this) bad++; gone++; }
    bool ok() const { return self == this; }
};
struct Noisy { int k; explicit Noisy(int x) : k(x) {} ~Noisy() { gone += 0; } };
struct Holder { Self s; int tag; Holder(int a, int t) : s(a), tag(t) {} };

static Self named(int k) { Self s(k); return s; }
static Self prvalue(int k) { return Self(k); }
static Self twoWays(int k) { Self a(k), b(k + 1); if (k % 2) return a; return b; }
static Self parameter(Self s) { return s; }
static Self throughCall(int k) { return named(k + 10); }
static Self withLocals(int k) { Noisy a(1); Self s(k); Noisy b(2); { Self inner(k * 2); (void)inner; } return s; }
// (Not `for (;;) { Self s(i); if (i == k) return s; }`: cl 19.4x leaves the earlier iterations' s undestroyed.)
static Self inLoop(int k) { Self s(0); for (int i = 0; i < 10; i++) { Noisy n(i); if (i == k) { s.v = i; return s; } } return s; }
static Self fromHandler(int k) {
    try { if (k) throw k; return Self(0); }
    catch (int e) { Self s(e * 3); return s; }
}
static Holder holder(int k) { Holder h(k, k + 1); return h; }
static Self operator+(const Self &a, const Self &b) { Self r(a.v + b.v); return r; }
template <class T> T twice(const T &x) { T r(x.v * 2); return r; }
struct Factory {
    int base;
    Self make(int k) const { Self s(base + k); return s; }
    static Self build(int k) { return named(k); }
};
static std::map<std::string, int> makeMap() { std::map<std::string, int> m; m["a"] = 1; m["b"] = 2; m["c"] = 3; return m; }
static std::set<int> makeSet() { std::set<int> s; s.insert(5); s.insert(1); return s; }
static std::list<int> makeList() { std::list<int> l; l.push_back(7); l.push_back(8); return l; }
static std::map<int, int> condMap(bool which) { std::map<int, int> a, b; a[1] = 1; b[2] = 2; b[3] = 3; return which ? a : b; }
static std::unique_ptr<int> owned(int k) { std::unique_ptr<int> p(new int(k)); return p; }
static std::string longText() { std::string s("a string long enough to leave the small buffer"); return s; }

template <class C> static int walk(const C &c) {
    int n = 0;
    for (typename C::const_iterator it = c.begin(); it != c.end() && n < 100; ++it) n++;
    return n;
}

int main() {
    {
        Self a = named(1), b = prvalue(2), c = twoWays(3), d = twoWays(4), e = parameter(Self(5));
        Self f = throughCall(6), g = withLocals(7), h = inLoop(3), i = fromHandler(4), j = fromHandler(0);
        std::printf("values %d %d %d %d %d %d %d %d %d %d\n", a.v, b.v, c.v, d.v, e.v, f.v, g.v, h.v, i.v, j.v);
        std::printf("in place %d%d%d%d%d%d%d%d%d%d\n", a.ok(), b.ok(), c.ok(), d.ok(), e.ok(), f.ok(), g.ok(), h.ok(),
                    i.ok(), j.ok());
        Self k(named(8));
        Holder l = holder(9);
        Self m = a + b, n = twice(c);
        Factory fac = { 100 };
        Self o = fac.make(1), p = Factory::build(2);
        Self q = [](int x) -> Self { Self s(x); return s; }(11);
        std::printf("more %d %d %d %d %d %d %d\n", k.v, l.s.v, m.v, n.v, o.v, p.v, q.v);
        std::printf("more in place %d%d%d%d%d%d%d\n", k.ok(), l.s.ok(), m.ok(), n.ok(), o.ok(), p.ok(), q.ok());
        Self r(0);
        r = named(12);
        std::printf("assigned %d %d\n", r.v, r.ok());
    }
    std::map<std::string, int> mm = makeMap();
    std::set<int> ss = makeSet();
    std::list<int> ll = makeList();
    std::map<int, int> c1 = condMap(true), c2 = condMap(false);
    std::printf("containers %d %d %d %d %d\n", walk(mm), walk(ss), walk(ll), walk(c1), walk(c2));
    mm["d"] = 4;
    ll.push_front(6);
    std::printf("after growing %d %d %d %d\n", walk(mm), walk(ll), mm["b"], ll.front());
    std::unique_ptr<int> up = owned(13);
    std::string t = longText();
    std::printf("%d %d\n", *up, (int)t.size());
    std::printf("made == gone: %d, misplaced: %d\n", made == gone, bad);
    return made == gone && bad == 0 ? 0 : 1;
}
