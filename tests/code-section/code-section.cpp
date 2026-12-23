// TI's #pragma CODE_SECTION, C++ form: the function the next declaration names, and no other.
extern "C" int printf(const char *, ...);

#pragma CODE_SECTION(".text:proto")
int proto(int x);
int bystander(int x) { return x + 1; }
int proto(int x) { return x + 2; }

#pragma CODE_SECTION(".text:lambda")
int withLambda(int x) { auto f = [](int y) { return y * 3; }; return f(x); }

#pragma CODE_SECTION(".text:local")
int withLocal(int x) { struct L { int get(int y) { return y * 5; } }; L l; return l.get(x); }

#pragma CODE_SECTION(".text:tmpl")
template <class T> T twice(T x) { return x + x; }
int user(int x) { return twice(x) + (int)twice(1.5); }

struct S {
    int k;
#pragma CODE_SECTION(".text:inclass")
    int inClass(int x) { return x + k; }
#pragma CODE_SECTION(".text:member")
    int member(int x);
    int plain(int x) { return x - k; }
};
int S::member(int x) { return x * k; }
#pragma CODE_SECTION(".text:outside")
S *make(S *s, int k);
S *make(S *s, int k) { s->k = k; return s; }

template <class T> struct Box { T v; T get() const; };
#pragma CODE_SECTION(".text:box")
template <class T> T Box<T>::get() const { return v; }

extern "C" int late(int x) { return x + 7; }
#pragma CODE_SECTION(late, ".text:late")

#pragma CODE_SECTION(".text:first")
#pragma CODE_SECTION(".text:second")
static int twoSections(int x) { return x + 8; }

namespace n {
#pragma CODE_SECTION(".text:inside")
static int inside(int x) { return x + 9; }
int after(int x) { return inside(x); }
}

int inBlock(int x) {
#pragma CODE_SECTION(".text:nothing")
    int y = x + 1;
    if (y > 2)
#pragma CODE_SECTION(".text:nothing")
        y = 40;
    return y;
}
#pragma CODE_SECTION(".text:object")
int object = 3;

int main() {
    S s;
    make(&s, 4);
    Box<int> b = { 6 };
    printf("%d %d %d %d %d\n", proto(1), bystander(1), withLambda(2), withLocal(2), user(3));
    printf("%d %d %d %d %d\n", s.inClass(1), s.member(2), s.plain(9), b.get(), late(1));
    printf("%d %d %d %d\n", twoSections(1), n::after(1), inBlock(1), inBlock(9) + object);
    return 0;
}
