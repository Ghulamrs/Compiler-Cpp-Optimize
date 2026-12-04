// [expr.delete]/1: the operand of delete is a cast-expression. [expr.dynamic.cast]/3 and /5: a cast to the
// operand's own class, or to a base of it, asks nothing of the object - the class need not be polymorphic.
#include <cstdio>
#include <new>

struct Plain { int v; };
struct Base { int b; };
struct Derived : Base { int d; };
struct Counted {
    static int alive;
    Counted() { alive++; }
    ~Counted() { alive--; }
};
int Counted::alive = 0;

int main() {
    void *raw = new Counted;
    std::printf("%d\n", Counted::alive);
    delete (Counted *)raw;
    std::printf("%d\n", Counted::alive);
    long held = (long)(new int(7) != 0);
    int *q = new int(9);
    delete (int *)q;
    delete (int *)0;
    delete[] (char *)0;
    std::printf("%ld\n", held);

    Plain p; p.v = 3;
    Derived d; d.b = 4; d.d = 5;
    Plain *same = dynamic_cast<Plain *>(&p);
    const Plain *more = dynamic_cast<const Plain *>(&p);
    Base *up = dynamic_cast<Base *>(&d);
    Base &ref = dynamic_cast<Base &>(d);
    std::printf("%d %d %d %d\n", same->v, more->v, up->b, ref.b);
    std::printf("%d %d\n", (int)(same == &p), (int)(up == static_cast<Base *>(&d)));
    std::printf("%d %d\n", (int)noexcept(dynamic_cast<Plain *>(&p)), (int)noexcept(dynamic_cast<Base &>(d)));
    return 0;
}
