// [temp.explicit]/2 and /8: `extern template struct Box<double>;` promises the members are instantiated in another
// unit, and an explicit instantiation definition there instantiates every member the class defines - called in
// that unit or not. The other unit is ei01_an_explicit_instantiation_is_emitted.part.cpp. Until 1.81 the members
// were marked and then pruned as unused inline functions, and this program did not link.
#include <cstdio>

template <typename T> struct Box {
    T v;
    T twice() const;
    T thrice() const { return v + v + v; }
    static T zero();
};
extern template struct Box<double>;
template <typename T> T scale(T x, int k);
extern template float scale<float>(float, int);
int partReady();

int main() {
    Box<double> b;
    b.v = 2.5;
    std::printf("%g %g %g %g %d\n", b.twice(), b.thrice(), Box<double>::zero(), scale(1.5f, 4), partReady());
    return b.twice() == 5.0 && b.thrice() == 7.5 ? 0 : 1;
}
