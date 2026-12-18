#include <cstdio>
// restrict is an ordinary name in C++: a function, a parameter, a variable, a member.
int *restrict(int *p) { return p; }
static int first(int *restrict) { return *restrict; }
static int at(int *restrict, int n) { return restrict[n]; }
struct A { int v; int *restrict() { return &v; } };
struct B { int *restrict; };
int main() {
    int v[2] = {5, 6};
    int *q = ::restrict(v);
    {
        int *restrict(v + 1);
        int *also = restrict, *restrict2{v};
        B b; b.restrict = restrict;
        A a; a.v = 7;
        std::printf("rs02 %d %d %d %d %d %d %d\n", *q, first(v), at(v, 1), *restrict, *also + *restrict2, *b.restrict, *a.restrict());
    }
    int restrict = 4, m = 3;
    std::printf("rs02 %d %d\n", m *restrict, (int)sizeof(m *restrict));
    return 0;
}
