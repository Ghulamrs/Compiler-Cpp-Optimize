// an02: xmm15 alone, the last of the sixteen names refused in the MASM spellings (cpp11 2.6, question Q3; added
// after Fable 5.2's review of its commit: an01 stops at xmm0, so nothing tested the upper edge). xmm16 builds
// (pos/q206/masm/an03). The C6747's assembler takes it.
#include <cstdio>
extern "C" int xmm15(int x) { return x + 1; }
int main() { std::printf("%d\n", xmm15(41)); return 0; }
