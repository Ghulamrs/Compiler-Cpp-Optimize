// [basic.lookup.unqual]/1: a member's own initialiser names what was declared before the class, and not a nearer
// namespace's name that comes after it.
#include <cstdio>

const int k = 100, only = 1;
enum { E = 200 };
namespace s {
    struct Before { int v = k; int e = E; int o = only; };
    const int k = 7;
    enum { E = 8 };
    struct After { int v = k; int e = E; };
    namespace t {
        struct Inner { int v = k; };
        const int k = 9;
        struct Last { int v = k; };
    }
}

int main() {
    s::Before b;
    s::After a;
    s::t::Inner i;
    s::t::Last l;
    std::printf("%d %d %d  %d %d  %d %d\n", b.v, b.e, b.o, a.v, a.e, i.v, l.v);
}
