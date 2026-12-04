// [conv.prom]/4 with [over.ics.rank]/4 (CWG 1601): an unscoped enumeration whose underlying type is fixed
// promotes to that type, and better so than to what the type promotes to. [dcl.enum]/2: bool is an integral
// type and may be an enum-base.
#include <cstdio>

enum S : short { sa = 3 };
enum U : unsigned char { ua = 4 };
enum L : long long { la = 5 };
enum I : int { ia = 6 };
enum Plain { pa = 7 };
enum B : bool { no, yes };
enum class C : bool { off, on };

const char *g(int) { return "int"; }
const char *g(short) { return "short"; }
const char *g(unsigned char) { return "unsigned char"; }
const char *g(long long) { return "long long"; }
const char *g(bool) { return "bool"; }
const char *h(int) { return "int"; }
const char *h(long) { return "long"; }
const char *k(short) { return "short"; }
const char *k(long) { return "long"; }
const char *m(unsigned char) { return "unsigned char"; }
const char *m(double) { return "double"; }

int main() {
    std::printf("%s / %s / %s / %s / %s / %s\n", g(sa), g(ua), g(la), g(ia), g(pa), g(yes));
    std::printf("%s / %s / %s\n", h(sa), h(ua), h(ia));
    std::printf("%s / %s\n", k(sa), m(ua));
    B b = yes; C c = C::on;
    std::printf("%d %d %d %d\n", (int)sizeof(B), (int)sizeof(C), (int)b, (int)c);
    b = static_cast<B>(3 > 5); c = static_cast<C>(false);
    std::printf("%d %d %d %d\n", (int)b, (int)c, b ? 1 : 0, b + 1);
    switch (b) { case no: std::printf("no\n"); break; case yes: std::printf("yes\n"); break; }
    return 0;
}
