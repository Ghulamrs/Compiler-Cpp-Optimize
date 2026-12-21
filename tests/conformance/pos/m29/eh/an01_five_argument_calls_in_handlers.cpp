extern "C" int printf(const char *, ...);
int sum5(int a, int b, int c, int d, int e) { static volatile int k; k = a; return a + b * 10 + c * 100 + d * 1000 + e * 10000; }
int (*volatile fp)(int, int, int, int, int) = sum5;
struct Q { int v; Q(int x) : v(x) {} ~Q() { printf("~Q %d\n", fp(v, 2, 3, 4, 5)); } };
int run(int n) {
    int local = n * 7, r = 0;
    Q q(n);
    try { if (n > 0) throw n; }
    catch (int x) { r = fp(x, 2, 3, 4, 5); r += fp(local, 1, 1, 1, 1) + printf("%d %d %d %d %d\n", x, local, r, 8, 9); }
    return r + local;
}
int main() { printf("%d\n", run(3)); try { Q z(1); throw 2.5; } catch (double d) { printf("%d %d %d %d %d\n", 1, 2, 3, 4, (int)d); } return 0; }
