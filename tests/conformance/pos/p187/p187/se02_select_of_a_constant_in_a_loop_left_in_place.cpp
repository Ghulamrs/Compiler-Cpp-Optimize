// -O2's select keeps the else value in the result register and writes the then value over it under the condition:
// `MVK 0, A4 ... [A1] MV B7, A4`. In a loop the 0 looked invariant, and hoistInvariants moved it before the loop and
// gave its readers up to A4's next write a register of their own - but that write was the predicated move, which
// leaves A4 as it was where the condition fails, so the select read the load that had last written A4 there:
// inner_product with `a == b ? 1 : 0` summed the second range instead of counting its matches. A predicated write ends
// no value's web, in hoistInvariants as in numberValues.
#include <cstdio>
#include <functional>
#include <numeric>

struct Same { int operator()(int a, int b) const { return a == b ? 1 : 0; } };
struct Small { int operator()(int a, int b) const { return a < b ? a - 100 : 7; } };

int main() {
    int a[] = { 1, 2, 3, 4, 5, 6 };
    int b[] = { 6, 2, 4, 4, 2, 6 };
    std::printf("%d %d\n", std::inner_product(a, a + 6, b, 0, std::plus<int>(), Same()),
                std::inner_product(a, a + 6, b, 0, std::plus<int>(), Small()));
    int count = 0, sum = 0;
    for (int i = 0; i < 6; ++i) { count += a[i] == b[i] ? 1 : 0; sum += b[i] > 3 ? 0 : b[i]; }
    std::printf("%d %d\n", count, sum);
    return 0;
}
