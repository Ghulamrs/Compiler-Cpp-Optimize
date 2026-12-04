// Name lookup, each refused until 1.82: a function template instantiated from a call outside its namespace was read
// in the namespace of the first template of its name ([temp.dep.candidate]); `la::rank(x)` was refused because
// another namespace has a class template `rank`; `using namespace s;` hid the global overload of a name s also
// declares ([namespace.udir]/2); the mem-initializers of `ns::S::S()` defined outside ns did not look in ns
// ([basic.lookup.unqual]/8); and a static member function's default argument did not see the class template's
// parameter from a call outside the class.
#include <cmath>
#include <cstdio>

namespace Z { template <class T> struct W { T v; }; template <class T> W<T> twice(W<T> a) { return a; } }
namespace A {
inline int half(int n) { return n / 2; }
template <int P> struct M { int v; };
template <int P> int twice(M<P> a) { return a.v + half(P); }
}

namespace s2 { template <class T> struct rank { static const int value = 0; }; }
namespace la { template <class T> int rank(const T &) { return 1; } }

namespace s { struct E {}; inline int which(const E &) { return 1; } }
inline int which(double) { return 2; }
using namespace s;

namespace ns {
enum class Kind { A, B };
const int K = 3;
struct S {
    Kind k;
    int n;
    S();
    int f() const;
};
}
ns::S::S() : k(Kind::B), n(K) {}
int ns::S::f() const { return k == Kind::B ? n : -1; }

template <int P> struct T { static int f(int n = P - 1) { return n; } int g(int n = P + 1) const { return n; } };

// A block's `using std::cos;` names std's functions first and hides the namespace's own templates of the name; a
// call through it is still unqualified, and argument-dependent lookup reaches ad::cos<T>, declared after ad::sin<T>
// (found when the trial's projects were built again by 1.82).
namespace ad {
template <class T> struct Dual { T a, b; Dual(T x, T y) : a(x), b(y) {} T re() const { return a; } T eps() const { return b; } };
template <class T> Dual<T> operator*(const Dual<T> &x, const Dual<T> &y) { return Dual<T>(x.a * y.a, x.a * y.b + x.b * y.a); }
template <class T> Dual<T> operator-(const Dual<T> &x) { return Dual<T>(-x.a, -x.b); }
template <class T> Dual<T> sin(const Dual<T> &x) { using std::sin; using std::cos; return Dual<T>(sin(x.re()), cos(x.re()) * x.eps()); }
template <class T> Dual<T> cos(const Dual<T> &x) { using std::sin; using std::cos; return Dual<T>(cos(x.re()), -sin(x.re()) * x.eps()); }
}

int main() {
    A::M<8> a;
    a.v = 6;
    ns::S st;
    T<5> t;
    s::E e;
    std::printf("%d %d %d %d\n", twice(a), la::rank(3), which(3.0), which(e));
    std::printf("%d %d %d %d\n", st.f(), T<5>::f(), t.g(), T<9>::f(1));
    ad::Dual<ad::Dual<double> > x(ad::Dual<double>(0.5, 1.0), ad::Dual<double>(1.0, 0.0));
    ad::Dual<ad::Dual<double> > y = sin(x);
    std::printf("%.6f %.6f %.6f\n", y.re().re(), y.re().eps(), y.eps().eps());
    return 0;
}
