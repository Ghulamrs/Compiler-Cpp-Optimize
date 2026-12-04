// [over.match.list]/1: an element of an initializer_list that is itself a braced list is copy-list-initialised
// on its own - by its class's initializer-list constructor where that can hold the items, by its other
// constructors where it cannot - whatever its neighbours in the list chose.
#include <cstdio>
#include <initializer_list>
#include <vector>

struct S {
    const char *how;
    S(std::initializer_list<char>) : how("list<char>") { }
    S(const char *, const char *) : how("two pointers") { }
    S(int) : how("int") { }
};
struct Row {
    int n;
    Row(std::initializer_list<S> l) : n((int)l.size()) { }
};

int main() {
    S a{ "x", "y" }, b{ 'x', 'y' }, c = { "x", "y" };
    std::printf("%s / %s / %s\n", a.how, b.how, c.how);
    std::vector<S> v{ { "x", "y" }, { 'a' }, { 'a', 'b', 'c' }, 7 };
    for (const S &s : v) std::printf("%s / ", s.how);
    std::printf("%d\n", (int)v.size());
    std::vector<S> w{ { "p", "q" }, { "r", "s" } };
    std::printf("%s / %s\n", w[0].how, w[1].how);
    std::vector<S> u{ { 'a' }, { 'b', 'c' } };
    std::printf("%s / %s\n", u[0].how, u[1].how);
    Row r{ { "x", "y" }, { 'z' } };
    std::printf("%d\n", r.n);
    return 0;
}
