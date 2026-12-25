// [temp.deduct]/5, /8: a conversion function template whose default template argument, or whose non-type
// parameter's type, does not substitute for the type asked for is no candidate, and the others are tried - in an
// initialisation, an argument, a return, a cast and a condition ([conv]/3: contextually to bool).
// Up to cpp11 2.13 `typename enable_if<C, int>::type = 0` that failed was an error ("'enable_if<0,int>' has no
// member type called 'type'"), `class = typename enable_if<C>::type` was never a candidate, and a condition
// asked no conversion function template.
#include <cstdio>
#include <type_traits>
template <class T> using Integral = typename std::enable_if<std::is_integral<T>::value>::type;
struct V {
    template <class T, class = typename std::enable_if<std::is_integral<T>::value>::type> operator T() const { return T(7); }
    template <class T, typename std::enable_if<std::is_floating_point<T>::value, int>::type = 0> operator T() const { return T(2.5); }
};
struct W {
    template <class T> operator T *() const { return 0; }
    template <class T, typename std::enable_if<std::is_class<T>::value, int>::type = 0> operator T() const { return T(); }
    operator int() const { return 3; }
};
struct A {
    template <class T, class = Integral<T> > operator T() const { return T(11); }
    template <class T, typename std::enable_if<std::is_enum<T>::value, int>::type = 0> operator T() const { return static_cast<T>(1); }
};
struct X {
    template <class T, class = typename std::enable_if<std::is_floating_point<T>::value>::type> operator T() const { return T(5); }
    template <class T, typename std::enable_if<sizeof(T) == 1, int>::type = 0> operator T() const { return T('c'); }
    explicit operator long() const { return 6; }
};
struct Named { int n; Named() : n(4) {} };
template <class U> struct G {
    U held;
    template <class T, typename std::enable_if<std::is_convertible<U, T>::value && !std::is_same<T, bool>::value, int>::type = 0>
    operator T() const { return T(held); }
    template <class T, typename std::enable_if<std::is_same<T, bool>::value, int>::type = 0>
    operator T() const { return held != U(); }
};
enum Mode { Off, On };
int takesInt(int i) { return i; }
double takesDouble(double d) { return d; }
long returnsLong(const V &v) { return v; }
float returnsFloat(const V &v) { return v; }
int main() {
    V v; W w; A a; X x;
    int i = v; double d = v; unsigned char uc = v; float f(v);
    std::printf("%d %.1f %d %.1f %d %.1f %ld %.1f\n", i, d, uc, f, takesInt(v), takesDouble(v), returnsLong(v), returnsFloat(v));
    int wi = w; Named ws = w; const char *wp = w;
    std::printf("%d %d %d\n", wi, ws.n, wp == 0);
    long al = a; Mode am = a; bool ab = a;
    std::printf("%ld %d %d %d\n", al, am, ab, static_cast<short>(a) + (int)(char)a);
    char xc = x; long xi = static_cast<long>(x); double xd(x); float xf = x;
    std::printf("%c %ld %.1f %.1f\n", xc, xi, xd, xf);
    G<int> g = { 9 }; G<int> z = { 0 };
    long gl = g; double gd = g;
    std::printf("%ld %.1f %d %d %d\n", gl, gd, g ? 1 : 0, z ? 1 : 0, (!g) + (g && true));
    if (v) std::printf("true\n");
    std::printf("%d\n", (v ? 1 : 2));
    return 0;
}
