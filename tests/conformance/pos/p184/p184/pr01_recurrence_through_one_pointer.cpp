// A loop that writes y[i] and reads y[i - d] through the same pointer reads what the loop wrote d turns before.
// Until 1.84 the C6000 pipeliner kept the memory order of one turn and the next only, so at -O2 on the C6747 a
// distance of 2 to 4 read the array as it was before the loop (the electrical engineer's trial of 1.83: a feedback
// comb run in place over interleaved I/Q samples was wrong in 59 of 62 of them). Distances 1 to 5, forward and
// backward, as the trial's sweep had them, kept small so that no type overflows; a sum of what each loop left is
// printed, the same on every target.
#include <cstdio>

template <class T> T sumOf(const T *y, int n) { T s = 0; for (int i = 0; i < n; ++i) s += y[i]; return s; }

template <class T> void backward(T *y, int n, int d) { for (int i = d; i < n; ++i) y[i] = (y[i - d] + y[i]) / 2 + 1; }
template <class T> void forward(T *y, int n, int d) { for (int i = n - 1 - d; i >= 0; --i) y[i] = (y[i + d] + y[i]) / 2 + 3; }

static void halve2(float *y, int n) { for (int i = 2; i < n; ++i) y[i] = y[i - 2] * 0.5f; }

static void combIQ(float *iq, int frames, float a) {
    for (int i = 2; i < 2 * frames; ++i) iq[i] += a * iq[i - 2];
}

template <class T> void sweep(const char *name) {
    for (int d = 1; d <= 5; ++d) {
        T b[24], f[24];
        for (int i = 0; i < 24; ++i) { b[i] = static_cast<T>(i % 5 + 1); f[i] = static_cast<T>(i % 7 + 1); }
        backward(b, 24, d);
        forward(f, 24, d);
        // scaled to whole numbers, so that no printf rounds a half differently
        std::printf("%s d=%d %lld %lld\n", name, d, static_cast<long long>(static_cast<double>(sumOf(b, 24)) * 1024),
                    static_cast<long long>(static_cast<double>(sumOf(f, 24)) * 1024));
    }
}

int main() {
    float y[12];
    for (int i = 0; i < 12; ++i) y[i] = float(i + 1);
    halve2(y, 12);
    std::printf("y =");
    for (int i = 0; i < 12; ++i) std::printf(" %g", y[i]);
    std::printf("\n");

    const int F = 32;
    float iq[2 * F], want[2 * F];
    for (int i = 0; i < 2 * F; ++i) iq[i] = want[i] = (i % 2 == 0 ? 1.0f : -1.0f) * float(i % 5) / 4.0f;
    for (int i = 2; i < 2 * F; ++i) want[i] += 0.5f * want[i - 2];     // the same comb, one turn at a time
    combIQ(iq, F, 0.5f);
    int wrong = 0;
    for (int i = 0; i < 2 * F; ++i) if (iq[i] != want[i]) wrong++;
    std::printf("comb in place: %d of %d wrong\n", wrong, 2 * F - 2);

    sweep<int>("int");
    sweep<short>("short");
    sweep<float>("float");
    sweep<double>("double");
    sweep<long long>("long long");
    return wrong == 0 ? 0 : 1;
}
