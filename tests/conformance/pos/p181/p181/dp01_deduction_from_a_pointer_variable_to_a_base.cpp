// [temp.deduct.call]/2 and /4: an lvalue argument's type is its type for a parameter that is no reference, and a
// parameter `const B<T> *` deduces from a pointer to a class derived from a B<T>. Until 1.81 only `&x` (a prvalue)
// reached the base; a pointer variable failed deduction, and an overload taking `...` was chosen without a word.
#include <cstdio>

template <class T> struct E { int tag() const { return 1; } };
template <class T> int f(const E<T> *, T *) { return 1; }
inline int f(...) { return 0; }
template <class T> int g(E<T> *p) { return p->tag() + 10; }
inline int g(...) { return 0; }
template <class T, class U> int h(const E<T> *, const E<U> *) { return 2; }
inline int h(...) { return 0; }

struct D : E<D> {};
struct N : D {};

int main() {
    D x;
    D *p = &x;
    D *const cp = &x;
    N n;
    N *np = &n;
    const D *kp = &x;
    int byAddress = f(&x, &x);
    int byVariable = f(p, p);
    int byConst = f(cp, cp);
    int deeper = g(np);
    int constArg = f(kp, p);
    int two = h(p, np);
    std::printf("%d %d %d %d %d %d\n", byAddress, byVariable, byConst, deeper, constArg, two);
    return byAddress == 1 && byVariable == 1 && byConst == 1 && deeper == 11 && constArg == 1 && two == 2 ? 0 : 1;
}
