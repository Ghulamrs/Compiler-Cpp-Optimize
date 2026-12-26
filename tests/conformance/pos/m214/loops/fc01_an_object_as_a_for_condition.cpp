// [stmt.for]/1: a for's condition is converted to bool as a while's is, by an object's conversion function; up to
// 2.14 an object was always true there and `for (; std::getline(in, s);)` never ended.
#include <cstdio>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
struct Left { int n; explicit operator bool() const { return n > 0; } };
struct Plain { int n; operator int() const { return n; } };
struct Ptr { const char* p; operator const char*() const { return p; } };
struct Noisy { int n; Noisy(int k) : n(k) {} ~Noisy() { std::printf("~%d ", n); n = 99; } explicit operator bool() const { return n < 3; } };
struct Node { int v; std::shared_ptr<Node> next; Node() : v(1) {} };
template <class T> int count(T t) { int c = 0; for (; t; --t.n) c++; return c; }
int main() {
    std::istringstream in("one\ntwo\nthree\n"); std::string s;
    for (; std::getline(in, s);) std::cout << s << "\n";
    std::istringstream num("4 5 6"); int k, sum = 0;
    for (; num >> k;) sum += k;
    std::cout << sum << "\n";
    Left a = {3}; for (; a; a.n--) std::cout << a.n << " "; std::cout << "\n";
    Plain b = {2}; for (; b; b.n--) std::cout << b.n << " "; std::cout << "\n";
    Ptr c = {"xy"}; int turns = 0; for (; c; c.p = nullptr) turns++; std::cout << turns << "\n";
    for (int i = 0; Noisy(i); i++) std::printf("%d ", i); std::printf("\n");
    int w = 0; while (Noisy(w)) w++; do w--; while (Noisy(w + 2)); if (Noisy(1)) std::printf("if "); std::printf("%d\n", w);
    std::shared_ptr<Node> list(new Node);
    list->next.reset(new Node); list->next->v = 2;
    for (std::shared_ptr<Node> p = list; p; p = p->next) std::cout << p->v << " "; std::cout << "\n";
    Left d = {2}; int n = 0; for (; d && n < 9; d.n--) n++; std::cout << n << " " << count(Left{4}) << "\n";
    double x = 1; for (; x; x = 0) std::cout << "real\n";
    char *q = nullptr; for (; q;) return 1;
}
