// A trailing return type that makes std::vector<int> reads that class's parameter lists, and their default arguments
// are not the function template's. Up to cpp11 2.13: "every parameter after one with a default needs a default".
#include <cstdio>
#include <vector>
template <class T> struct List { T a, b; operator std::vector<T>() const { return std::vector<T>(1, a + b); } };
struct First { };
struct Int { int value; operator int() const { return value; } };
double blend(const std::vector<double> &a, const std::vector<double> &b, double k) { return a[0] + k * b[0]; }
int three(std::vector<int> v, int a, int b) { return v[0] + a * b; }
template <class A, class B, class C> auto call(A a, B b, C c, First) -> decltype(three(a, b, c)) { return three(a, b, c); }
template <class A, class B, class C> auto mix(A a, B b, C c, First) -> decltype(blend(a, b, c)) { return blend(a, b, c); }
int main() {
    List<int> v = { 1, 2 };
    List<double> x = { 1, 2 }, y = { 3, 4 };
    Int a = { 3 }, b = { 4 };
    std::printf("%d %g\n", call(v, a, b, First()), mix(x, y, 2.0, First()));
    return 0;
}
