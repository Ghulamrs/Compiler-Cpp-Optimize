// A local the program never takes the address of is an object no pointer reaches, and cpp11 1.86's -O2 orders its frame
// accesses freely against stores through pointers - but its store inside an expression that reads a volatile carries
// the volatile mark too, and that store must still come before the local is read back. The electrical engineer's
// mmio_regs: `pending = g.intStat; g.intStat = 0; block[6] = pending & ~5u;` then read g.intStat - the reload of
// pending moved above its store, and the register read back 0. Ten busier locals take the registers first, so that
// pending lives in the frame as it did there.
#include <cstdio>

struct Bank {
    volatile unsigned ctrl, dir, out, in, setData, clrData, intStat, reserved;
};
static unsigned block[16];
static Bank &bank() { return *reinterpret_cast<Bank *>(&block[0]); }

int main() {
    Bank &g = bank();
    unsigned v0 = 1, v1 = 2, v2 = 3, v3 = 4, v4 = 5, v5 = 6, v6 = 7, v7 = 8, v8 = 9, v9 = 10;
    for (int r = 0; r < 4; ++r) {
        v0 += v9; v1 += v0; v2 += v1; v3 += v2; v4 += v3; v5 += v4; v6 += v5; v7 += v6; v8 += v7; v9 += v8;
        std::printf("round %d %u %u %u %u %u\n", r, v0, v2, v4, v6, v8);
    }
    g.intStat = 0x005A00A5u;
    unsigned pending = g.intStat;
    g.intStat = 0;
    block[6] = pending & ~0x5u;
    std::printf("intstat %08X\n", g.intStat);
    unsigned a = g.ctrl + 1u, b;
    g.ctrl = a * 3u;
    b = a;
    block[0] = b << 4;
    std::printf("ctrl    %08X\n", g.ctrl);
    std::printf("sums %u %u %u %u %u\n", v1 + v0, v3 + v2, v5 + v4, v7 + v6, v9 + v8);
    return 0;
}
