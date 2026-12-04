// [class.copy]/31: a local object of the returned class, named in every `return` of its scope, may be the caller's
// object itself - built there, used there, and not moved or copied on the way out. cl and clang both leave the move
// out in these shapes; until 1.81 cpp11 built the object in its own frame and moved its bytes to the caller's, and
// 1.81 builds it in place too. An exception after it is built destroys it once, where it is.
#include <cstdio>
#include <stdexcept>

static int made = 0, gone = 0, copies = 0, moves = 0, misplaced = 0;
struct Obj {
    Obj *self;
    int v;
    explicit Obj(int x) : self(this), v(x) { made++; }
    Obj(const Obj &o) : self(this), v(o.v) { made++; copies++; }
    Obj(Obj &&o) : self(this), v(o.v) { made++; moves++; }
    ~Obj() { if (self != this) misplaced++; gone++; }
};

static Obj simple(int k) { Obj o(k); o.v += 1; return o; }
static Obj branches(int k) { Obj o(k); if (k > 5) { o.v = 100; return o; } o.v = 200; return o; }
static Obj inBlock(int k) { int sum = 0; { Obj o(k); o.v *= 3; return o; } }
static Obj loop(int k) { Obj o(0); for (int i = 0; i < k; i++) o.v += i; return o; }
static Obj guarded(int k) {
    Obj o(k);
    if (k < 0) throw std::runtime_error("negative");
    return o;
}
static Obj twoScopes(int k) {
    if (k > 0) { Obj a(k); a.v = 1; return a; }
    Obj b(-k); b.v = 2; return b;
}
struct Maker {
    int base;
    Obj make(int k) const { Obj o(base + k); return o; }
};
template <class T> T build(int k) { T t(k); return t; }

int main() {
    {
        Obj a = simple(1), b = branches(7), c = branches(2), d = inBlock(4), e = loop(5);
        Obj f = twoScopes(3), g = twoScopes(-3), h = Maker{ 10 }.make(5), i = build<Obj>(9);
        std::printf("%d %d %d %d %d %d %d %d %d\n", a.v, b.v, c.v, d.v, e.v, f.v, g.v, h.v, i.v);
        int caught = 0;
        try { Obj j = guarded(-1); (void)j; } catch (const std::runtime_error &) { caught = 1; }
        Obj k = guarded(4);
        std::printf("caught %d, k %d\n", caught, k.v);
    }
    std::printf("copies %d, moves %d, made == gone %d, misplaced %d\n", copies, moves, made == gone, misplaced);
    return made == gone && misplaced == 0 ? 0 : 1;
}
