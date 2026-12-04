// [dcl.mptr]: a pointer to a member of the class being defined, written inside it. [dcl.fct]: a member function
// whose parameter list is inside its declarator's own parentheses, because it returns a pointer to function, a
// pointer to member function or a reference to an array - defined in the class, outside it, static, virtual,
// and in a class template.
#include <cstdio>

int twice(int x) { return 2 * x; }
int thrice(int x) { return 3 * x; }

struct C {
    int v;
    C(int a) : v(a) {}
    int get() const { return v; }
    int more(int k) { return v + k; }
    int (*inlineFn())(int) { return twice; }
    int (*declared(bool))(int);
    static int (*stat())(int) { return thrice; }
    int (C::*member())() const { return &C::get; }
    int (C::*other(int))(int);
    int C::*data() { return &C::v; }
    int (&arr())[3] { static int a[3] = { 7, 8, 9 }; return a; }
    virtual int (*virt())(int) { return twice; }
    virtual ~C() {}
};
int (*C::declared(bool three))(int) { return three ? thrice : twice; }
int (C::*C::other(int))(int) { return &C::more; }
struct D : C { D() : C(5) {} int (*virt())(int) override { return thrice; } };
template <class T> struct T1 { T (*fn())(T) { return twice; } T (T1::*mem())() { return &T1::one; } T one() { return 1; } };

struct B1 { int a; };
struct B2 { int b; };
struct Multi : B1, B2 {
    int m;
    int Multi::*pick() { return &Multi::m; }
    int (Multi::*fn())() { return &Multi::get; }
    int get() { return m; }
};
struct VBase { int v; };
struct Virt : virtual VBase {
    int w;
    int Virt::*pick() { return &Virt::w; }
    int (Virt::*fn())() { return &Virt::get; }
    int get() { return w; }
};
struct Poly {
    int p;
    virtual int f() { return p; }
    int Poly::*pick() { return &Poly::p; }
    int (Poly::*fn())() { return &Poly::f; }
    // the same types, asked for where the class is complete: one size inside and outside
    static bool same() { return sizeof(int (Poly::*)()) == sizeof(&Poly::f) && sizeof(int Poly::*) == sizeof(&Poly::p); }
    virtual ~Poly() {}
};

int main() {
    C c(4); D d; C &r = d; T1<int> t;
    std::printf("%d %d %d %d\n", c.inlineFn()(5), c.declared(false)(5), c.declared(true)(5), C::stat()(5));
    std::printf("%d %d %d %d\n", (c.*c.member())(), (c.*c.other(0))(6), c.*c.data(), c.arr()[1]);
    std::printf("%d %d %d %d\n", c.virt()(2), r.virt()(2), t.fn()(8), (t.*t.mem())());
    Multi m; m.m = 6; Virt v; v.w = 7; Poly p; p.p = 8;
    std::printf("%d %d\n", m.*m.pick(), (m.*m.fn())());
    std::printf("%d %d\n", v.*v.pick(), (v.*v.fn())());
    std::printf("%d %d %d\n", p.*p.pick(), (p.*p.fn())(), (int)Poly::same());
    return 0;
}
