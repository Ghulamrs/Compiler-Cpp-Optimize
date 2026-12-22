// An operand tested again further along && or || and the whole used as a value, on the C6747 at -O1, -O2 and -Os: the
// second test of `a` took the first one's result, moved to another register, and the exit between them still returned
// the old register.
#include <stdio.h>

int v[4] = { 3, 5, 0, 9 };
struct P { int x; };

int andAgain(int a, int b) { v[1] = b * 1000 + 77; return a && b && a; }
int orAgain(int a, int b) { v[1] = b * 1000 + 77; return a || v[2] || a; }
int orAnd(int a, int b) { return a || (b && a); }
int kept(int a, int b) { v[1] = b * 1000 + 77; int r = a && b && a; return r; }
int member(P *p, int b) { v[1] = b * 1000 + 77; return p->x && b && p->x; }
int index(int a, int b) { v[1] = b * 1000 + 77; return v[(a && b && a)]; }
int choice(int a, int b) { v[1] = b * 1000 + 77; return (a && b && a) ? 7 : 8; }
bool flag(int a, int b) { v[1] = b * 1000 + 77; return a && b && a; }
int pairs(int a, int b) { v[1] = b * 1000 + 77; return (a && b) && (b && a); }
int compared(unsigned a, int b) { v[1] = b * 1000 + 77; return a > 0 && b && a > 0; }
int masked(int a, int b) { v[1] = b * 1000 + 77; return a && (a & v[3]) && a; }

int main() {
    for (int a = 0; a < 3; a++)
        for (int b = 0; b < 7; b += 6) {
            P p = { a };
            printf("%d %d:", a, b);
            printf(" %d", andAgain(a, b));
            printf(" %d", orAgain(a, b));
            printf(" %d", orAnd(a, b));
            printf(" %d", kept(a, b));
            printf(" %d", member(&p, b));
            printf(" %d", index(a, b));
            printf(" %d", choice(a, b));
            printf(" %d", (int)flag(a, b));
            printf(" %d", pairs(a, b));
            printf(" %d", compared(a, b));
            printf(" %d\n", masked(a, b));
        }
    return 0;
}
