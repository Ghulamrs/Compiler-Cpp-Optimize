// TI's cl6x predefines _TMS320C6X, _TMS320C6740, __TI_EABI__ and __little_endian__, and the C6000 code that
// people port tests them. Since 1.85 they are defined where cpp11's own __TMS320C6X__ is - on the C6747 - and
// nowhere else (the electrical engineer's trial of 1.83: code under `#ifdef _TMS320C6X` took the host's branch).
// What is printed is whether each agrees with __TMS320C6X__, the same on every target.
#include <cstdio>

#if defined(__TMS320C6X__)
static const bool c6x = true;
#else
static const bool c6x = false;
#endif

int main() {
    bool ti = true, eabi = true, c6740 = true, little = true;
#if !defined(_TMS320C6X)
    ti = false;
#endif
#if !defined(__TI_EABI__)
    eabi = false;
#endif
#if !defined(_TMS320C6740)
    c6740 = false;
#endif
#if !defined(__little_endian__)
    little = false;
#endif
    std::printf("%s %s %s %s\n", ti == c6x ? "agrees" : "differs", eabi == c6x ? "agrees" : "differs",
                c6740 == c6x ? "agrees" : "differs", little == c6x ? "agrees" : "differs");
    return ti == c6x && eabi == c6x && c6740 == c6x && little == c6x ? 0 : 1;
}
