// cpp11 2.2 (Fable 5.2's review of 2026-12-15): a constructor template inherited through two using-declarations is a
// candidate ([class.inhctor]/1) - E(7L) found no constructor in 2.1. The expected output is cl's.
#include <cstdio>
struct CT { double v; template <class T> CT(T x) : v(x) {} CT(int a, int b) : v(a + b) {} };
struct DCT : CT { using CT::CT; };
struct E : DCT { using DCT::DCT; };
int main() {
    E e(7L);
    E f(2.5);
    E g(1, 2);
    DCT d(1.5);
    std::printf("%g %g %g %g\n", e.v, f.v, g.v, d.v);
    return 0;
}
