// [dcl.init.ref]/5 with [conv.array] and [conv.func]: a reference to a pointer given an array or a function
// binds a temporary pointer the array or function decays to - a parameter, a constructor's, a forwarded
// argument; std::tuple and std::pair of `const char *` built from string literals.
#include <cstdio>
#include <tuple>
#include <string>
#include <utility>
int f(const char *const &p) { return p[0]; }
int g(const char *&&p) { return p[1]; }
int h(const void *const &p) { return p != 0; }
int twice(int x) { return 2 * x; }
int call(int (*const &fn)(int)) { return fn(4); }
struct T { const char *held; explicit T(const char *const &x) : held(x) {} };
template <class V> T make(V &&v) { return T(std::forward<V>(v)); }
int main() {
    char a[3] = "xy"; const char *const &r = "lit"; const char *const &ra = a;
    std::printf("%d %d %d %d %d\n", f("s"), f(a), g("uv"), h(a), call(twice));
    std::printf("%c %c %c %c\n", r[0], ra[1], T("q").held[0], make("w").held[0]);
    std::tuple<int, const char *> t(1, "s"); auto mt = std::make_tuple(2, "two", std::string("x"));
    std::tuple<const char *, const char *> tt("a", a);
    std::pair<const char *, int> p("pp", 3);
    std::printf("%d %s %d %s %s %s %s %s\n", std::get<0>(t), std::get<1>(t), std::get<0>(mt), std::get<1>(mt), std::get<2>(mt).c_str(), std::get<0>(tt), std::get<1>(tt), p.first);
    return 0;
}
