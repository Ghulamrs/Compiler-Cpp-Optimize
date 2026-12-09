// cpp11 1.96: a board's register addresses, written as integers cast to pointers in static tables - Spectrum
// Digital's BSL for the EVM-C6747 keeps its UARTs so. [basic.start.init]/3 lets an implementation initialise
// them statically, and 1.95 refused them as not constant.
#include <cstdio>
#include <cstddef>

struct Regs { volatile unsigned *base; unsigned id; };

static volatile unsigned *const uart0 = (volatile unsigned *)0x01C42000;
static Regs uarts[] = {
    { (volatile unsigned *)0x01D0C000, 1 },
    { reinterpret_cast<volatile unsigned *>(0x01D0D000u), 2 },
};
static const char *none = (const char *)0;
static unsigned char *const top = (unsigned char *)(0x80000000u + 0x1FFFCu);

static unsigned long at(const volatile void *p) { return (unsigned long)(std::size_t)p; }

int main()
{
    std::printf("uart0 %lx\n", at(uart0));
    for (unsigned i = 0; i < sizeof uarts / sizeof uarts[0]; ++i)
        std::printf("uart%u %lx\n", uarts[i].id, at(uarts[i].base));
    std::printf("none %d, top %lx\n", none == 0, at(top));
    return 0;
}
