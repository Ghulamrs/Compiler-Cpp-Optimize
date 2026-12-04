// [temp.deduct.type]/9: `C<T...>` with C a template template parameter deduces from a specialization of a
// template that lists its parameters one by one - std::vector<int, allocator<int>>, std::map's four, a pair -
// as from a variadic one; the pack takes every argument.
#include <cstdio>
#include <vector>
#include <map>
#include <list>
#include <string>
#include <utility>
#include <tuple>

template <template <class...> class C, class... T> int sizeOf(const C<T...> &c) { return (int)c.size(); }
template <template <class...> class C, class... T> int arity(const C<T...> &) { return (int)sizeof...(T); }
template <template <class...> class C, class First, class... Rest> First firstOf(const C<First, Rest...> &c) { return *c.begin(); }
template <template <class...> class C, class... T> C<T...> same(const C<T...> &c) { return c; }
template <class A, class B> struct Two { A a; B b; };
template <class A> struct One { A a; };
template <class... T> struct Many { int n() const { return (int)sizeof...(T); } };
template <template <class...> class L, template <class...> class R, class... T> int both(const L<T...> &, const R<T...> &) { return (int)sizeof...(T); }

int main() {
    std::vector<int> v = { 1, 2, 3 };
    std::list<std::string> l = { "a", "b" };
    std::map<int, double> m; m[1] = 2.5;
    Two<int, char> two = { 7, 'x' }; One<long> one = { 9L }; Many<int, int, int> many; Many<> none;
    std::printf("%d %d %d\n", sizeOf(v), sizeOf(l), sizeOf(m));
    std::printf("%d %d %d %d %d %d\n", arity(v), arity(l), arity(m), arity(two), arity(one), arity(many));
    std::printf("%d %s %d\n", firstOf(v), firstOf(l).c_str(), arity(none));
    std::printf("%d %d %c\n", (int)same(v).size(), same(two).a, same(two).b);
    std::pair<int, char> p(1, 'c'); Two<int, char> q = { 2, 'd' };
    std::printf("%d %d\n", both(p, q), arity(std::make_tuple(1, 2.0, 'c', "s")));
    return 0;
}
