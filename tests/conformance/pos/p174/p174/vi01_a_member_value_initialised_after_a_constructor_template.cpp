// [class.base.init]/7 with [dcl.init]/7: `: m()` value-initialises the member - a scalar is zeroed - whatever
// the members before it took to build. Here the member before it is built through a constructor template that
// is instantiated for the first time by that very initialiser, which is what pair's piecewise constructor does
// for a map's element when the key is a pair of a class: `first(std::forward<A1>(...)...), second(...)` with
// nothing in the second pack ([pairs.pair]/14, [map.access]/5).
#include <cstdio>
#include <map>
#include <string>
#include <tuple>
#include <utility>

struct Name {
    std::string text;
    Name(const char *s) : text(s) {}
    template <class A, class B> Name(const std::pair<A, B> &p) : text(p.first) { text += p.second; }
};

struct Counted {
    Name name;
    int count;
    long total;
    double mean;
    const char *note;
    template <class T> Counted(const T &from) : name(from), count(), total(), mean(), note() {}
};

template <class... A> struct Held {
    std::string first;
    int second;
    Held(const char *s, A... a) : first(s), second(a...) {}
};

int main() {
    // every scalar zeroed after a member whose constructor template is first instantiated here
    char raw[sizeof(Counted)];
    for (std::size_t i = 0; i < sizeof raw; ++i) raw[i] = 0x55;
    Counted *c = new (raw) Counted(std::make_pair(std::string("ab"), "cd"));
    std::printf("%s %d %ld %.1f %s\n", c->name.text.c_str(), c->count, c->total, c->mean, c->note == 0 ? "null" : "set");
    c->~Counted();

    // an empty pack in the list is the empty pair of parentheses
    char rawHeld[sizeof(Held<>)];
    for (std::size_t i = 0; i < sizeof rawHeld; ++i) rawHeld[i] = 0x55;
    Held<> *h = new (rawHeld) Held<>("x");
    Held<int> one("y", 7);
    std::printf("%s %d, %s %d\n", h->first.c_str(), h->second, one.first.c_str(), one.second);
    h->~Held<>();

    // a map's element made from an rvalue key that is a pair of a class: the mapped int starts at 0
    std::map<std::pair<std::string, int>, int> counts;
    counts[std::make_pair(std::string("a"), 1)] += 3;
    counts[std::pair<std::string, int>("a", 1)] += 4;
    counts[std::make_pair(std::string("b"), 0)] -= 5;
    std::pair<std::string, int> named(std::string("c"), 2);
    counts[named] += 6;
    for (std::map<std::pair<std::string, int>, int>::const_iterator i = counts.begin(); i != counts.end(); ++i)
        std::printf("%s,%d=%d ", i->first.first.c_str(), i->first.second, i->second);
    std::printf("\n");

    // the element written out, key moved from
    typedef std::pair<std::string, int> K;
    K k(std::string("moved"), 9);
    std::pair<const K, long> v(std::piecewise_construct, std::forward_as_tuple(std::move(k)), std::tuple<>());
    std::printf("%s %d %ld, left %d\n", v.first.first.c_str(), v.first.second, v.second, (int)k.first.size());
    return 0;
}
