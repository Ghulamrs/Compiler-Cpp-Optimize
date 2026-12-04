// [sequences]: vector, deque, list, forward_list, array - members, C++11's additions, and what they copy and move.
#include <array>
#include <cstdio>
#include <deque>
#include <forward_list>
#include <initializer_list>
#include <iterator>
#include <list>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

struct Tr {
    static int ctor, copy, move, dtor;
    int v;
    Tr() : v(0) { ctor++; }
    Tr(int v) : v(v) { ctor++; }
    Tr(int a, int b) : v(a * 10 + b) { ctor++; }
    Tr(const Tr &o) : v(o.v) { copy++; }
    Tr(Tr &&o) noexcept : v(o.v) { o.v = -1; move++; }
    Tr &operator=(const Tr &o) { v = o.v; copy++; return *this; }
    Tr &operator=(Tr &&o) noexcept { v = o.v; o.v = -1; move++; return *this; }
    ~Tr() { dtor++; }
    bool operator<(const Tr &o) const { return v < o.v; }
    bool operator==(const Tr &o) const { return v == o.v; }
    static void reset() { ctor = copy = move = dtor = 0; }
    static void say(const char *what) { std::printf("%-22s ctor %d copy %d move %d dtor %d\n", what, ctor, copy, move, dtor); reset(); }
};
int Tr::ctor, Tr::copy, Tr::move, Tr::dtor;

template <class C> void show(const char *what, const C &c) {
    std::printf("%s:", what);
    for (typename C::const_iterator i = c.begin(); i != c.end(); ++i) std::printf(" %d", (int)*i);
    std::printf("\n");
}
template <class C> void showTr(const char *what, const C &c) {
    std::printf("%s:", what);
    for (const auto &e : c) std::printf(" %d", e.v);
    std::printf("\n");
}

int main() {
    // vector
    std::vector<int> v = { 5, 3, 8 };
    v.push_back(1);
    v.emplace_back(9);
    v.insert(v.begin() + 1, { 7, 7 });
    v.insert(v.end(), 2, 4);
    v.emplace(v.begin(), 0);
    v.erase(v.begin() + 2, v.begin() + 4);
    show("vector", v);
    std::printf("%d %d %d %d %d %d %d\n", (int)v.size(), v.front(), v.back(), v.at(2), *v.data(), (int)(v.cbegin() == v.begin()),
                (int)std::distance(v.crbegin(), v.crend()));
    try { v.at(99); } catch (const std::out_of_range &) { std::printf("out_of_range\n"); }
    v.reserve(100);
    const std::size_t cap = v.capacity();
    v.shrink_to_fit();
    v.resize(3);
    v.resize(5, -1);
    v.assign({ 1, 2, 3, 4 });
    std::vector<int> w(v.rbegin(), v.rend()), x(3), y(2, 6), z(std::move(w));
    v.swap(y);
    show("v", v); show("y", y); show("z", z);
    std::printf("%d %d %d %d %d %d\n", (int)(cap >= 100), (int)w.empty(), (int)x.size(), (int)(y < z), (int)(v == v), (int)(v != y));
    std::vector<bool> bits(5, false);
    bits[1] = true; bits.push_back(true); bits.flip();
    std::printf("bits:"); for (bool b : bits) std::printf(" %d", (int)b); std::printf(" %d\n", (int)bits.size());
    std::vector<std::vector<std::string> > nested = { { "a", "b" }, {}, { "c" } };
    nested.emplace_back(2, "zz");
    std::printf("%d %d %s %s\n", (int)nested.size(), (int)nested[3].size(), nested[0][1].c_str(), nested.back().front().c_str());

    // what a vector copies and moves
    Tr::reset();
    {
        std::vector<Tr> t;
        t.reserve(4);
        t.push_back(Tr(1));
        t.emplace_back(2, 3);
        Tr named(4);
        t.push_back(named);
        t.push_back(std::move(named));
        Tr::say("vector push/emplace");
        t.push_back(Tr(5));                              // grows: the elements are moved, their move being noexcept
        std::printf("vector grows           copy %d\n", Tr::copy);      // how many moves is the implementation's
        Tr::reset();
        t.insert(t.begin(), Tr(6));
        t.erase(t.begin() + 1);
        Tr::say("vector insert/erase");
        std::vector<Tr> u(std::move(t));
        std::vector<Tr> c(u);
        Tr::say("vector move/copy");
        showTr("u", u);
    }
    Tr::say("vector gone");

    // deque
    std::deque<int> d = { 3, 4 };
    d.push_front(2); d.emplace_front(1); d.push_back(5); d.emplace_back(6);
    d.insert(d.begin() + 3, 9);
    d.pop_front(); d.pop_back();
    show("deque", d);
    std::printf("%d %d %d %d\n", (int)d.size(), d[2], d.at(1), d.front() + d.back());
    d.resize(7, 0); d.shrink_to_fit(); d.erase(d.begin(), d.begin() + 2);
    show("deque", d);

    // list
    std::list<int> l = { 4, 1, 3, 1, 2 };
    l.sort();
    l.unique();
    l.push_front(9); l.emplace_back(0); l.emplace(std::next(l.begin()), 7);
    l.reverse();
    show("list", l);
    std::list<int> m = { 5, 6 };
    l.splice(l.begin(), m);
    l.remove(7);
    l.remove_if([](int e) { return e == 9; });
    std::list<int> a = { 1, 4 }, b = { 2, 3, 5 };
    a.merge(b);
    show("list", l); show("merged", a);
    std::printf("%d %d %d %d\n", (int)l.size(), (int)m.empty(), (int)b.empty(), (int)a.size());
    l.sort([](int p, int q) { return p > q; });
    show("sorted down", l);

    // forward_list
    std::forward_list<int> f = { 3, 1, 2 };
    f.push_front(0); f.emplace_front(-1);
    f.insert_after(f.begin(), 8);
    f.emplace_after(f.before_begin(), 7);
    f.erase_after(f.begin());
    f.sort(); f.reverse();
    show("forward_list", f);
    std::forward_list<int> g = { 9, 9 };
    f.splice_after(f.before_begin(), g);
    f.unique();
    f.remove(0);
    show("forward_list", f);
    std::printf("%d %d %d\n", (int)std::distance(f.begin(), f.end()), f.front(), (int)g.empty());

    // array
    std::array<int, 4> ar = { { 4, 2, 9, 1 } };
    std::array<int, 4> br;
    br.fill(7);
    ar.swap(br);
    std::printf("%d %d %d %d %d %d %d %d %d\n", (int)ar.size(), ar[0], br.at(2), br.front(), br.back(), *br.data(), std::get<1>(br),
                (int)(ar < br), (int)std::tuple_size<std::array<int, 4> >::value);
    std::array<std::string, 2> names = { { "x", "y" } };
    std::array<int, 0> none;
    std::printf("%s %d %d %d\n", names[1].c_str(), (int)none.empty(), (int)none.size(), (int)(none.begin() == none.end()));
    try { ar.at(4); } catch (const std::out_of_range &) { std::printf("out_of_range\n"); }
    return 0;
}
