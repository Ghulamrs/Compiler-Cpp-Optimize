// [dcl.init.list]/3 and /6, [dcl.fct.default]: an element of a braced list that is itself braced is built by its class's
// initializer_list constructor with that constructor's default arguments, and is destroyed with the array it stands in;
// an empty pair of braces is the default constructor's.
#include <cstdio>
#include <initializer_list>
#include <vector>
int alive = 0, made = 0;
struct Tag { int v; Tag(int n) : v(n) { alive++; } Tag(const Tag &o) : v(o.v) { alive++; } ~Tag() { alive--; } };
struct In {
    int n, k, t;
    In() : n(-1), k(-1), t(-1) { alive++; made++; }
    In(std::initializer_list<int> l, int d = 77, const Tag &g = Tag(5)) : n((int)l.size()), k(d), t(g.v) { alive++; made++; }
    In(const In &o) : n(o.n), k(o.k), t(o.t) { alive++; made++; }
    ~In() { alive--; }
};
struct Out {
    Out(std::initializer_list<In> l) { for (const In &i : l) std::printf("[%d %d %d]", i.n, i.k, i.t); std::printf("\n"); }
};
void take(std::initializer_list<In> l) { for (const In &i : l) std::printf("(%d %d %d)", i.n, i.k, i.t); std::printf(" alive %d\n", alive); }
int main() {
    { Out a = {{1, 2}, {3}}; }   // (the list's own count is take's: when a default's temporary goes is not asked here)
    std::printf("alive %d made %d\n", alive, made);
    { Out b{{1, 2}, {}, {3}}; }
    std::printf("alive %d made %d\n", alive, made);
    { std::initializer_list<In> l = {{4, 5}, {6}}; take(l); }
    std::printf("alive %d made %d\n", alive, made);
    take({{1, 2}, {3}});
    take({{1, 2}, In(), {3}});
    std::printf("alive %d made %d\n", alive, made);
    { std::vector<In> v = {{1, 2, 3}, {4}}; std::printf("%d %d %d %d\n", v[0].n, v[0].k, v[1].n, v[1].t); }
    std::printf("alive %d made %d\n", alive, made);
    std::vector<std::vector<int> > w = {{1, 2}, {3}};
    std::printf("%d %d\n", (int)w.size(), w[1][0]);
    return 0;
}
