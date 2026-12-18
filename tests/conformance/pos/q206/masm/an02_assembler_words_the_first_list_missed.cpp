// an02: C-linkage names the first 2.6 could not build (Fable 5.2's review of WP2.4): words ml64 reserves that its
// list had missed (jnz, setz, fwait, loopnz, setna), `_bss` beside zeroed data (to ml64 the segment's own name),
// `section` (a word of GRIDE's masm), `option` in two spellings (one last OPTION NOKEYWORD line holds both), and
// `lock`, `xchg` and `xadd` in a file with no atomics - words only the atomics write, so here they are names like
// any other and keep their spelling. Expected output: cl /EHsc.
#include <cstdio>
using std::printf;

extern "C" {
int jnz(int x) { return x + 1; }
int setz = 3;
static int fwait(int x) { return x * 2; }
int loopnz = 4, setna = 5;
int _bss = 6;
int zeroed[100];
static int quiet;
int section = 7;
int Option = 1, option = 2;
int lock(int x) { return x * 3; }
int xchg = 8;
static int xadd(int a, int b) { return a + b; }
int cmovz(int a, int b) { return a > b ? a : b; }
}

int main() {
    zeroed[99] = setz;
    quiet = fwait(loopnz);
    _bss += zeroed[99];
    section += setna;
    printf("%d %d %d %d %d %d\n", jnz(41), setz, quiet, _bss, section, cmovz(setna, loopnz));
    printf("%d %d %d\n", Option * 10 + option, lock(14), xadd(xchg, 1));
    return 0;
}
