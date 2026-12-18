// The full-scale audit of 2026-12-16, C23 (w3\prev\p13.c): a function declared `interrupt` is entered by the hardware
// and returns through IRP; a direct call built and died at address 0. Both compilers are to refuse the call: "an
// interrupt function is entered by the hardware, not called". Known failing until WP2.3 (cpp11 2.5).
#include <stdio.h>
int ticks; interrupt void tick(void) { ticks++; }
int main() { tick(); tick(); printf("ticks %d\n", ticks); return 0; }
