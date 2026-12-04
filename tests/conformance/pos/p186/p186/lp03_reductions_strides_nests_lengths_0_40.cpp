// The other loops a pipeliner overlaps - reductions into one and two accumulators, a dot product, a running minimum
// with its index, strided reads and writes, a prefix sum into a second array, and loops nested with run-time bounds -
// each at every length from 0 to 40 (the electrical engineer's trial of 1.83). The lengths come from a volatile;
// every result is folded into one hash.
#include <cstdio>
#include <cstring>

static unsigned h;
template <class T> void mix(T v) {
    unsigned char b[sizeof(T)];
    std::memcpy(b, &v, sizeof v);
    for (std::size_t i = 0; i < sizeof v; i++) h = h * 31u + b[i];
}
static volatile int lengths[41] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22,
                                    23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40 };

template <class T> T sum(const T *x, int n) { T s = 0; for (int i = 0; i < n; ++i) s += x[i]; return s; }
template <class T> T sum2(const T *x, int n) {           // two accumulators, as a hand-unrolled kernel keeps them
    T a = 0, b = 0;
    int i = 0;
    for (; i + 1 < n; i += 2) { a += x[i]; b += x[i + 1]; }
    if (i < n) a += x[i];
    return a + b;
}
template <class T> T dot(const T *x, const T *y, int n) { T s = 0; for (int i = 0; i < n; ++i) s += x[i] * y[i]; return s; }
template <class T> int argmin(const T *x, int n) {
    int at = -1;
    T least = 0;
    for (int i = 0; i < n; ++i) if (at < 0 || x[i] < least) { least = x[i]; at = i; }
    return at;
}
template <class T> void strided(T *out, const T *in, int n, int stride) { for (int i = 0; i < n; ++i) out[i * stride] = in[i * stride] * 2 + 1; }
template <class T> void prefix(T *out, const T *in, int n) { T s = 0; for (int i = 0; i < n; ++i) { s += in[i]; out[i] = s; } }
template <class T> void matvec(T *out, const T *m, const T *v, int rows, int cols) {
    for (int r = 0; r < rows; ++r) { T s = 0; for (int c = 0; c < cols; ++c) s += m[r * cols + c] * v[c]; out[r] = s; }
}

template <class T> void kind(const char *name) {
    h = 0;
    T x[200], y[200], out[200];
    for (int i = 0; i < 200; ++i) { x[i] = static_cast<T>((i * 7) % 11 + 1); y[i] = static_cast<T>((i * 3) % 5 + 1); }
    for (int k = 0; k <= 40; ++k) {
        const int n = lengths[k];
        mix(sum(x, n)); mix(sum2(x, n)); mix(dot(x, y, n)); mix(argmin(y + 3, n));
        for (int s = 1; s <= 4; ++s) {
            std::memset(out, 0, sizeof out);
            strided(out, x, n, s);
            for (int i = 0; i < 4 * n; ++i) mix(out[i]);
        }
        prefix(out, x, n);
        for (int i = 0; i < n; ++i) mix(out[i]);
        const int rows = n % 7, cols = n / 6;
        matvec(out, x, y, rows, cols);
        for (int r = 0; r < rows; ++r) mix(out[r]);
    }
    std::printf("%-9s %08X\n", name, h);
}

int main() {
    kind<int>("int");
    kind<short>("short");
    kind<unsigned>("unsigned");
    kind<long long>("long long");
    kind<float>("float");
    kind<double>("double");
    return 0;
}
