// The full-scale audit of 2026-12-16, C4 (w3\kw\e_*.cpp): a name with C linkage that is a word of the x64 assembler
// (option, frame, code, str, ...) is written bare into the assembly and stops it ("syntax error : option"). cl builds
// them all. KNOWN FAILING on x86_64-windows until WP2.4 (cpp11 2.6); the C6747 has no such words.
#include <stdio.h>
extern "C" {
int alias(int x) { return x + 1; }
int code(int x) { return x + 2; }
int frame(int x) { return x + 3; }
int option(int x) { return x + 4; }
int repeat(int x) { return x + 5; }
int echo(int x) { return x + 6; }
int str = 10, addr = 20, equ = 30, extrn = 40, imagerel = 50, real4 = 60, real8 = 70, sectionrel = 80, subtitle = 90;
}
int main() {
    printf("%d %d %d %d %d %d\n", alias(1), code(1), frame(1), option(1), repeat(1), echo(1));
    printf("%d\n", str + addr + equ + extrn + imagerel + real4 + real8 + sectionrel + subtitle);
    return 0;
}
