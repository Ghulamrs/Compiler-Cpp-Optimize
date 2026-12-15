// cpp11 2.0: a macro of the library's headers defined again by the program is said with a warning, and the later
// definition taken - the program's after <cstddef>, the library's after the program's EOF - as cl and gcc take them.
// (1.99 named the program's earlier EOF the library's.)
#define EOF (-2)
#include <cstddef>
#include <cstdio>
#define NULL 0L

int main()
{
    int *p = NULL;
    std::printf("EOF %d, NULL %d\n", EOF, p == 0 ? 0 : 1);
    return 0;
}
