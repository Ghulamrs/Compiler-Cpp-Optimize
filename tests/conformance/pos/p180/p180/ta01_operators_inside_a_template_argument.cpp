// [temp.names]/3: inside parentheses a `<`, `>` or `>>` is an operator, so `X<decltype(a < b), bool>` and
// `X<(n >> 1)>` close at their own `>` - as an argument of a call, in a cast, in a using-declaration's base.
#include <cstdio>

template <class A, class B> struct Same { enum { value = 0 }; };
template <class A> struct Same<A, A> { enum { value = 1 }; };
template <int N> struct Num { enum { value = N }; };
template <class T, int N> struct Arr { T d[N]; int n() const { return N; } };
namespace lib { template <class A, class B> struct Is { static const bool value = false; }; template <class A> struct Is<A, A> { static const bool value = true; }; }

int id(int v) { return v; }
int two(int a, int b) { return a * 10 + b; }
struct Base { template <class T> int get(T v) { return (int)v; } };
struct User : Base { using Base::get; };

int main() {
    int a = 1, b = 2; unsigned char uc = 8;
    std::printf("%d %d %d\n", id(Same<decltype(a < b), bool>::value), id((int)lib::Is<decltype(a > b), bool>::value),
                two(lib::Is<decltype(uc >> 1), int>::value, lib::Is<decltype(a << b), int>::value));
    std::printf("%d %d %d\n", (int)Num<(16 >> 2)>::value, id(Num<(3 > 2)>::value), id(Num<sizeof(int[(4 > 3) + 1]) / sizeof(int)>::value));
    Arr<int, (8 >> 1)> four; Arr<Arr<int, (2 < 3)>, 2> nested;
    std::printf("%d %d %d\n", four.n(), nested.n(), nested.d[0].n());
    std::printf("%d %d\n", (int)lib::Is<decltype((a < b) ? a : b), int>::value, static_cast<int>(lib::Is<decltype(a < b), decltype(b > a)>::value));
    User u;
    std::printf("%d\n", u.get<decltype(a < b)>(5));
    return 0;
}
