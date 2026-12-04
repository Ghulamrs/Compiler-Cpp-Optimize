// [expr.static.cast]/4: `static_cast<T>(e)` is `T t(e);` - T's constructors are the candidates, and one that
// takes e as it is wins over the copy constructor through e's conversion function. So do `(T)e`, `T(e)`,
// `T t(e);` and `T t{e};`. Where only the conversion function fits, it is the way.
#include <cstdio>

struct Src;
struct Dst {
    const char *how;
    Dst() : how("default") { }
    Dst(const Src &) : how("converting constructor") { }
};
struct Src {
    operator Dst() const { Dst d; d.how = "conversion function"; return d; }
};
struct Only { const char *how; };
struct Via { operator Only() const { Only o = { "conversion function" }; return o; } };
struct Wants { const char *how; explicit Wants(const Via &) : how("explicit constructor") { } };
const char *take(Dst d) { return d.how; }

int main() {
    Src s; Via v;
    Dst a = static_cast<Dst>(s), b = Dst(s), c = (Dst)s, d(s), e{ s };
    std::printf("%s / %s / %s / %s / %s\n", a.how, b.how, c.how, d.how, e.how);
    std::printf("%s / %s\n", take(static_cast<Dst>(s)), take(Dst(s)));
    Only o = static_cast<Only>(v), p = (Only)v, q = v;
    std::printf("%s / %s / %s\n", o.how, p.how, q.how);
    Wants w = static_cast<Wants>(v), x(v);
    std::printf("%s / %s\n", w.how, x.how);
    return 0;
}
