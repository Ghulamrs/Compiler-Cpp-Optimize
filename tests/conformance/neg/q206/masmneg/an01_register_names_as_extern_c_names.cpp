// an01: xmm0-xmm15 as C-linkage names (cpp11 2.6, the mending plan's question Q3, as the user decided it): the
// registers Windows code carries floating-point values in, refused by name in the MASM spellings - on Windows; the
// C6747's assembler takes them. Every other register's name builds (pos/q206/masm/an03).
#include <cstdio>
extern "C" int xmm0 = 1;
extern "C" int xmm15(void) { return 2; }
int main() { std::printf("%d %d\n", xmm0, xmm15()); return 0; }
