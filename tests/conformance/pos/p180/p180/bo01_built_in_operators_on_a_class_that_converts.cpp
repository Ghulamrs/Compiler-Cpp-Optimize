// [over.built] with [over.match.conv]: a class with a conversion function to a number or a pointer is the
// operand of a built-in unary operator and of a subscript; of two conversion functions the object chooses,
// and the second standard conversion ranks two overloads that take what one of them gives.
#include <cstdio>

struct Num {
    int v;
    Num(int x) : v(x) { }
    operator int() const { return v; }
};
struct ToPtr {
    int cell[2];
    operator int *() { return cell; }
    operator const int *() const { return cell; }
};
struct Flag { bool on; operator bool() const { return on; } };

const char *take(int *) { return "int *"; }
const char *take(const int *) { return "const int *"; }
const char *wide(long) { return "long"; }
const char *wide(double) { return "double"; }

int main() {
    Num n(5);
    std::printf("%d %d %d %d\n", -n, ~n, +n, !n);
    ToPtr p; p.cell[0] = 4; p.cell[1] = 6;
    const ToPtr cp = { { 9, 8 } };
    std::printf("%d %d %d %d\n", *p, *cp, p[1], cp[1]);
    std::printf("%d %d %d\n", *(p + 1), p + 0 == p.cell, (int)(cp + 1 - cp));
    std::printf("%s / %s\n", take(p), take(cp));
    std::printf("%d %d %d %d\n", p ? 1 : 0, p == nullptr, nullptr != cp, !p);
    p[0] = 3; *p += 1;
    std::printf("%d\n", p.cell[0]);
    int arr[6] = { 0, 10, 20, 30, 40, 50 };
    std::printf("%d %d %d\n", arr[n], n[arr], *(arr + n));
    Flag f = { true };
    std::printf("%d %d %d\n", -f, f + f, ~f);
    return 0;
}
