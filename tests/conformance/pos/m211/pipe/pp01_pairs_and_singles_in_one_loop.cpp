/* Loops that keep a double, a float, a long long and an int at once - pairs and single registers side by side in
   the C6747's pipelined loops. Every line as cl /Od prints it. */
#include <stdio.h>
#include <string.h>
typedef unsigned long u32;
typedef long long i64;
#define N 37
static double D[N + 4], E[N + 4];
static float F[N + 4], G[N + 4];
static int I[N + 4], J[N + 4];
static i64 Q[N + 4];
static short S[N + 4];
double ks = 1.25; float kf = 0.75f; int ki = 3; i64 kq = 1000003;
static u32 h;
static void mix(u32 v) { h = (h ^ v) * 16777619UL; h ^= h >> 13; }

#define LOOP(name, body) static void name(int n) { int i; for (i = 0; i < n; i++) { body } }
LOOP(m01, D[i] = D[i] * ks + (double)F[i]; F[i] = F[i] * kf + (float)i;)
LOOP(m02, F[i] = F[i] * kf + (float)i; D[i] = D[i] * ks + (double)F[i];)
LOOP(m03, D[i] = E[i] + D[i]; I[i] = I[i] * ki + i;)
LOOP(m04, I[i] = (int)(D[i] * 0.5); D[i] = D[i] - (double)I[i]; F[i] = (float)I[i] + F[i];)
LOOP(m05, Q[i] = Q[i] * kq + (i64)I[i]; I[i] = I[i] ^ (int)(Q[i] >> 7);)
LOOP(m06, D[i] = (double)Q[i] * 0.001 + D[i]; Q[i] = Q[i] + (i64)i; F[i] = F[i] - (float)S[i];)
LOOP(m07, E[i] = D[i] * D[i] - E[i] * ks; G[i] = F[i] * F[i] - G[i] * kf; J[i] = I[i] * I[i] - J[i] * ki;)
LOOP(m08, D[i + 1] = D[i] * 0.5 + (double)F[i]; F[i + 1] = F[i] * 0.5f + (float)D[i];)
LOOP(m09, if (D[i] < 0.0) D[i] = -D[i]; if (F[i] < 0.0f) F[i] = -F[i]; if (I[i] < 0) I[i] = -I[i];)
LOOP(m10, D[i] = (double)(F[i] + G[i]) + (double)(I[i] + J[i]); S[i] = (short)(S[i] + I[i]);)
LOOP(m11, E[i] = (D[i] + E[i]) * (D[i] - E[i]); F[i] = (float)E[i] * 0.125f; Q[i] = (i64)E[i];)
LOOP(m12, G[i] = (float)(D[i] * (double)G[i]); D[i] = (double)G[i] + ks; E[i] = D[i] * (double)F[i];)
LOOP(m13, F[i] = (float)D[i]; G[i] = (float)E[i] + F[i]; D[i] = (double)G[i] * ks;)
LOOP(m14, Q[i] = (i64)D[i] + Q[i]; J[i] = (int)F[i] + (int)Q[i]; D[i] = D[i] + 1.0;)
static void r01(int n) { int i; double s = 0.0; float t = 0.0f; for (i = 0; i < n; i++) { s += D[i] * (double)F[i]; t += F[i]; } D[N] = s; F[N] = t; }
static void r02(int n) { int i; double s = 0.0; i64 q = 0; int k = 0; for (i = 0; i < n; i++) { s += D[i]; q += Q[i] * (i64)I[i]; k += I[i]; } D[N] = s; Q[N] = q; I[N] = k; }
static void r03(int n) { int i; float m = F[0]; double x = D[0]; for (i = 1; i < n; i++) { if (F[i] > m) m = F[i]; if (D[i] < x) x = D[i]; } F[N] = m; D[N] = x; }
static void r04(int n) { int i; double a = 1.0; float b = 2.0f; for (i = 0; i < n; i++) { a = a * 0.5 + D[i]; b = b * 0.5f + (float)a; E[i] = a; G[i] = b; } }

static void fill(void) {
    int i; u32 x = 2463534242UL;
    for (i = 0; i < N + 4; i++) {
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        D[i] = (double)((int)(x & 0xfff) - 2048) / 32.0; E[i] = (double)((int)(x >> 12 & 0xfff) - 2048) / 64.0;
        F[i] = (float)((int)(x >> 3 & 0x3ff) - 512) / 16.0f; G[i] = (float)((int)(x >> 20 & 0x3ff) - 512) / 8.0f;
        I[i] = (int)(x >> 7 & 0xff) - 128; J[i] = (int)(x >> 15 & 0xff) - 128; Q[i] = (i64)(x >> 9 & 0xffff); S[i] = (short)((int)(x >> 5 & 0x1ff) - 256);
    }
}
static void sum(void) {
    int i; u32 w[2];
    for (i = 0; i < N + 4; i++) {
        memcpy(w, &D[i], 8); mix(w[0]); mix(w[1]); memcpy(w, &E[i], 8); mix(w[0]); mix(w[1]);
        memcpy(w, &F[i], 4); mix(w[0]); memcpy(w, &G[i], 4); mix(w[0]);
        mix((u32)I[i]); mix((u32)J[i]); mix((u32)Q[i]); mix((u32)(Q[i] >> 32)); mix((u32)S[i]);
    }
}
static void run(const char *name, void (*f)(int)) {
    static const int ns[] = { 0, 1, 2, 3, 4, 5, 7, 8, 9, 15, 16, 36, 37 };
    int k;
    h = 0;
    for (k = 0; k < 13; k++) { fill(); f(ns[k]); sum(); }
    printf("%s %08lx\n", name, h);
}
int main(void) {
    run("m01", m01); run("m02", m02); run("m03", m03); run("m04", m04); run("m05", m05); run("m06", m06); run("m07", m07);
    run("m08", m08); run("m09", m09); run("m10", m10); run("m11", m11); run("m12", m12); run("m13", m13); run("m14", m14);
    run("r01", r01); run("r02", r02); run("r03", r03); run("r04", r04);
    return 0;
}
