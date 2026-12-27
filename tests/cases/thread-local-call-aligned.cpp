// A thread's object is built by the first use of it, wherever in an expression that falls: the stack is as aligned
// there as any call finds it.
#include <cstdio>

struct alignas(16) Pair { double d[2]; };
static int crooked = 0;
struct T {
    int n;
    T(int a) : n(a) {
        Pair p;
        volatile double x = a;
        p.d[0] = x;
        crooked += (reinterpret_cast<unsigned long long>(&p) & 15) != 0;
        std::printf("%.1f %d ", p.d[0], n);
    }
    ~T() {}
};
thread_local T one(3);
static int add(int a, int b, int c) { return a * 100 + b * 10 + c; }

int main() {
    int a = 1;
    int sum = a + (a * 2 + (a + one.n));
    std::printf("%d %d %d\n", sum, add(a, one.n, a + one.n), crooked);
}
