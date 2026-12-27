// Floating locals live in registers where no call is in the way, and in the frame where one is.
#include <cmath>
#include <cstdio>

static double table[8] = {1.5, -2.25, 3.0, 0.125, -7.5, 11.0, 0.5, 4.0};
static int calls = 0;

double noisy(double x) { ++calls; if (calls == 7) throw calls; return x * 0.5 + 1; }

double sums(int n) {
    double s = 0, t = 1, u = -1;
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < 8; j++) { s += table[j] * t; if (s > u) u = s; }
        t = t * 0.5 + i;
    }
    return s + t * 100 + u * 10000;
}

float singles(const float *p, int n) {
    float a = p[0], b = p[0], c = 0;
    for (int i = 1; i < n; i++) { if (p[i] < a) a = p[i]; if (p[i] > b) b = p[i]; c += p[i]; }
    return a + b * 10 + c * 100;
}

double acrossCalls(double a, double b) {
    double keep = a * b, total = 0;
    for (int i = 0; i < 3; i++) { double w = noisy(keep + i); total += w * w - keep; keep = keep + w; }
    return total + keep;
}

double caught(double a) {
    double before = a + 1, after = 0;
    try { for (;;) { before = before * 2; after = noisy(before) + after; } }
    catch (int n) { return before + after + n; }
}

double swaps(int n) {
    double x = 1, y = 2, z = 3;
    while (n-- > 0) { double t = x; x = y; y = z; z = t; if (n % 3 == 0) x = -x; }
    return x + y * 10 + z * 100;
}

double branches(double v) {
    double r;
    if (v < 0) r = -v; else if (v < 1) r = v * v; else { double q = std::sqrt(v); r = q + v / q; }
    double shown = r; const double *p = &shown;
    return *p + r;
}

double many(double a, double b, double c, double d, double e, double f, double g, double h) {
    double k = a + b, l = b + c, m = c + d, n = d + e, o = e + f, p = f + g, q = g + h, r = h + a;
    double s = k * l, t = m * n, u = o * p, v = q * r, w = k - q, x = l - p, y = m - o, z = n - r;
    for (int i = 0; i < 4; i++) { s += t; t += u; u += v; v += w; w += x; x += y; y += z; z += k; k -= l; l -= m; m -= n; n -= o; o -= p; p -= q; q -= r; r -= s; }
    return s + 2 * t + 3 * u + 4 * v + 5 * w + 6 * x + 7 * y + 8 * z + k + l + m + n + o + p + q + r;
}

long long bits(double d) { union { double d; long long n; } u; u.d = d; return u.n; }
double unset(int n) { double last = 0; for (int i = 0; i < n; i++) { double v; if (i & 1) v = i; else v = -i; last = last * 2 + v; } return last; }
double mixed(int n) { double d = n; float f = 0; for (int i = 0; i < n; i++) { f += (float)d; d -= f / 3; } return d + f; }

int main() {
    const float some[6] = {2.5f, -1.0f, 9.0f, 4.25f, -3.5f, 0.0f};
    std::printf("%.6f\n", sums(5));
    std::printf("%.3f\n", (double)singles(some, 6));
    std::printf("%.6f\n", acrossCalls(1.25, 3.5));
    std::printf("%.6f %d\n", caught(0.75), calls);
    std::printf("%.1f %.1f\n", swaps(7), swaps(0));
    std::printf("%.6f %.6f %.6f\n", branches(-2.5), branches(0.5), branches(6.25));
    std::printf("%.1f\n", many(1, 2, 3, 4, 5, 6, 7, 8));
    std::printf("%llx %.1f %.6f\n", bits(sums(2)), unset(9), mixed(6));
    return 0;
}
