// [over.match.oper]/3 with [over.built]/12: the built-in operator is a candidate beside a class's own, viable
// through the class's conversion function. Here each call has one best candidate: the class's operator where
// it takes every operand as it stands, the built-in one where the class has none for the operands.
#include <cstdio>

struct Fine {
    int v;
    explicit Fine(int x) : v(x) { }
    operator int() const { return v; }
    Fine operator+(const Fine &o) const { return Fine(v + o.v + 1000); }
    Fine operator-(int o) const { return Fine(v - o + 2000); }
    bool operator==(const Fine &o) const { return v == o.v; }
};
struct Money {
    long cents;
    Money(long c) : cents(c) { }
    Money operator+(const Money &o) const { return Money(cents + o.cents); }
    Money operator*(int k) const { return Money(cents * k); }
    bool operator<(const Money &o) const { return cents < o.cents; }
};
Money operator*(int k, const Money &m) { return Money(k * m.cents + 1); }

int main() {
    Fine f(2), g(3);
    std::printf("%d %d %d %d\n", (f + g).v, (f - 1).v, f + 1, 1 + f);
    std::printf("%d %d %d %d\n", f * g, f < g, f == g, f == 2);
    std::printf("%d %d\n", f << 1, -f);
    Money m(150);
    std::printf("%ld %ld %ld %ld\n", (m + 50).cents, (m * 2).cents, (2 * m).cents, (m + m).cents);
    std::printf("%d %d\n", m < 200, m < m);
    return 0;
}
