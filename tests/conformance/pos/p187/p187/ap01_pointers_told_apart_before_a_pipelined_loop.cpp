// -O2's pipeliner orders a store through one pointer against a load through another only where the text shows that
// they may meet; where it cannot tell - two pointers a function was given - cpp11 1.89 tests, before the overlapped
// loop, that the ranges the two sweep over all its turns do not meet, and runs the loop as written where they do.
// Each loop here is run with its buffers apart, the same, and overlapping by every distance from 40 elements behind
// to 40 ahead - where a turn reads what an earlier one wrote, or would have written - forwards and backwards, at a
// stride given at run time, and at lengths that leave the kernel unentered, entered once and entered many times.
#include <cstdio>

static void mix(unsigned* y, const unsigned* a, const unsigned* b, int n) {
    for (int i = 0; i < n; ++i) y[i] = a[i] * 3u + b[i] + 1u;
}
static void backwards(unsigned* y, const unsigned* a, int n) {
    for (int i = 0; i < n; ++i) y[n - 1 - i] = a[i] * 5u + static_cast<unsigned>(i);
}
static void strided(unsigned* y, const unsigned* a, int n, int step) {
    for (int i = 0; i < n; ++i) y[i] = a[i * step] * 7u - y[i];
}
static void twice(unsigned* p, unsigned* q, const unsigned* a, int n) {
    for (int i = 0; i < n; ++i) { p[i] = a[i] + q[i]; q[i] = a[i] ^ p[i]; }
}

static unsigned buf[400];
static void fill() { for (int i = 0; i < 400; ++i) buf[i] = 1000u + 37u * static_cast<unsigned>(i) * static_cast<unsigned>(i); }
static unsigned sum() { unsigned s = 0; for (int i = 0; i < 400; ++i) s = s * 31u + buf[i]; return s; }

int main() {
    static const int lengths[] = { 0, 1, 2, 3, 5, 8, 13, 30, 61 };
    for (int li = 0; li < 9; ++li) {
        const int n = lengths[li];
        unsigned all = 0;
        for (int d = -40; d <= 40; ++d) {
            fill(); mix(buf + 150 + d, buf + 150, buf + 260, n); all = all * 17u + sum();
            fill(); mix(buf + 150, buf + 150 + d, buf + 150 - d, n); all = all * 17u + sum();
            fill(); backwards(buf + 150 + d, buf + 150, n); all = all * 17u + sum();
            fill(); strided(buf + 150 + d, buf + 150, n, 1 + (d & 3)); all = all * 17u + sum();
            fill(); twice(buf + 150 + d, buf + 150, buf + 150 - d, n); all = all * 17u + sum();
        }
        std::printf("%2d %08x\n", n, all);
    }
    return 0;
}
