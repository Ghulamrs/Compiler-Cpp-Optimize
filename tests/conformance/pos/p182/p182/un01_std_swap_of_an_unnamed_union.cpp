// [dcl.typedef]/9: a typedef gives an unnamed class a name for linkage only where the typedef declaration defines
// the class. Until 1.82 any typedef of one did - `typedef T type;` in a template instantiated with an unnamed union -
// and the union's name came to hold a specialization over the union itself: std::swap of a member of unnamed union
// type ran for a minute and ended in a stack overflow.
#include <cstdio>
#include <utility>

struct V {
    union { int i; double d; } u;
    struct { int a, b; } pair;
};

template <class T> struct Same { typedef T type; };
template <class T> typename Same<T>::type copyOf(const T &t) { return t; }

typedef struct { int x; } Named;   // this one is named by the typedef

int main() {
    V a, b;
    a.u.i = 1;
    b.u.i = 2;
    a.pair.a = 3; a.pair.b = 4;
    b.pair.a = 5; b.pair.b = 6;
    std::swap(a.u, b.u);
    std::swap(a.pair, b.pair);
    Same<decltype(a.u)>::type c = copyOf(a.u);
    Named n;
    n.x = 9;
    Named m = copyOf(n);
    std::printf("%d %d %d %d %d %d\n", a.u.i, b.u.i, a.pair.a + a.pair.b, b.pair.b, c.i, m.x);
    return 0;
}
