// -O2 turns a conditional whose arms are plain values into a predicated move: the else value in the result register, then
// `[c] MV then, result`. Value numbering saw the next `c ? 1 : 0` make the constant 0 again and gave the first 0 a register
// of its own - its readers up to the next unpredicated write renamed with it - so that the store of the first select read
// the 0 past the predicated move and printed `0 1` where the flags held 1 and 1. A predicated write ends no web: the value
// after it is the old one or the new.
#include <cstdio>

static bool readFlag(int which) { static volatile int flags[4] = { 1, 1, 0, 1 }; return flags[which] != 0; }

int main() {
    bool a = readFlag(0), b = readFlag(1), c = readFlag(2);
    std::printf("%d %d %d\n", a ? 1 : 0, b ? 1 : 0, c ? 1 : 0);
    unsigned u = static_cast<unsigned>(a ? 16 : 10);
    int neg = -1;
    long w = c ? 7 : neg;
    std::printf("%u %ld %d\n", u, w, b ? neg : 0);
    return 0;
}
