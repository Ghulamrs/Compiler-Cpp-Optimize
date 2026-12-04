// [namespace.udir]/2: a using-directive's names are found as though declared in the nearest namespace that encloses
// both the directive and the namespace it names. `using namespace a::c;` written in a::b puts c's g beside a's g in
// a, so both are candidates; and a directive nearer the call hides an outer namespace's name. Until 1.84 a's g hid
// c's and g(1.5) called g(int) (the user trial of Setup 1.10.5).
#include <cstdio>

namespace a {
    int g(int) { return 1; }
    int k = 7;
    namespace c { int g(double) { return 2; } int m = 30; }
    namespace b {
        using namespace a::c;
        int f() { return g(1) * 10 + g(1.5); }          // a::g(int), c::g(double): 12
        int n() { return k + m; }                         // a's k, c's m: 37
        namespace d { int k = 100; }
        using namespace a::b::d;                          // d's names are found in b, nearer than a's
        int h() { return k; }                             // 100
    }
}

int main() {
    std::printf("%d %d %d\n", a::b::f(), a::b::n(), a::b::h());
    return a::b::f() == 12 && a::b::n() == 37 && a::b::h() == 100 ? 0 : 1;
}
