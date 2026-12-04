// A FIR whose input is read as x[i + k]: cpp11 1.86's -O2 makes x + (i + k)*4 a pointer stepped by an ADD at the end of
// each turn, and pipelines the loop. The kernel runs whole rounds of turns and the original loop the rest, from where
// the kernel left off - so the pointer, carried from turn to turn, must end the kernel in its own register though
// nothing after the loop reads it (the electrical engineer's loop_tripcounts printed another hash: the remainder read
// the elements again from the start). Every tap count from 1 to 33 and every length from 0 to 9, hashed.
#include <cstdio>
#include <cstring>

static unsigned h;
static void mix(float f) {
    unsigned u;
    std::memcpy(&u, &f, sizeof u);
    h = h * 31u + u;
}
static float x[64], c[40], y[16];

static void fir(const float *c, const float *x, float *y, int n, int taps) {
    for (int i = 0; i < n; ++i) {
        float acc = 0;
        for (int k = 0; k < taps; ++k) acc += c[k] * x[i + k];
        y[i] = acc;
    }
}
// The same with the pointer stepped in the source, and an index stepped by the stride.
static unsigned strided(const short *s, int n, int stride) {
    unsigned v = 0;
    for (int i = 0; i < n; i += stride) v = v * 31u + static_cast<unsigned short>(s[i]);
    return v;
}
static float walk(const float *p, int n) {
    float s = 0;
    for (int i = 0; i < n; ++i) { s += *p * 0.5f; p += 2; }
    return s;
}

int main() {
    for (int i = 0; i < 64; ++i) x[i] = static_cast<float>((i * 37) % 23) * 0.125f - 1.0f;
    for (int k = 0; k < 40; ++k) c[k] = static_cast<float>((k * 11) % 17) * 0.0625f;
    for (int taps = 1; taps <= 33; ++taps)
        for (int n = 0; n <= 9; ++n) {
            std::memset(y, 0, sizeof y);
            fir(c, x, y, n, taps);
            for (int i = 0; i < 10; ++i) mix(y[i]);
        }
    std::printf("fir     %08X\n", h);
    short s[64];
    for (int i = 0; i < 64; ++i) s[i] = static_cast<short>((i * 4099) % 2048 - 1024);
    h = 0;
    for (int n = 0; n <= 40; ++n) for (int st = 1; st <= 5; ++st) h = h * 31u + strided(s, n, st);
    std::printf("strided %08X\n", h);
    h = 0;
    for (int n = 0; n <= 30; ++n) mix(walk(x + (n & 3), n));
    std::printf("walk    %08X\n", h);
    return 0;
}
