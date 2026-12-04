// -O2's pipeliner keeps a pointer that is stepped once a turn and read at many cycles of it under its own name
// (cpp11 1.89): each access's offset is moved back by the steps it has seen, the epilogue goes on stepping the pointer
// for the turns still in flight, and the exit takes those steps off. A cascade of second-order sections reads five
// coefficients and two states through one pointer and writes the states back - at every stage count from 0 to 12, so
// that the loop as written, the kernel entered once and several times, and the remainder after it are all run, and the
// pointer is read again after the loop.
#include <cstdio>

struct Section { unsigned b0, b1, b2, a1, a2, s1, s2; };

static unsigned cascade(Section* q, int stages, const unsigned* x, unsigned* y, int n) {
    unsigned last = 0;
    for (int i = 0; i < n; ++i) {
        unsigned v = x[i];
        Section* p = q;
        for (int s = 0; s < stages; ++s) {
            unsigned o = p->b0 * v + p->s1;
            p->s1 = p->b1 * v - p->a1 * o + p->s2;
            p->s2 = p->b2 * v - p->a2 * o;
            v = o;
            ++p;
        }
        y[i] = v;
        last += static_cast<unsigned>(p - q) + v;
    }
    return last;
}

int main() {
    static Section q[13];
    static unsigned x[40], y[40];
    for (int stages = 0; stages <= 12; ++stages) {
        for (int s = 0; s < 13; ++s) { Section t = { 3u + s, 5u, 7u + 2u * s, 11u, 13u + s, 0u, 0u }; q[s] = t; }
        for (int i = 0; i < 40; ++i) { x[i] = 1000u + 37u * i * i; y[i] = 0; }
        unsigned r = cascade(q, stages, x, y, 40);
        unsigned sum = 0;
        for (int i = 0; i < 40; ++i) sum = sum * 31u + y[i];
        for (int s = 0; s < 13; ++s) sum = sum * 17u + q[s].s1 + 3u * q[s].s2;
        std::printf("%2d %08x %08x\n", stages, sum, r);
    }
    return 0;
}
