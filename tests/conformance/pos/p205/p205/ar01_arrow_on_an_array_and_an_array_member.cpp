#include <cstdio>
struct P { int x; int y; };
struct Q { P in[2]; } q;
P a[3];
int main() {
    a->x = 5; (a + 1)->y = 7; q.in->x = 9;
    P (&r)[3] = a;
    std::printf("c7 %d %d %d %d\n", a->x, a[1].y, q.in[0].x, r->x + (q.in + 1)->y);
    return a->x - 5;
}
