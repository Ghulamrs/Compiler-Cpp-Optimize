// [expr.cond]/4: `c ? a : b` of two lvalues is an lvalue. Read, it is the chosen one's value, and only that arm
// is evaluated; written, bound or addressed, it is the chosen one itself.
extern "C" int printf(const char *, ...);

int least(int a, int b) { return a < b ? a : b; }
int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
double most(double a, double b) { return a > b ? a : b; }
float leastf(float a, float b) { return a < b ? a : b; }
long long wide(bool c, long long a, long long b) { return c ? a : b; }
unsigned char byteOf(bool c, unsigned char a, unsigned char b) { return c ? a : b; }
signed char signedOf(bool c, signed char a, signed char b) { return c ? a : b; }
short shortOf(bool c, short a, short b) { return c ? a : b; }
bool boolOf(bool c, bool a, bool b) { return c ? a : b; }
long double longOf(bool c, long double a, long double b) { return c ? a : b; }
const char *text(bool c, const char *a, const char *b) { return c ? a : b; }
enum Colour { Red, Green = 7 };
Colour colour(bool c, Colour a, Colour b) { return c ? a : b; }

int ga = 11, gb = 22;
int array[4] = { 1, 2, 3, 4 };
struct Pair { int x; double y; int *p; };

int once = 0;
int &counted(int &r) { once++; return r; }
int viaNull(int *p, int d) { return p ? *p : d; }
int viaRef(bool c, int &a, const int &b) { return c ? a : b; }
int one() { return 1; }
int two() { return 2; }

int main() {
    printf("%d %d %d\n", least(3, 9), least(9, 3), least(-1, -1));
    printf("%d %d %d\n", clamp(5, 0, 3), clamp(-5, 0, 3), clamp(2, 0, 3));
    printf("%.2f %.2f\n", most(1.5, -2.5), most(-7.25, 2.0));
    printf("%.2f %.2f\n", (double)leastf(1.5f, -2.5f), (double)leastf(0.5f, 2.0f));
    printf("%lld %lld\n", wide(true, 1234567890123LL, -5), wide(false, 1, -9876543210LL));
    printf("%d %d %d %d\n", byteOf(true, 200, 3), signedOf(true, -100, 3), shortOf(false, 1, -30000), (int)boolOf(false, false, true));
    printf("%.1f %s %d\n", (double)longOf(false, 1.5L, 2.5L), text(false, "a", "bc"), (int)colour(false, Red, Green));

    int i = 1;
    bool t = i == 1;
    printf("%d %d\n", t ? ga : gb, !t ? ga : gb);
    printf("%d %d\n", t ? array[i] : array[i + 2], t ? array[3] : ga);
    Pair p = { 5, 6.5, &ga }, q = { 7, 8.5, &gb };
    printf("%d %.1f %d\n", t ? p.x : q.x, !t ? p.y : q.y, *(t ? p.p : q.p));
    printf("%d %d\n", viaNull(0, 42), viaNull(&ga, 42));
    printf("%d %d\n", viaRef(true, ga, gb), viaRef(false, ga, gb));
    printf("%d\n", t ? (i == 2 ? ga : gb) : i);
    int (*f)() = one, (*g)() = two;
    printf("%d %d\n", (t ? f : g)(), (!t ? f : g)());

    // one arm evaluated
    int r = t ? counted(ga) : counted(gb);
    printf("%d %d\n", r, once);

    // the lvalue itself
    int a = 1, b = 2;
    (t ? a : b) = 10;
    (!t ? a : b) += 5;
    ++(t ? a : b);
    int old = (!t ? a : b)++;
    int &ref = t ? a : b;
    ref *= 2;
    int *at = &(!t ? a : b);
    *at -= 1;
    printf("%d %d %d\n", a, b, old);
    volatile int va = 3, vb = 4;
    printf("%d\n", t ? va : vb);
    int sum = 0;
    for (int k = 0; k < 10; k++) sum += k < 5 ? a : b;
    printf("%d\n", sum);
    return (t ? a : b) == 22 ? 0 : 1;
}
