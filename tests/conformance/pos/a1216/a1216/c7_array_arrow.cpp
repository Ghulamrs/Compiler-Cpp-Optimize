// The full-scale audit of 2026-12-16, C7: `arr->member`, an array's name on the left of `->`, was refused by both
// compilers ("'->' needs a pointer to a struct or union, not 'struct s [2]'"). The array decays ([expr.ref]).
// Known failing until WP2.3 (cpp11 2.5).
#include <stdio.h>
struct s { int a; struct s *n; } ss[2];
int main() { ss[0].n = &ss[1]; ss[1].a = 7; ss->a = 3; printf("%d %d\n", ss->n->a, ss[0].a); return ss->n->a - 7; }
