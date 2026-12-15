// cpp11 2.0 (from the Linux line, 1.91): [basic.start.main]/2 asks main to return int, and [dcl.fct]/12 lets that be
// written after the arrow. 1.97 checked the return type before the arrow and refused it.
#include <cstdio>

auto main() -> int
{
    std::printf("main by its trailing type\n");
    return 0;
}
