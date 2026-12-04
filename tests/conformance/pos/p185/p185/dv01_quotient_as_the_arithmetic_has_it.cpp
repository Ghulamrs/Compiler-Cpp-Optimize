// A quotient below the least normal value is what the target's arithmetic makes of it, and every way of looking at
// it says the same: Windows keeps the subnormal, the C674x flushes it to zero as its multiplication does. Until
// RTS6x 1.8 the C6747's software division kept the subnormal's bits, which printf showed while every comparison
// and fpclassify saw a zero (the electrical engineer's trial of cpp11 1.83). What is printed is whether the views
// agree with each other and with the product of the same numbers, the same on every target.
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>

template <class T> bool consistent(T least, const char *fmt) {
    volatile T a = least, two = 2, half = 0.5;
    const T q = a / two, p = a * half;
    char shown[64];
    std::snprintf(shown, sizeof shown, fmt, static_cast<double>(q));
    const bool zero = q == 0;
    const bool printedZero = std::strcmp(shown, "0") == 0;
    const bool classedZero = std::fpclassify(q) == FP_ZERO;
    const bool likeProduct = (q == 0) == (p == 0) && (zero || q == p);
    return zero == printedZero && zero == classedZero && likeProduct;
}

int main() {
    const bool d = consistent<double>(DBL_MIN, "%g"), f = consistent<float>(FLT_MIN, "%g");
    std::printf("double %s, float %s\n", d ? "consistent" : "INCONSISTENT", f ? "consistent" : "INCONSISTENT");
    return d && f ? 0 : 1;
}
