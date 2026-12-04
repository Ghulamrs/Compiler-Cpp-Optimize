// [class.temporary]/3: a temporary lives to the end of the full-expression that made it, so `return make(x).b;`
// copies b out of the temporary and only then destroys it. Until 1.81 the temporary was destroyed first and the
// member copied from the dead object - 0 in Release, the freed-memory fill in Debug.
#include <cstdio>
#include <string>

static int made = 0, gone = 0;
struct Num {
    int *p;
    explicit Num(int v) : p(new int(v)) { made++; }
    Num(const Num &o) : p(new int(*o.p)) { made++; }
    ~Num() { *p = -1; delete p; gone++; }
};
struct Pair { Num a, b; explicit Pair(int x) : a(x), b(x * 10) {} };
struct Deep { Pair p; std::string s; explicit Deep(int x) : p(x), s("deep enough to leave the small buffer") {} };

static Pair make(int x) { return Pair(x); }
static Deep deep(int x) { return Deep(x); }
static Num second(int x) { return make(x).b; }
static Num first(int x) { return make(x).a; }
static Num nested(int x) { return deep(x).p.b; }
static std::string text(int x) { return deep(x).s; }
static int value(int x) { return *make(x).b.p; }

int main() {
    {
        Num a = second(7), b = first(3), c = nested(2);
        std::string t = text(1);
        std::printf("%d %d %d %d %d\n", *a.p, *b.p, *c.p, (int)t.size(), value(4));
    }
    std::printf("made == gone: %d\n", made == gone);
    return made == gone ? 0 : 1;
}
