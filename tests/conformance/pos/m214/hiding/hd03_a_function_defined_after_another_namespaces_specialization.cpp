// An ordinary function defined after another namespace's template of its name was used is a function of its own, and
// no definition of that specialization. Up to cpp11 2.13 it took c::move<int>'s symbol, which was then defined twice.
#include <cstdio>
namespace c { template <class T> T move(T t) { return t; } int g() { return move(4); } }
int move(int a) { return a + 2; }
int main() {
    std::printf("%d %d\n", c::g(), move(4));
    return 0;
}
