// [stmt.ranged]/1 with [dcl.init.ref]/5: `const T &x : a` over elements of another type binds a temporary made from
// each, which lives for that turn - and one declared so binds its own for its scope.
#include <cstdio>
#include <string>
#include <vector>

static int live = 0;
struct Temp {
    double v;
    Temp(int a) : v(a + 0.5) { ++live; }
    Temp(const Temp &o) : v(o.v) { ++live; }
    ~Temp() { --live; }
};
struct Base { int b; };
struct Derived : Base { int d; };

int main() {
    int a[] = {1, -2, 3};
    const char *words[] = {"one", "two and more than fits inside the object", "three"};
    std::vector<int> v(a, a + 3);
    Derived ds[2] = {};
    ds[1].b = 8;
    const std::string &lit = "a literal bound to a reference, on the heap", &from = words[0];
    std::printf("%s %s\n", lit.c_str(), from.c_str());
    for (const long &x : a) std::printf("%ld ", x);
    for (const double &x : a) std::printf("%g ", x);
    for (const long long &x : v) std::printf("%lld ", x);
    std::printf("\n");
    for (const std::string &s : words) std::printf("%s %d, ", s.c_str(), static_cast<int>(s.size()));
    std::printf("\n");
    for (const Temp &t : a) {
        if (t.v < 0) continue;
        std::printf("%.1f %d ", t.v, live);
        if (t.v > 3) break;
    }
    for (Base &b : ds) b.b++;
    for (const int &x : a) std::printf("%d ", &x == a || &x == a + 1 || &x == a + 2);
    std::printf("%d %d left %d\n", ds[0].b, ds[1].b, live);
}
