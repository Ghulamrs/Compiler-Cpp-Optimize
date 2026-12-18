// The full-scale audit of 2026-12-16, C16: C++11's <stdbool.h>, <iso646.h>, <complex.h>, <tgmath.h> and <stdalign.h>
// ([depr.c.headers]) were missing - "cannot find <stdbool.h>". Known failing until WP2.3 (cpp11 2.5).
#include <stdbool.h>
#include <iso646.h>
#include <complex.h>
#include <tgmath.h>
#include <stdalign.h>
#include <stdio.h>
int main() {
    bool b = true;
    if (b and not 0) printf("and not\n");
    printf("%d %d\n", (int)sizeof(b), (int)alignof(double));
    return 0;
}
