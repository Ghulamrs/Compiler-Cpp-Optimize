// [numeric.limits.members]: has_denorm says whether the type has subnormal values, denorm_min() is the least of
// them - or, where they are absent, the least positive normal value, min() - and is_iec559 needs them. Each
// target answers for itself: Windows has subnormals; the C674x flushes them to zero, as CCS 7.4's own <limits>
// says (denorm_absent). Until 1.83 the C6747 claimed denorm_present and a denorm_min() it could not hold. What is
// printed is whether the answers agree with each other and with the arithmetic, the same on every target.
#include <cmath>
#include <cstdio>
#include <limits>

template <class T> int consistent() {
    typedef std::numeric_limits<T> L;
    volatile T least = L::denorm_min();
    volatile T half = L::min() / 2;
    const bool present = L::has_denorm == std::denorm_present;
    int ok = 0;
    ok += present == (std::fpclassify(least) == FP_SUBNORMAL);   // denorm_min is subnormal where they exist
    ok += present || L::denorm_min() == L::min();                 // and min() where they do not
    ok += L::denorm_min() > T(0);
    ok += present == (half != T(0));                              // min() / 2 survives only with subnormals
    ok += !L::is_iec559 || present;                               // IEC 559 has gradual underflow
    return ok;
}

int main() {
    std::printf("float %d of 5, double %d of 5, long double %d of 5\n", consistent<float>(), consistent<double>(),
                consistent<long double>());
    return 0;
}
