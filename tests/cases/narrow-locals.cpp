// Locals of one and two bytes held in registers beside the others: stored from a wider value and read back widened by
// their own type, more of them than there are registers, across calls and an address taken; a counter stepped in place;
// shifts by a constant.
extern "C" int printf(const char *, ...);
static int values[8] = { 5, -130, 300, 65535, -40000, 127, 128, 70000 };
template <class T> static T choose(bool c, T a, T b) { return c ? a : b; }
static char low(int v) { return (char)(v & 0x7f); }
static int calls = 0;
static int counted(int v) { calls += v & 3; return v - 1; }
static void twice(short *p) { *p = (short)(*p * 2); }
static int narrowed() {
    int sum = 0;
    for (int i = 0; i < 8; i++) {
        signed char a = (signed char)values[i];
        unsigned char b = (unsigned char)values[i];
        short c = (short)values[i];
        unsigned short d = (unsigned short)values[i];
        bool e = values[i] > 200;
        sum = sum * 3 + a + b + c + d + e;
        a = (signed char)(a + b);
        if (a < c) d = (unsigned short)(d + a);
        sum ^= choose(e, (int)a, (int)d) + low(c);
    }
    return sum;
}
static int crowded(int x) {
    char a = (char)x, b = (char)(x + 1), c = (char)(x + 2), d = (char)(x + 3);
    short e = (short)(x * 5), f = (short)(x * 7), g = (short)(x * 9), h = (short)(x * 11);
    bool p = x > 3, q = x < 9, r = (x & 1) != 0;
    int s = 1, t = 2, u = 3, v = 4;
    for (char i = 0; i < 20; i++) {
        a = (char)(a + b); b = (char)(b ^ c); c = (char)(c + i); d = (char)(d - a);
        e = (short)(e + f); f = (short)(f - g); g = (short)(g ^ h); h = (short)(h + d);
        p = q != r; q = a > c; r = e > g;
        s += p ? a : e; t += counted(b) + q; u ^= f + (h >> 3); v = v * 3 + (r ? d : g);
        if (i == 11) twice(&e);
    }
    return s + t * 3 + u * 5 + v * 7 + a + b + c + d + e + f + g + h + p + q + r;
}
static unsigned shifted(unsigned v, int w, long long z) {
    unsigned s = 0;
    for (int i = 0; i < 40; i++) s = (s >> 1) + (v << 3) + (unsigned)(w >> 4) + (unsigned)(z >> 33) + (v >> 31) + (unsigned)(w << 0) + (unsigned)i;
    return s;
}
int main() {
    const int one = narrowed();
    printf("%d\n", one);
    for (int x = -3; x < 12; x += 5) {
        const int two = crowded(x);
        printf("%d\n", two);
    }
    printf("%d %u\n", calls, shifted(0x90000001u, -12345, -98765432109876LL));
    return 0;
}
