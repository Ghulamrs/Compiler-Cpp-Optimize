// -O2 makes an address the loop forms from its counter each turn a pointer it steps (cpp11 1.87); since 1.89 the value
// may sit in a register the body writes again - the pointer then takes a register of its own and the readers are
// renamed - two registers that hold one address share one pointer, and a stride that is a register shifted
// (`w[k * step]`: step, by 2) is shifted once before the loop. An integer butterfly over two arrays and two tables
// walked at a stride given at run time, in place, at every length from 2 to 64 and with the arrays apart and the
// same, so that what the stores change is read back as written.
#include <cstdio>

static void flies(int* re, int* im, const int* cw, const int* sw, int n) {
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
    static int re[64], im[64], cw[32], sw[32];
    for (int n = 2; n <= 64; n <<= 1) {
        for (int k = 0; k < 32; ++k) { cw[k] = (k % 3) - 1; sw[k] = (k % 5 == 0) ? 1 : 0; }
        for (int i = 0; i < 64; ++i) { re[i] = i * 7 - 100; im[i] = 50 - i * 3; }
        flies(re, im, cw, sw, n);
        unsigned sum = 0;
        for (int i = 0; i < 64; ++i) sum = sum * 31u + static_cast<unsigned>(re[i]) + 7u * static_cast<unsigned>(im[i]);
        std::printf("%2d %08x", n, sum);
        for (int i = 0; i < 64; ++i) { re[i] = i * 7 - 100; }
        flies(re, re, cw, sw, n);                       // the two arrays the same
        sum = 0;
        for (int i = 0; i < 64; ++i) sum = sum * 31u + static_cast<unsigned>(re[i]);
        std::printf(" %08x\n", sum);
    }
    return 0;
}
