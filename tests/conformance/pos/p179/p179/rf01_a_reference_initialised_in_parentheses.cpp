// [dcl.init]/16: `int &r(v);` is direct-initialisation of a reference - in a block, as a static local, at
// namespace scope, and where a template's T is a reference, `T t(e);`.
#include <cstdio>
#include <utility>

int x = 1;
int &g(x);
const int &h(2);
static int &s(x);
namespace n { int y = 5; int &ry(y); const double &half(0.5); }

template <class T> struct Holder {
    T held;
    Holder(T v) : held(static_cast<T>(v)) {}
    int read() { T t(static_cast<T>(held)); return t; }
    int both() { T a(held), b(a); return a + b; }
};
template <class T> int direct(T v) { T y(v); T z(static_cast<T>(y)); return z; }
template <class T> int bump(int &i) { T r(i); r += 1; return i; }

int main() {
    int v = 4;
    Holder<int> h1(1); Holder<int &> h2(v); Holder<const int &> h3(v);
    std::printf("%d %d %d\n", h1.read(), h2.read(), h3.read());
    std::printf("%d %d\n", h1.both(), h2.both());
    std::printf("%d %d %d\n", direct<int>(5), direct<int &>(v), direct<const int &>(6));
    int byRef = bump<int &>(v);
    int byValue = bump<int>(v);
    std::printf("%d %d %d\n", byRef, byValue, v);
    int &&rr(std::move(v)); int &lr(v); const int &cr(7); static int &sl(x);
    lr = 9; sl = 3;
    std::printf("%d %d %d %d\n", rr, lr, cr, x);
    std::printf("%d %d %d %d %.1f\n", g, h, s, n::ry, n::half);
    return 0;
}
