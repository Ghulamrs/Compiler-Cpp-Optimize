// [basic.lookup.unqual]: a namespace's own function is found before the global template of its name.
// Up to cpp11 2.13 a::f() called the template.
#include <cstdio>
template <class T> int pick(T) { return 1; }
int both(int) { return 10; }
template <class T> int both(T) { return 11; }
namespace a {
    int pick(int) { return 2; }
    int f() { return pick(1); }
    namespace b { int f() { return pick(2.5); } }
    struct S { };
    template <class T> int with(T) { return 3; }
    int with(int) { return 4; }
    int g() { return with(1) * 10 + with(1.5); }
}
namespace v { using namespace a; int f() { return with(7); } }
int main() {
    std::printf("%d %d %d %d\n", a::f(), a::b::f(), a::g(), v::f());
    std::printf("%d %d\n", both(1), both(1.5));
    return 0;
}
