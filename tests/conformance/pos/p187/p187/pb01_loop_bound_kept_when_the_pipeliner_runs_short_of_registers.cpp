// The pipeliner gives a value that lives across several overlapped turns a copy per turn, from the registers the loop
// does not use - and since 1.87 from the names its own renaming left unused as well. The loop's bound is read by the
// compare alone, which is no line of the body, so it counted as left unused: a butterfly loop that needs many copies
// took the bound's register for one, and the loop's own test then compared the counter with a copy - turns run past
// the end of the arrays. In 1.88 this needed a loop that overlapped that deeply; 1.89's butterflies are one. A bit
// reversal and the butterflies in one function, as an FFT has them, in integers, at every size from 4 to 128.
#include <cstdio>

static void transform(int* re, int* im, const int* cw, const int* sw, int n) {
    for (int i = 1, j = 0; i < n; ++i) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { int t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (int len = 2; len <= n; len <<= 1) {
        int step = n / len;
        for (int i = 0; i < n; i += len)
            for (int k = 0; k < len / 2; ++k) {
                int c = cw[k * step], s = sw[k * step];
                int a = i + k, b = i + k + len / 2;
                int tr = re[b] * c + im[b] * s, ti = im[b] * c - re[b] * s;
                re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti;
            }
    }
}

int main() {
    static int re[128], im[128], cw[64], sw[64];
    for (int n = 4; n <= 128; n <<= 1) {
        for (int k = 0; k < 64; ++k) { cw[k] = (k % 3) - 1; sw[k] = (k % 5 == 0) ? 1 : 0; }
        for (int i = 0; i < 128; ++i) { re[i] = i * 7 - 100; im[i] = 50 - i * 3; }
        transform(re, im, cw, sw, n);
        unsigned sum = 0;
        for (int i = 0; i < 128; ++i) sum = sum * 31u + static_cast<unsigned>(re[i]) + 7u * static_cast<unsigned>(im[i]);
        std::printf("%3d %08x\n", n, sum);
    }
    return 0;
}
