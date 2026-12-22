// The C6747 at -O2: the body kept a pushed value in a callee-saved register its first walk had not counted, so one more
// pair was saved than the frame had room for, over the end of the array `ld`; the caller's registers came back as
// half a double.
#include <stdio.h>
#include <math.h>
static int gi[8] = { 3, -7, 11, 250, -32768, 65537, 0, 9 };
static long long gl[8] = { 1, -2, 4294967299LL, -99999999999LL, 7, 0, 123, -1 };
static double gd[8] = { 1.5, -2.25, 0.0, 1e3, -1e-3, 3.141592653589793, 100.0, -0.5 };
int positive(int);
static float mix(signed char p, short q) {
    int n, k, la[4];
    double ld[4];
    for (k = 0; k < 4; k++) { la[k] = gi[k + 2] + k; ld[k] = gd[k + 4] * 0.5; }
    n = 32768;
    p = (signed char)((int)(65535u * (unsigned)n ^ (unsigned)!q) & (gl[(unsigned)q % 8u] != 2 && p)) +
        ((ld[(unsigned)n % 4u] - ld[(unsigned)la[(unsigned)p % 4u] % 4u]) * 0.1 > fabs(ld[0]) ? n * 3 : 32768 | positive(gi[(unsigned)n % 8u] % 10007));
    return (float)(0.5f - (float)ld[(unsigned)q % 4u]);
}
int main() {
    int a, s1 = 11, s2 = 22, s3 = 33, s4 = 44, s5 = 55, s6 = 66;
    for (a = 0; a < 3; a++) {
        float r = mix((signed char)(a - 1), 1);
        printf("%d %d %d %d %d %d %d %d\n", a, (int)(r * 1000), s1, s2, s3, s4, s5, s6);
        s1 += a; s2 += s1; s3 += s2; s4 += s3; s5 += s4; s6 += s5;
    }
    return 0;
}
int positive(int x) { return x < 0 ? -x : x; }
