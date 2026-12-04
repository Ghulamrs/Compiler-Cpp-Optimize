// [dcl.init.list]/3: a reference to a type that is no class and no array, initialised from a braced list of
// one element, binds to that element or to a temporary made from it - with `=` and without, in a block, as a
// static, at namespace scope.
#include <cstdio>

const int &g1 = { 3 };
int &&g2{ 4 };
static const long &g3 = { 5 };
int cell = 6;
int &g4 = { cell };
namespace n { const double &half = { 0.5 }; const char &c{ 'c' }; }

int main() {
    const int &a = { 9 };
    int &&b = { 8 };
    const double &c = { 1 };
    int v = 7; int &d = { v }; int &e{ v };
    static const int &s = { 2 };
    d++; e++; g4++;
    std::printf("%d %d %d %d %d %d\n", a, b, (int)c, d, s, v);
    std::printf("%d %d %d %d %d %c\n", g1, g2, (int)g3, cell, (int)(n::half * 4), n::c);
    return 0;
}
