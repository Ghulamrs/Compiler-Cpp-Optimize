// [expr.ass]/1 and [expr.pre.incr]/1: an assignment and a prefix `++` are lvalues naming their left operand -
// it is assigned again, incremented, its address taken, a reference bound to it.
#include <cstdio>

struct P { int x, y; };
static int g = 0;

int main() {
    int q = 0;
    (q = 1) = 2;                       std::printf("%d\n", q);
    (q += 1) += 5;                     std::printf("%d\n", q);
    ++ ++q;                            std::printf("%d\n", q);
    (++q)++;                           std::printf("%d\n", q);
    --(++q);                           std::printf("%d\n", q);
    int *p = &(q = 4);                 std::printf("%d %d\n", *p, p == &q);
    int *pi = &++q;                    std::printf("%d %d\n", *pi, pi == &q);
    int &r = (q *= 2) -= 3;            std::printf("%d %d\n", r, &r == &q);
    ((q = 1) = 2) = 3;                 std::printf("%d\n", q);
    int k = (q = 3) += 2;              std::printf("%d %d\n", k, q);
    P s = { 1, 2 };
    (s.x = 5) += s.y;                  std::printf("%d\n", s.x);
    ++ ++s.y;                          std::printf("%d\n", s.y);
    int a[3] = { 0, 0, 0 };
    (a[1] = 7) -= 2;                   std::printf("%d\n", a[1]);
    (g = 3) *= 4;                      std::printf("%d\n", g);
    double d = 1.5;
    (d += 1) *= 2;                     std::printf("%d\n", (int)d);
    P t = { 0, 0 };
    (t = s) = P{ 8, 9 };               std::printf("%d %d\n", t.x, t.y);
    return 0;
}
