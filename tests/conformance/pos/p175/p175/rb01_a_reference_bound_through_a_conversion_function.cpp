// [dcl.init.ref]/5 with [over.ics.ref]: a reference binds directly to the lvalue a class's conversion function
// returns - `int &r = std::ref(n);`, `bump(std::ref(n))` - the object itself and no copy of it, for a reference
// to const too; which is what reference_wrapper is for, and what make_tuple(std::ref(n)) is made of.
// And [func.wrap.func.con]/1: a function made from, or assigned, a null pointer constant is empty.
#include <cstdio>
#include <functional>
#include <tuple>
#include <type_traits>

struct Wrap {
    int *p;
    operator int &() const { return *p; }
};
struct Both {
    int a;
    mutable int b;
    operator int &() { return a; }
    operator int &() const { return b; }
};
struct ToConst {
    const int *p;
    operator const int &() const { return *p; }
};
void bump(int &r) { r += 10; }
int read(const int &r) { return r; }
int which(int &) { return 1; }
int which(const int &) { return 2; }
int sub(int a, int b) { return a - b; }

int main() {
    int n = 1;
    Wrap w = { &n };
    int &r = w;
    r = 5;
    bump(w);
    const int &c = w;                 // the object, not a copy of it
    n++;
    std::printf("%d %d %d\n", n, c, read(w));

    std::reference_wrapper<int> rw = std::ref(n);
    int &r2 = rw;
    r2 = 20;
    bump(rw);
    bump(std::ref(n));
    const int &c2 = std::cref(n);
    n += 2;
    std::printf("%d %d %d\n", n, c2, read(std::cref(n)));

    Both both = { 1, 2 };
    const Both fixed = { 3, 4 };
    int &b1 = both;
    int &b2 = fixed;
    ToConst tc = { &n };
    const int &t1 = tc;
    std::printf("%d %d %d %d %d\n", b1, b2, t1, which(w), which(tc));

    std::printf("%d %d %d %d %d\n", (int)std::is_constructible<int &, Wrap>::value,
                (int)std::is_constructible<int &, std::reference_wrapper<int> >::value,
                (int)std::is_convertible<std::reference_wrapper<int>, int &>::value,
                (int)std::is_constructible<const int &, std::reference_wrapper<const int> >::value,
                (int)std::is_constructible<int &, ToConst>::value);

    auto t = std::make_tuple(std::ref(n), std::cref(n), n);
    std::get<0>(t) = 9;
    std::printf("%d %d %d %d\n", n, std::get<1>(t), std::get<2>(t),
                (int)std::is_same<decltype(t), std::tuple<int &, const int &, int> >::value);

    std::function<int(int, int)> f = sub;
    std::function<int(int, int)> none(nullptr);
    std::printf("%d %d %d", f(9, 4), (int)(bool)f, (int)(bool)none);
    f = nullptr;
    std::printf(" %d %d", (int)(bool)f, (int)(f == nullptr));
    f = sub;
    f = std::function<int(int, int)>();
    std::printf(" %d\n", (int)(nullptr != f));
    return 0;
}
