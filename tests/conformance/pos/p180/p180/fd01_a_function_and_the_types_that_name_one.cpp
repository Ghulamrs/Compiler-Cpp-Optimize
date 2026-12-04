// [expr.unary.op]/1,3: `*pf` is the function and `&*pf` its address, pf's value. [dcl.name]: in a type-id a
// parenthesis after a pointer operator opens the parameter list - `int *(int)` is a function returning a
// pointer. [expr.mptr.oper]/6: `E.*pm` of a data member has E's value category.
#include <cstdio>

template <class A, class B> struct Same { enum { value = 0 }; };
template <class A> struct Same<A, A> { enum { value = 1 }; };
template <class T> struct Kind { static const char *of() { return "other"; } };
template <class R> struct Kind<R()> { static const char *of() { return "function ()"; } };
template <class R, class A> struct Kind<R(A)> { static const char *of() { return "function (A)"; } };
template <class T> struct Kind<T *> { static const char *of() { return "pointer"; } };

int inc(int x) { return x + 1; }
const char *name() { return "name"; }
int *cell(int) { static int c = 7; return &c; }
typedef const char *FT();
typedef int *FI(int);
struct M { int a; int b; };

int main() {
    int (*pf)(int) = inc;
    int (*q)(int) = &*pf;
    int (*r)(int) = &**pf;
    int (**pp)(int) = &pf;
    std::printf("%d %d %d %d %d\n", (&*pf)(1), q(2), r(3), (*pp)(4), (**pp)(5));
    std::printf("%d %d %d\n", q == pf, (*pf)(6), (***pf)(7));
    std::printf("%s / %s / %s / %s\n", Kind<const char *()>::of(), Kind<int *(int)>::of(), Kind<int(int)>::of(), Kind<char *(*)()>::of());
    std::printf("%d %d %d %d\n", (int)Same<const char *(), FT>::value, (int)Same<int *(int), FI>::value,
                (int)Same<decltype(name), const char *()>::value, (int)Same<decltype(cell), int *(int)>::value);
    std::printf("%d %d\n", (int)Same<decltype(&name), const char *(*)()>::value, (int)Same<decltype((name)), const char *(&)()>::value);
    int M::*pb = &M::b; M m = { 1, 2 };
    std::printf("%d %d %d\n", (int)Same<decltype(m.*pb), int &>::value, (int)Same<decltype(M().*pb), int &&>::value, m.*pb);
    return 0;
}
