// [temp.mem] and the lookup around it. Until 1.82: a second member template of one name and another arity was
// not seen when the first was found through `get<T>(...)` in a body - the namespace's own template named `get`
// was called instead ("defined twice", "takes 2 argument(s)"); `&C::f<T>` of a static member template was "not
// supported yet"; `static void (*f())(void *)` as a member template "needs a name"; a pack of member template
// calls inside a nested call, `id(sum(c.fetch<D>()...))`, ended its pattern at the member template's `>`; and
// `using lib::twice; twice(x)` in a member template asked for from another namespace was read in that namespace
// and never reached the argument's own `ad::twice<T>` ([basic.lookup.argdep]).
#include <cstdio>
#include <string>

namespace q {
struct S { int n; };
template <int I, class T> int get(const T &) { return I; }
}

struct Config {
    template <typename T> T get(const std::string &key) const { return key.size() == 1 ? T(1) : T(0); }
    template <typename T> T get(const std::string &key, const T &fallback) const {
        return key.empty() ? fallback : get<T>(key);
    }
    template <typename T> T getOr(const q::S &s, const T &f) const { return get<T>(std::string(s.n, 'x')) ? T(7) : f; }
};

void g(void *) {}
struct M {
    template <class T> static void (*f())(void *) { return &g; }
    template <class T> static int size(void *) { return static_cast<int>(sizeof(T)); }
    typedef int (*Fn)(void *);
    template <class T> static Fn sizerFor() { return &size<T>; }
};

struct C { template <class T> int fetch() { return static_cast<int>(sizeof(T)); } };
inline int sum(int a, int b) { return a + b; }
inline int id(int v) { return v; }
template <class... D> struct Pack { static int make(C &c) { return id(sum(c.fetch<D>()...)); } };

namespace lib { inline double twice(double x) { return 2 * x; } }
namespace ad {
template <class T> struct D { T a; };
template <class T> D<T> twice(const D<T> &x) { D<T> r; r.a = 2 * x.a; return r; }
template <class Fn> double apply(Fn f, double x) { D<double> d; d.a = x; return f(d).a; }
}
struct F {
    template <class T> T operator()(const T &x) const { using lib::twice; return twice(x); }
};

int main() {
    Config c;
    q::S s;
    s.n = 1;
    C pc;
    F f;
    std::printf("%d %d %d %d\n", c.get<int>("k"), c.get<int>("", 42), c.get<int>("ab", 5), c.getOr<int>(s, 3));
    std::printf("%d %d %d\n", M::f<int>() == &g ? 1 : 0, M::sizerFor<double>()(nullptr), Pack<int, double>::make(pc));
    std::printf("%g %g\n", ad::apply(f, 1.5), f(2.0));
    return 0;
}
