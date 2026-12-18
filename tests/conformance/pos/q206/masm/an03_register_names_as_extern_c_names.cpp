// an03: names of x64 registers other than xmm0-xmm15 as C-linkage names (cpp11 2.6, the mending plan's question
// Q3, as the user decided it): mask, vector, control, debug, MMX, tile and bound registers' names are names like
// any other word, given up with OPTION NOKEYWORD; neither back end writes those registers. xmm0-xmm15 alone are
// refused (neg/q206/masmneg/an01, an02). tr3, the 486's test register, is no word of ml64's and is not given up:
// an ordinary name.
#include <cstdio>
extern "C" int k1(int x) { return x + 1; }
extern "C" int ymm2 = 35;
extern "C" int cr0(int x) { return x * 2; }
extern "C" { int zmm31 = 3, xmm16 = 4, K7 = 5, dr7 = 6, mm1 = 7, tmm0 = 8, bnd1 = 9, tr3 = 10; }
static int ymm0(int x) { return x - 1; }
int main() {
    std::printf("%d %d %d\n", k1(6) + ymm2 + cr0(0), zmm31 + xmm16 + K7 + dr7 + mm1 + tmm0 + bnd1 + tr3, ymm0(cr0(4)));
    return 0;
}
