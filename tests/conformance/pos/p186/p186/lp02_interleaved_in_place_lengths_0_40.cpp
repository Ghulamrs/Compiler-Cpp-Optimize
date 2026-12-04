// In-place filters over interleaved channels - stereo L/R, I/Q pairs, three-phase samples, four sensors - where each
// channel reads its own sample one frame back: x[i] from x[i - C], C the channel count. Run at every frame count from
// 0 to 40 (the electrical engineer's trial of 1.83 found a feedback comb in place over I/Q pairs wrong in 59 of 62
// samples at -O2 on the C6747). Each result is compared with the same filter written one sample at a time with the
// previous values held in locals, which no pipeliner can reorder, and the frame counts that differ are counted.
#include <cstdio>

static volatile int frames[41] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22,
                                   23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40 };

template <int C, class T> void comb(T *x, int n, T a) { for (int i = C; i < C * n; ++i) x[i] += a * x[i - C]; }
template <int C, class T> void leaky(T *x, int n) { for (int i = C; i < C * n; ++i) x[i] = x[i] - x[i - C] / 2; }
template <int C> void accumulate(int *x, int n) { for (int i = C; i < C * n; ++i) x[i] += x[i - C]; }

// the same, a sample at a time, the channels' previous outputs in locals
template <int C, class T> void combRef(T *x, int n, T a) {
    T last[C];
    for (int c = 0; c < C; ++c) last[c] = n > 0 ? x[c] : T(0);
    for (int i = C; i < C * n; ++i) { T v = x[i] + a * last[i % C]; x[i] = v; last[i % C] = v; }
}
template <int C, class T> void leakyRef(T *x, int n) {
    T last[C];
    for (int c = 0; c < C; ++c) last[c] = n > 0 ? x[c] : T(0);
    for (int i = C; i < C * n; ++i) { T v = x[i] - last[i % C] / 2; x[i] = v; last[i % C] = v; }
}
template <int C> void accumulateRef(int *x, int n) {
    int last[C];
    for (int c = 0; c < C; ++c) last[c] = n > 0 ? x[c] : 0;
    for (int i = C; i < C * n; ++i) { int v = x[i] + last[i % C]; x[i] = v; last[i % C] = v; }
}

template <class T> void signal(T *x) { for (int i = 0; i < 4 * 41; ++i) x[i] = static_cast<T>((i % 2 == 0 ? 1 : -1) * (i % 5 + 1)); }
template <class T> bool same(const T *a, const T *b) { for (int i = 0; i < 4 * 41; ++i) if (a[i] != b[i]) return false; return true; }

template <int C> void channels() {
    int wrongComb = 0, wrongLeaky = 0, wrongAcc = 0, wrongDouble = 0;
    for (int k = 0; k <= 40; ++k) {
        const int n = frames[k];
        float x[4 * 41], r[4 * 41];
        signal(x); signal(r); comb<C>(x, n, 0.5f); combRef<C>(r, n, 0.5f); if (!same(x, r)) wrongComb++;
        signal(x); signal(r); leaky<C>(x, n); leakyRef<C>(r, n); if (!same(x, r)) wrongLeaky++;
        int a[4 * 41], b[4 * 41];
        signal(a); signal(b); accumulate<C>(a, n); accumulateRef<C>(b, n); if (!same(a, b)) wrongAcc++;
        double d[4 * 41], e[4 * 41];
        signal(d); signal(e); comb<C>(d, n, 0.25); combRef<C>(e, n, 0.25); if (!same(d, e)) wrongDouble++;
    }
    std::printf("%d channels: frame counts wrong of 41 - comb %d, leaky %d, accumulate %d, double comb %d\n", C,
                wrongComb, wrongLeaky, wrongAcc, wrongDouble);
}

int main() {
    channels<1>(); channels<2>(); channels<3>(); channels<4>();
    return 0;
}
