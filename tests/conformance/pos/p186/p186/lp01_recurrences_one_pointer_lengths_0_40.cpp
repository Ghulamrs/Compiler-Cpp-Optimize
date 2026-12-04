// Loops that write y[i] and read y[i - D] or y[i + D] through the same pointer, D a constant from 1 to 8, each run at
// every length from 0 to 40 (the electrical engineer's trial of 1.83: "run the suite's programs at -O2 on tms6747
// with trip counts 0..40 - the suite did not catch a fault that eight lines of loop show"). A pipeliner that lets a
// load pass the store D turns before it reads the array as it was; each loop's result is hashed by its bits, so
// any element read too early shows. The lengths come from a volatile, so no loop is unrolled to its count.
#include <cstdio>
#include <cstring>

static unsigned h;
static void mix(const void *p, std::size_t bytes) {
    const unsigned char *b = static_cast<const unsigned char *>(p);
    for (std::size_t i = 0; i < bytes; i++) h = h * 31u + b[i];
}
static volatile int lengths[41] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22,
                                    23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40 };

// backward: y[i] from y[i - D], the value this loop wrote D turns ago
template <int D, class T> void backAdd(T *y, int n) { for (int i = D; i < n; ++i) y[i] = static_cast<T>((y[i - D] + y[i]) / 2 + 1); }
template <int D, class T> void backMul(T *y, int n) { for (int i = D; i < n; ++i) y[i] = static_cast<T>(y[i - D] * 3u + 1u); }
template <int D, class T> void backScale(T *y, int n) { for (int i = D; i < n; ++i) y[i] = y[i - D] * T(0.5) + y[i]; }
// forward: y[i] from y[i + D], the value this loop wrote D turns ago walking down
template <int D, class T> void fwdAdd(T *y, int n) { for (int i = n - 1 - D; i >= 0; --i) y[i] = static_cast<T>((y[i + D] + y[i]) / 2 + 3); }
template <int D, class T> void fwdScale(T *y, int n) { for (int i = n - 1 - D; i >= 0; --i) y[i] = y[i + D] * T(0.25) + y[i]; }

template <class T> void fill(T *y) { for (int i = 0; i < 48; ++i) y[i] = static_cast<T>(i % 7 + 1); }

template <int D, class T> void integer(const char *name) {
    h = 0;
    for (int k = 0; k <= 40; ++k) {
        const int n = lengths[k];
        T y[48];
        fill(y); backAdd<D>(y, n); mix(y, sizeof y);
        fill(y); fwdAdd<D>(y, n); mix(y, sizeof y);
    }
    std::printf("%-9s D=%d add %08X\n", name, D, h);
}
template <int D, class T> void wrapping(const char *name) {
    h = 0;
    for (int k = 0; k <= 40; ++k) {
        const int n = lengths[k];
        T y[48];
        fill(y); backMul<D>(y, n); mix(y, sizeof y);
    }
    std::printf("%-9s D=%d mul %08X\n", name, D, h);
}
template <int D, class T> void floating(const char *name) {
    h = 0;
    for (int k = 0; k <= 40; ++k) {
        const int n = lengths[k];
        T y[48];
        fill(y); backScale<D>(y, n); mix(y, sizeof y);
        fill(y); fwdScale<D>(y, n); mix(y, sizeof y);
    }
    std::printf("%-9s D=%d scale %08X\n", name, D, h);
}

template <int D> void distance() {
    integer<D, int>("int");
    integer<D, short>("short");
    integer<D, signed char>("schar");
    integer<D, long long>("long long");
    wrapping<D, unsigned>("unsigned");
    wrapping<D, unsigned short>("ushort");
    wrapping<D, unsigned long long>("ull");
    floating<D, float>("float");
    floating<D, double>("double");
}

int main() {
    distance<1>(); distance<2>(); distance<3>(); distance<4>();
    distance<5>(); distance<6>(); distance<7>(); distance<8>();
    return 0;
}
