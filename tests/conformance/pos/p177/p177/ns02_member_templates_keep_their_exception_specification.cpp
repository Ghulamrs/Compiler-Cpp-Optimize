#include <cstdio>
template <class T> struct A {
    A() throw() {}
    A(const A &) throw() {}
    template <class U> A(const A<U> &) throw() {}
    template <class U> A(const A<U> &, int) noexcept {}
    template <class U> A(const A<U> &, long) noexcept(sizeof(U) == sizeof(T)) {}
    int f() const throw() { return 1; }
    int g() const noexcept { return 1; }
    template <class U> int h(U) const throw() { return 1; }
    template <class U> int k(U) const noexcept { return 1; }
    template <class U> int m(U) const noexcept(sizeof(U) > 1) { return 1; }
    static int s() throw() { return 1; }
    ~A() {}
};
struct B {
    template <class U> B(U) throw() {}
    template <class U> int h(U) const throw() { return 1; }
    template <class U> int k(U) const noexcept { return 1; }
    template <class U> static int s(U) noexcept { return 1; }
};
template <class T> int ft(T) throw() { return 1; }
template <class T> int fn(T) noexcept { return 1; }
int main() {
    A<int> a; A<long> b; B c(1);
    std::printf("%d %d %d %d %d\n", (int)noexcept(A<int>()), (int)noexcept(A<int>(a)), (int)noexcept(A<int>(b)), (int)noexcept(A<int>(b, 1)), (int)noexcept(A<int>(b, 1L)));
    std::printf("%d %d %d %d %d %d %d\n", (int)noexcept(a.f()), (int)noexcept(a.g()), (int)noexcept(a.h(1)), (int)noexcept(a.k(1)), (int)noexcept(a.m(1)), (int)noexcept(a.m('c')), (int)noexcept(A<int>::s()));
    std::printf("%d %d %d %d %d %d\n", (int)noexcept(B(1)), (int)noexcept(c.h(1)), (int)noexcept(c.k(1)), (int)noexcept(B::s(1)), (int)noexcept(ft(1)), (int)noexcept(fn(1)));
    return 0;
}
