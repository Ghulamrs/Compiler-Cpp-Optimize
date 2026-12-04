// [dcl.ref]/1: cv-qualifiers brought to a reference by a typedef or a template type argument are ignored -
// `const T` with T = int & is int &, the very type, so add_const<int &>::type is int & ([meta.trans.cv]) - and
// the reference goes on referring to an int that may be written.
#include <cstdio>
#include <type_traits>

template <class T> struct AddConst { typedef const T type; };
template <class T> struct AddVolatile { typedef volatile T type; };
template <class T> struct AddBoth { typedef const volatile T type; };
typedef int &Ref;
typedef int &&RRef;
typedef const Ref CRef;
typedef volatile RRef VRRef;
typedef const volatile Ref CVRef;
typedef int Fn(int);

template <class T> int which(T &) { return 1; }
template <class T> int which(const T &) { return 2; }
template <class T> int pass(const T x) { return which(x); }     // T = int &: x is an int &, not a const one
template <class T> void set(const T r, int v) { r = v; }        // so it may be assigned through

struct Holder {
    int &r;
    Holder(int &r) : r(r) {}
    void write(int v) const { r = v; }                          // a reference member of a const object
};

int main() {
    int n = 5;
    std::printf("%d %d %d %d %d\n", (int)std::is_same<AddConst<int &>::type, int &>::value,
                (int)std::is_same<AddVolatile<int &&>::type, int &&>::value,
                (int)std::is_same<AddBoth<const int &>::type, const int &>::value,
                (int)std::is_same<CRef, int &>::value, (int)std::is_same<VRRef, int &&>::value);
    std::printf("%d %d %d %d %d\n", (int)std::is_same<std::add_const<int &>::type, int &>::value,
                (int)std::is_same<std::add_volatile<int &>::type, int &>::value,
                (int)std::is_same<std::add_cv<const int &>::type, const int &>::value,
                (int)std::is_same<std::add_const<int &&>::type, int &&>::value,
                (int)std::is_same<CVRef, Ref>::value);
    std::printf("%d %d %d %d\n", (int)std::is_const<CRef>::value, (int)std::is_volatile<VRRef>::value,
                (int)std::is_const<AddConst<int &>::type>::value, (int)std::is_reference<CVRef>::value);
    // a function type takes none either, and an object type does
    std::printf("%d %d %d\n", (int)std::is_same<std::add_const<Fn>::type, Fn>::value,
                (int)std::is_same<AddConst<Fn>::type, Fn>::value, (int)std::is_same<AddConst<int>::type, const int>::value);

    CRef r = n;
    r = 7;
    AddConst<int &>::type s = n;
    s += 2;
    std::printf("%d\n", n);
    std::printf("%d %d\n", pass<int &>(n), pass<int>(n));
    set<int &>(n, 11);
    const Holder h(n);
    std::printf("%d\n", n);
    h.write(13);
    std::printf("%d\n", n);
    return 0;
}
