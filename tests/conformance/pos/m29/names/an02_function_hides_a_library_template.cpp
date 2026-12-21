// [basic.lookup.unqual]/1: `negate` here is the unnamed namespace's function; std::negate, which <functional>
// declares and no using-directive reaches, is not looked up for it (cpp11 2.9)
#include <cstdio>
#include <functional>
namespace { int negate(int v) { return -v; } }
struct Holder { int plus(int a) { return negate(a) + 1; } };
int main() {
    Holder h;
    std::printf("%d %d %d\n", negate(5), h.plus(7), std::negate<int>()(9));
    return 0;
}
