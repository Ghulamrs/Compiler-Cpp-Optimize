// [dcl.enum]/1, [dcl.typedef]/9: an enumeration with no name is a type of its own, and a typedef that names it
// names it for linkage - overloads tell two of them and int apart, and a template is instantiated for each.
// Up to cpp11 2.13 each was int: `int f(int); int f(Colour); int f(Way);` was "'f' is defined twice".
#include <cstdio>
#include <cstdarg>
#include <type_traits>

typedef enum { Red, Green, Blue } Colour;
typedef enum { Up, Down } Way, *WayPointer;
typedef const enum { Low, High } Level;
enum { Loose = 7, Other };
enum { Small, Large } size;
enum : unsigned char { Narrow = 200 };
namespace lib { typedef enum { On, Off } Switch; int flip(Switch s) { return s == On ? 10 : 20; } }
extern "C" { typedef enum { C_A, C_B } CKind; int c_kind(CKind k) { return k + 30; } }

int f(int) { return 1; }
int f(Colour) { return 2; }
int f(Way) { return 3; }
int f(CKind) { return 4; }
int f(lib::Switch) { return 5; }
int f(Level *) { return 6; }

struct S {
    typedef enum { SA, SB } Kind;
    enum { X, Y } m;
    enum { Count = 5 };
    enum { First, Second } a, b;
    int bits : Count;
    int which(Kind) { return 40; }
    int which(int) { return 41; }
};
template <class T> struct Trait { enum { value = sizeof(T) }; };
template <int N> struct Num { enum { twice = 2 * N }; };

template <class T> int kind(T) { return std::is_enum<T>::value ? 1 : std::is_integral<T>::value ? 2 : 3; }
template <class T, class U> int same(T, U) { return std::is_same<T, U>::value; }
int g(int) { return 50; }
int g(long) { return 51; }
int sum(int n, ...) {
    va_list ap;
    va_start(ap, n);
    int s = 0;
    for (int i = 0; i < n; i++) s += va_arg(ap, int);
    va_end(ap);
    return s;
}

static_assert(std::is_enum<Colour>::value && !std::is_integral<Colour>::value, "a type of its own");
static_assert(!std::is_same<Colour, Way>::value && !std::is_same<Colour, int>::value, "each its own");
static_assert(std::is_enum<decltype(Loose)>::value && std::is_enum<decltype(size)>::value, "no typedef");
static_assert(std::is_same<std::underlying_type<decltype(Narrow)>::type, unsigned char>::value, "its base");
static_assert(sizeof(Narrow) == 1 && sizeof(Colour) == sizeof(int), "sizes");
static_assert(Loose + Other == 15 && Trait<int>::value == sizeof(int) && Num<4>::twice == 8, "constants");
static_assert((Red | Down) == 1 && Green != Loose && Blue > Up, "enumerators of different ones");

int block() {
    typedef enum { A, B } Local;
    enum { P = 3, Q } v = Q;
    Local l = B;
    int table[Q + S::Count];
    table[0] = sizeof(table) / sizeof(table[0]);
    return table[0] * 100 + kind(l) * 10 + kind(v) + same(l, v) + same(l, A);
}

int main() {
    Colour c = Green;
    Way w = Down;
    WayPointer wp = &w;
    Level lv = High;
    lib::Switch sw = lib::Off;
    CKind ck = C_B;
    S s;
    s.m = S::Y;
    s.a = S::Second;
    s.b = s.a;
    s.bits = -9;
    size = Large;
    std::printf("%d %d %d %d %d %d %d\n", f(0), f(c), f(*wp), f(ck), f(sw), f(&lv), f(Red + 1));
    std::printf("%d %d %d %d\n", f(Loose), f(s.m), f(size), f(c | w));
    std::printf("%d %d %d %d\n", s.which(S::SB), s.which(S::X), s.which(1), lib::flip(sw) + flip(lib::On));
    std::printf("%d %d %d %d %d\n", kind(c), kind(Loose), kind(s.m), kind(S::Count), kind(c + 0));
    std::printf("%d %d %d %d\n", same(c, Red), same(c, w), same(s.m, s.a), same(s.a, s.b));
    std::printf("%d %d %d\n", same(Trait<int>::value, Trait<char>::value), same(Loose, Other), same(Loose, 7));
    std::printf("%d %d %d\n", g(c), g(Narrow), sum(3, c, Loose, S::Count));
    int i = c;
    bool b = w;
    double d = Blue;
    unsigned u = Narrow;
    std::printf("%d %d %.1f %u %d\n", i, b, d, u, c_kind(ck));
    switch (c) {
    case Red: std::printf("red\n"); break;
    case Green: std::printf("green\n"); break;
    default: std::printf("other\n");
    }
    switch (s.m) { case S::X: std::printf("x\n"); break; case S::Y: std::printf("y\n"); break; }
    int mixed = b ? Blue : 40;
    Colour pick = b ? Blue : Red;
    std::printf("%d %d %d %d\n", mixed, pick, Colour::Blue, block());
    std::printf("%d %d %d\n", c == Green, c < Blue, static_cast<Colour>(2) == Blue);
    std::printf("%d %d\n", (int)sizeof(s.bits ? 1 : 2), s.bits);
    Colour copy(c);
    copy = static_cast<Colour>(w);
    std::printf("%d\n", copy);
    return 0;
}
