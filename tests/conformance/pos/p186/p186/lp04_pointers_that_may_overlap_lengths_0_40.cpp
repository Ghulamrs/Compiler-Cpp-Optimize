// Loops over two or three pointers the compiler cannot tell apart - one array passed twice at an offset that is only
// known when the program runs - so the order of every load and store is the order written. Each offset from -4 to 4
// and every length from 0 to 40 (the electrical engineer's trial of 1.83). The arrays are reached through a volatile
// pointer, so nothing can see they are one; each result is hashed.
#include <cstdio>
#include <cstring>

static unsigned h;
template <class T> void mixAll(const T *p, int count) {
    const unsigned char *b = reinterpret_cast<const unsigned char *>(p);
    for (std::size_t i = 0; i < count * sizeof(T); i++) h = h * 31u + b[i];
}
static volatile int lengths[41] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22,
                                    23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40 };

template <class T> void copy(T *dst, const T *src, int n) { for (int i = 0; i < n; ++i) dst[i] = src[i]; }
template <class T> void add(T *a, const T *b, const T *c, int n) { for (int i = 0; i < n; ++i) a[i] = b[i] + c[i]; }
// y less half of x: bounded however the two overlap, where y + 2x would grow past every type along a chain
template <class T> void axpyHalf(T *y, const T *x, T k, int n) { for (int i = 0; i < n; ++i) y[i] = static_cast<T>(y[i] - x[i] / k); }
template <class T> void swapRuns(T *a, T *b, int n) { for (int i = 0; i < n; ++i) { T t = a[i]; a[i] = b[i]; b[i] = t; } }

template <class T> void kind(const char *name) {
    h = 0;
    T store[64];
    T *volatile base = store + 12;
    for (int k = 0; k <= 40; ++k) {
        const int n = lengths[k];
        for (int off = -4; off <= 4; ++off) {
            for (int i = 0; i < 64; ++i) store[i] = static_cast<T>(i % 9 + 1);
            copy(base + off, base, n);
            mixAll(store, 64);
            for (int i = 0; i < 64; ++i) store[i] = static_cast<T>(i % 9 + 1);
            add(base, base + off, base - off, n);
            mixAll(store, 64);
            for (int i = 0; i < 64; ++i) store[i] = static_cast<T>(i % 9 + 1);
            axpyHalf(base, base + off, static_cast<T>(2), n);
            mixAll(store, 64);
            for (int i = 0; i < 64; ++i) store[i] = static_cast<T>(i % 9 + 1);
            swapRuns(base, base + off, n);
            mixAll(store, 64);
        }
    }
    std::printf("%-9s %08X\n", name, h);
}

int main() {
    kind<int>("int");
    kind<short>("short");
    kind<signed char>("schar");
    kind<long long>("long long");
    kind<float>("float");
    kind<double>("double");
    return 0;
}
