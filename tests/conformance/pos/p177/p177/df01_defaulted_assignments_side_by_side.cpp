// [class.copy]/18 and /20: a class that writes both assignments `= default` has both - the copy is not hidden
// behind the move. [dcl.fct.def.default]/2 with [except.spec]/14: one written `= default` has the implicit
// one's exception-specification, and `noexcept = default` says noexcept.
#include <cstdio>
#include <type_traits>

struct Both { Both &operator=(const Both &) = default; Both &operator=(Both &&) = default; int a; };
struct Quiet { Quiet() = default; Quiet(Quiet &&) noexcept; Quiet &operator=(Quiet &&) noexcept; };
struct Loud { Loud &operator=(const Loud &); };
struct MoveOnly { MoveOnly() = default; MoveOnly(MoveOnly &&) = default; MoveOnly &operator=(MoveOnly &&) = default; Quiet q; };
struct HoldsLoud { HoldsLoud &operator=(const HoldsLoud &) = default; Loud l; };
struct Said { Said() noexcept = default; int k; };
struct Counted {
    static int copies, moves;
    Counted() {}
    Counted(const Counted &) { copies++; }
    Counted &operator=(const Counted &) { copies++; return *this; }
    Counted &operator=(Counted &&) noexcept { moves++; return *this; }
};
int Counted::copies = 0;
int Counted::moves = 0;
struct Outer { Outer &operator=(const Outer &) = default; Outer &operator=(Outer &&) = default; Counted c; int n; };

int main() {
    Both a, b; a.a = 1; b.a = 2;
    a = b;
    std::printf("%d\n", a.a);
    b.a = 5;
    a = static_cast<Both &&>(b);
    std::printf("%d\n", a.a);
    Outer x, y; x.n = 1; y.n = 2;
    x = y;
    std::printf("%d %d %d\n", x.n, Counted::copies, Counted::moves);
    y.n = 3;
    x = static_cast<Outer &&>(y);
    std::printf("%d %d %d\n", x.n, Counted::copies, Counted::moves);
    std::printf("%d %d %d\n", (int)std::is_copy_assignable<Both>::value, (int)std::is_nothrow_copy_assignable<Both>::value,
                (int)std::is_nothrow_move_assignable<Both>::value);
    std::printf("%d %d %d\n", (int)std::is_nothrow_move_assignable<MoveOnly>::value,
                (int)std::is_nothrow_move_constructible<MoveOnly>::value, (int)std::is_copy_assignable<MoveOnly>::value);
    std::printf("%d %d\n", (int)std::is_nothrow_copy_assignable<HoldsLoud>::value,
                (int)std::is_nothrow_move_assignable<Outer>::value);
    std::printf("%d %d\n", (int)std::is_nothrow_default_constructible<Said>::value, (int)noexcept(Said()));
    return 0;
}
