#include <stdbool.h>
#include <iso646.h>
#include <complex.h>
#include <tgmath.h>
#include <stdalign.h>
#include <cstdio>
int main() {
    bool b = true;
    int k = 0;
    if (b and not k) k = 6 bitor 1;
    std::complex<double> z(3.0, 4.0);
    std::printf("c16 %d %d %d %d\n", __bool_true_false_are_defined, k, (int)std::abs(z), (int)std::sqrt(16.0f));
    return 0;
}
