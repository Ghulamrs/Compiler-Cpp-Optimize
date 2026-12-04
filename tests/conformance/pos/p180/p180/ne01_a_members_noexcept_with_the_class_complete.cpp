// CWG 1330 ([except.spec] as clang reads C++11): a member function's exception-specification is read with its
// class complete, so its `noexcept(e)` names members declared below it - a data member, a member function
// whose own specification waits too. [expr.prim.general]/3: there and in a trailing return type an operand
// that is not evaluated may call a non-static member by its bare name, or through `this`.
#include <cstdio>

struct Quiet { void swap(Quiet &) noexcept { } };
struct Loud { void swap(Loud &) { } };
void swap(Quiet &a, Quiet &b) noexcept { a.swap(b); }
void swap(Loud &a, Loud &b) { a.swap(b); }

template <class T> struct Holder {
    void exch(Holder &o) noexcept(noexcept(swap(first, o.first))) { swap(first, o.first); }
    void touch() noexcept(noexcept(first.swap(first)) && sizeof(second) > 0);
    static bool flag() noexcept(noexcept(Holder().touch()));
    Holder() noexcept(noexcept(T())) { }
    ~Holder() noexcept(noexcept(helper())) { }
    void helper() noexcept;
    T first;
    int second;
};
template <class T> void Holder<T>::touch() noexcept(noexcept(first.swap(first)) && sizeof(second) > 0) { }
template <class T> bool Holder<T>::flag() noexcept(noexcept(Holder().touch())) { return true; }
template <class T> void Holder<T>::helper() noexcept { }

struct Plain {
    int get() const noexcept(noexcept(value + 1)) { return value; }
    void set(int v) noexcept(noexcept(check(v)));
    void both() noexcept(noexcept(this->quiet()) && noexcept(quiet()));
    long scaled(int k) { return (long)value * k; }
    auto twice() -> decltype(scaled(2));
    static void check(int) { }
    void quiet() noexcept { }
    int value;
};
void Plain::set(int v) noexcept(noexcept(check(v))) { value = v; }
void Plain::both() noexcept(noexcept(this->quiet()) && noexcept(quiet())) { }
auto Plain::twice() -> decltype(scaled(2)) { return scaled(2); }

struct Base { virtual void run() noexcept; virtual ~Base() { } };
void Base::run() noexcept { }
struct Derived : Base {
    void run() noexcept(noexcept(ready())) override { }
    bool ready() noexcept { return true; }
};

int main() {
    Holder<Quiet> q, q2; Holder<Loud> l, l2; Plain p; Derived d;
    std::printf("%d %d %d %d %d %d\n", (int)noexcept(q.exch(q2)), (int)noexcept(l.exch(l2)), (int)noexcept(q.touch()),
                (int)noexcept(l.touch()), (int)noexcept(Holder<Quiet>::flag()), (int)noexcept(Holder<Loud>::flag()));
    std::printf("%d %d %d %d %d\n", (int)noexcept(p.get()), (int)noexcept(p.set(1)), (int)noexcept(p.both()),
                (int)noexcept(Holder<Quiet>()), (int)noexcept(d.run()));
    q.exch(q2); l.exch(l2); p.set(3); d.run();
    std::printf("%d %d %d\n", p.get(), (int)p.twice(), (int)sizeof(p.twice()));
    return 0;
}
