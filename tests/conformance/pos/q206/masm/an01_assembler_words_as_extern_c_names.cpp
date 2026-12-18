// an01: names that are words ml64 reserves, with C linkage - functions and objects, external and static (cpp11 2.6,
// the mending plan's WP2.4, item C4 of the full-scale audit): the audit's `extern "C" int option(int)` had stopped
// ml64 and GRIDE's masm alike. Words the file writes itself (frame, test, push, sectionrel) are renamed where they are
// defined; the rest are given up with OPTION NOKEYWORD and keep their names. Expected output: cl /EHsc.
#include <cstdio>
using std::printf;

extern "C" {
int str = 1, code = 2, option = 3, addr = 4, echo = 5, repeat = 6, alias = 7, catstr = 8, equ = 9, extrn = 10;
static int fword = 11, imagerel = 12, instr = 13, irpc = 14, purge = 15, real4 = 16, real8 = 17, sbyte = 18;
int sdword = 19, sectionrel = 20, substr = 21, subtitle = 22, sword = 23, syscall = 24, textequ = 25;
double vaddps = 0.5, st = 1.5, k8 = 2.5, _data = 3.5, _text = 4.5;
static const char externdef[] = "externdef";

int frame(int x) { return x + 1; }
static int push(int x) { return x * 2; }
int test(int x) { return x - 3; }
int proto(int x) { return frame(x) + push(x); }
static int endp(void) { return option + addr; }
int cvtsi2sd(int a, int b) { return a * b; }
}

int main() {
    int s = str + code + option + addr + echo + repeat + alias + catstr + equ + extrn + fword + imagerel + instr +
            irpc + purge + real4 + real8 + sbyte + sdword + sectionrel + substr + subtitle + sword + syscall + textequ;
    code++; option *= 2; sectionrel -= 1;
    printf("%d %d %d %d %d\n", s, frame(41), test(push(5)), proto(4), endp());
    printf("%g %g %g %g %g %s %d\n", vaddps, st, k8, _data, _text, externdef, cvtsi2sd(code, sectionrel));
    return 0;
}
