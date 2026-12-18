#include <cstdio>
#ifdef _MSC_VER
#define restrict __restrict
#define __restrict__ __restrict
#endif
static void add(short *restrict d, const short *restrict a, const short *__restrict b, int n) {
    for (int i = 0; i < n; i++) d[i] = (short)(a[i] + b[i]);
}
static int sum(int n, const int *__restrict__ p);
static int sum(int n, const int *__restrict__ p) { int s = 0; for (int i = 0; i < n; i++) s += p[i]; return s; }
static int first(int *restrict *restrict pp) { return **pp; }
static int proto(const int *restrict, int);
static int proto(const int *restrict p, int k) { return p[k]; }
int main() {
    short a[4] = {1, 2, 3, 4}, b[4] = {10, 20, 30, 40}, d[4];
    add(d, a, b, 4);
    int v[3] = {5, 6, 7};
    int *pv = v;
    int *restrict q = v;
    int *const restrict cq = v + 1;
    std::printf("c17 %d %d %d %d %d %d %d\n", d[0], d[3], sum(3, v), first(&pv), proto(v, 2), *q, *cq);
    return 0;
}
