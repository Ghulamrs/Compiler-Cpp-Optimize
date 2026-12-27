// Loops taken several elements at a time at -O2: every count, elements stored over what is read, narrow elements,
// values read once, and arms and small functions within the loop. Each loop is held to one that goes an element at a
// time, its counter being volatile.
extern "C" int printf(const char *, ...);
extern "C" int abs(int);
static int wrong = 0, loops = 0;
static int ia[48], ib[48], ic[48]; static short sa[48], sb[48]; static unsigned char ua[48], ub[48];
static float fa[48], fb[48]; static double da[48], db[48]; static int k = 3;
static void fill() {
    unsigned r = 12345u;
    for (volatile int i = 0; i < 48; ++i) {
        r = r * 1103515245u + 12345u;
        const int v = (int)(r >> 8);
        ia[i] = v; ib[i] = v % 1000 - 500; ic[i] = -v; sa[i] = (short)v; sb[i] = (short)(v >> 7); ua[i] = (unsigned char)v; ub[i] = (unsigned char)(v >> 5);
        fa[i] = (float)(v % 512) / 8.0f; fb[i] = (float)(v % 77) - 30.0f; da[i] = (double)(v % 4096) / 16.0; db[i] = (double)(v % 99) + 0.5;
    }
}
static unsigned hash() {
    unsigned h = 2166136261u;
    for (volatile int i = 0; i < 48; ++i) {
        h = (h ^ (unsigned)ia[i]) * 16777619u; h = (h ^ (unsigned)(sa[i] & 0xffff)) * 16777619u; h = (h ^ ua[i]) * 16777619u;
        h = (h ^ (unsigned)(int)(fa[i] * 64.0f)) * 16777619u; h = (h ^ (unsigned)(int)(da[i] * 64.0)) * 16777619u;
    }
    return h;
}
static int larger(int a, int b) { return a > b ? a : b; }
static int within(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static unsigned lesser(unsigned a, unsigned b) { return a < b ? a : b; }
static float blend(float a, float b) { return a * 0.5f + b; }
#define SHAPE(name, body) \
    static unsigned name(int n, int *p, const int *q) { unsigned s = 0; for (int i = 0; i < n; i++) body; (void)p; (void)q; return s; } \
    static unsigned name##_one(int n, int *p, const int *q) { unsigned s = 0; for (volatile int j = 0; j < n; j++) { const int i = j; body; } (void)p; (void)q; return s; }
SHAPE(copies, p[i] = q[i])
SHAPE(adds, p[i] += q[i] * k)
SHAPE(shifts, ia[i] = ((ib[i] << 3) ^ (ic[i] >> 5)) - i % 1)
SHAPE(arms, ia[i] = ib[i] < 0 ? -ib[i] : ib[i] + ic[i + 1])
SHAPE(calls, ia[i] = larger(ib[i], abs(ic[i])))
SHAPE(clamps, s += (unsigned)(within(ib[i], -200, 300) - larger(ia[i], ib[i + 1])))
SHAPE(unsigneds, ia[i] = (int)lesser((unsigned)ia[i], (unsigned)ic[i]))
SHAPE(shorts, s += (unsigned)(sa[i] * sb[i] >> 4))
SHAPE(bytes, s += (unsigned)abs(ua[i] - ub[i]))
SHAPE(moved, sa[i + 1] = sb[i])
SHAPE(over, sa[i + 1] = sa[i])
SHAPE(back, ia[i] = ia[i + 1] + ia[i])
SHAPE(clears, ua[i] = 7)
SHAPE(singles, fa[i] = blend(fa[i], fb[i]) - 1.5f)
SHAPE(doubles, da[i] = -da[i] / 4.0 + db[i])
SHAPE(cell, ia[i] = ib[i] + ia[9])
typedef unsigned (*Loop)(int, int *, const int *);
static void check(const char *name, Loop many, Loop one) {
    for (volatile int n = 0; n < 40; n += n < 9 ? 1 : 4) {
        for (volatile int by = 1; by < 5; ++by) {
            ++loops;
            fill();
            const unsigned a = many(n, ia + by, ia + 2), x = hash();
            fill();
            const unsigned b = one(n, ia + by, ia + 2), y = hash();
            if (a != b || x != y) { if (wrong++ < 5) printf("%s at %d, %d\n", name, (int)n, (int)by); }
        }
    }
}
#define CHECK(name) check(#name, name, name##_one)
int main() {
    CHECK(copies); CHECK(adds); CHECK(shifts); CHECK(arms); CHECK(calls); CHECK(clamps); CHECK(unsigneds); CHECK(shorts); CHECK(bytes);
    CHECK(moved); CHECK(over); CHECK(back); CHECK(clears); CHECK(singles); CHECK(doubles); CHECK(cell);
    printf("%d loops, %d wrong\n", loops, wrong);
    return 0;
}
