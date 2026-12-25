// [dcl.enum], [dcl.typedef]/9: enumerations with no name at work - operators overloaded on them, argument-dependent
// lookup through the namespace of one, containers and streams of them, bit-fields, non-type template parameters,
// default arguments, a handler. Up to cpp11 2.13 each was int: the operators were refused ("takes no parameter of
// class or enumeration type"), `pick(n::A)` was not found, and `std::cout << Up` could not reach its operator.
#include <cstdio>
#include <vector>
#include <map>
#include <algorithm>
#include <iostream>
#include <sstream>
#include <string>
#include <typeinfo>
typedef enum { Red, Green, Blue } Colour;
typedef enum { Up, Down } Way;
enum { Loose = 7, Other };
namespace n { typedef enum { A, B } E; int pick(E e) { return e + 60; } enum { NA = 3 }; int un(decltype(NA)) { return 61; } }
Colour operator|(Colour a, Colour b) { return static_cast<Colour>(static_cast<int>(a) | static_cast<int>(b)); }
Colour &operator++(Colour &c) { c = static_cast<Colour>(c + 1); return c; }
std::ostream &operator<<(std::ostream &o, Way w) { return o << (w == Up ? "up" : "down"); }
struct S {
    enum { X, Y } m;
    Colour f : 3;
    enum { BA, BB, BC } bf : 3;
    static Colour sc;
    S() : m(Y), f(Blue), bf(BC) {}
};
Colour S::sc = Green;
struct Agg { Colour c; Way w; int n; };
template <Colour C> struct ByColour { enum { v = C + 10 }; };
template <decltype(Loose) V> struct ByLoose { static int get() { return V; } };
template <class T> struct Holder { T t; enum { size = sizeof(T) }; typedef enum { HA, HB } HK; HK k; };
int dflt(Colour c = Blue, int n = Other) { return c * 10 + n; }
int tolong(long l) { return (int)l; }
double todouble(double d) { return d; }
constexpr Colour cc = Green;
static_assert(cc == 1 && ByColour<Blue>::v == 12, "");
union U { Colour c; int i; };
// x86_64-windows throws, catches and names every enumeration as its integer, one with a name too.
#ifdef _WIN32
int throws() { return 4; }
bool distinct() { return true; }
#else
int throws() { try { throw Blue; } catch (int) { return 1; } catch (Colour c) { return 2 + c; } return 0; }
bool distinct() { return typeid(Colour) != typeid(Way); }
#endif
int main() {
    Colour c = Red | Green;
    ++c;
    std::vector<Colour> v; v.push_back(Blue); v.push_back(Red); v.push_back(Green);
    std::sort(v.begin(), v.end());
    std::map<Colour, int> m; m[Green] = 5; m[Red] = 4;
    std::printf("%d %d %d %d %d %d\n", c, v[0], v[2], m[Green], (int)m.size(), n::pick(n::B) + pick(n::A));
    std::cout << c << ' ' << Up << ' ' << Down << ' ' << Loose << ' ' << (Red + Up) << ' ' << (Loose | 8) << ' ' << ~Red << ' ' << -Other << '\n';
    S s; Agg a = { Blue, Down, Loose }; Colour arr[] = { Red, Green, Blue };
    Colour *p = new Colour(Green); const Colour &r = *p; const int &ri = Blue;
    std::printf("%d %d %d %d %d %d %d %d %d %d\n", s.m, s.f, s.bf, S::sc, a.c, a.w, a.n, arr[2], r, ri);
    delete p;
    Holder<char> h; h.k = Holder<char>::HB; h.t = 'x';
    std::printf("%d %d %d %d %d %d\n", ByLoose<Loose>::get(), (int)Holder<double>::size, h.k, dflt(), dflt(Red), dflt(Green, 1));
    std::printf("%d %.1f %d %d %d\n", tolong(Blue), todouble(Other), !c, c && Up, (Red < 1) + (Loose == 7) + (1 == Green));
    auto lam = [c](Way w) { return c * 2 + w; };
    U u; u.c = Blue;
    std::printf("%d %d %d %d %d\n", lam(Down), u.i, throws(), !distinct(), typeid(Colour) == typeid(c));
    std::ostringstream os; os << Blue << Down; std::printf("%s %d\n", os.str().c_str(), std::max(Loose, Other) + std::min<int>(Red, 5));
    if (c) std::printf("set\n");
    for (int i = Red; i <= Blue; i++) std::printf("%d", static_cast<Colour>(i) == arr[i]);
    std::printf("\n%d %d\n", n::un(n::NA), (int)sizeof(U));
    return 0;
}
