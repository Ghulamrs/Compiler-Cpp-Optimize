// cpp11 2.1: __inline and __inline__ are inline, as TI's cl6x, GCC and cl take them (the user's U-Boot SPI flash
// driver, 2026-12-14: `static __inline struct winbond_spi_flash *...` stopped with "this declaration has no type").
#include <cstdio>
#include <cstddef>

#define container_of(ptr, type, member) ((type *)((char *)(ptr) - offsetof(type, member)))

struct spi_flash { const char *name; unsigned size; };
struct winbond_spi_flash { int id; spi_flash flash; };

static __inline winbond_spi_flash *to_winbond_spi_flash(spi_flash *flash) { return container_of(flash, winbond_spi_flash, flash); }
__inline__ int twice(int x) { return 2 * x; }
struct Counter { __inline int next() { return ++n; } int n; };

int main()
{
    winbond_spi_flash w;
    w.id = 7;
    Counter c = { 40 };
    c.next();
    std::printf("%d %d %d\n", to_winbond_spi_flash(&w.flash)->id, twice(4), c.next());
    return 0;
}
