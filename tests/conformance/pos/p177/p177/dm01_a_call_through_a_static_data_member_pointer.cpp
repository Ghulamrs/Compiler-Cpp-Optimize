#include <cstdio>
template <class T> struct X { static void (*f)(); static int (*g)(int); static int n; };
template <class T> void (*X<T>::f)() = 0;
template <class T> int (*X<T>::g)(int) = 0;
struct Y { static int (*h)(int); int (*m)(int); static int (*const tab[2])(int); };
static int twice(int v) { return 2 * v; }
static int thrice(int v) { return 3 * v; }
int (*Y::h)(int) = twice;
int (*const Y::tab[2])(int) = { twice, thrice };
static void hello() { std::puts("hello"); }
namespace N { struct Z { static int (*k)(int); }; int (*Z::k)(int) = thrice; }
int main() {
    X<void>::f = hello;
    X<void>::f();
    X<int>::g = twice;
    std::printf("%d\n", X<int>::g(21));
    std::printf("%d\n", Y::h(4));
    std::printf("%d\n", (*Y::h)(5));
    std::printf("%d\n", Y::tab[1](5));
    std::printf("%d\n", N::Z::k(7));
    std::printf("%d\n", ::Y::h(8));
    Y y; y.m = twice; std::printf("%d %d\n", y.m(3), y.h(6));
    return 0;
}
