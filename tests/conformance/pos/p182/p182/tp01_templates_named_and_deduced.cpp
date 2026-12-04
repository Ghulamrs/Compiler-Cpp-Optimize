// Templates, each refused until 1.82: a class's nested type named unqualified in the parameter list of a member
// defined outside its class template ([basic.scope.class]/1); `template <class T, Hook T::*M>` of a namespace,
// used from outside it; a partial specialization that leaves out a defaulted argument; a static data member of a
// partial specialization defined outside it; `X{r}` for the injected-class-name ([temp.local]/1); a typedef of a
// specialization over a class still incomplete ([temp.inst]/1); `std::map<K, V> &` deduced past its defaulted
// `allocator<pair<const K, V>>` ([temp.deduct.type]); and `Agg()` or `: a()` of an aggregate holding an enum class.
#include <cstddef>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

template <typename T> struct A {
    struct S { T v; };
    T get(const S &s) const;
};
template <typename T> T A<T>::get(const S &s) const { return s.v; }

namespace ctr {
struct Hook { Hook *next; };
template <typename T, Hook T::*Member> struct Accessor { static Hook *hookOf(T &x) { return &(x.*Member); } };
}
struct Item { int value; ctr::Hook hook; };

template <class T, class E = void> struct Tr { static const int v = 0; };
template <class T> struct Box {};
template <class T> struct Tr<Box<T> > { static const int v = 1; };

template <std::size_t... I> struct Seq {};
struct SqF { static constexpr unsigned long long at(unsigned i) { return (unsigned long long)i * i; } };
template <class F, class S> struct Tab;
template <class F, std::size_t... I> struct Tab<F, Seq<I...> > {
    static constexpr unsigned long long v[sizeof...(I)] = { F::at((unsigned)I)... };
};
template <class F, std::size_t... I> constexpr unsigned long long Tab<F, Seq<I...> >::v[sizeof...(I)];

template <int F> struct X {
    int r;
    X(int v) : r(v) {}
    X brace() const { return X{r * F}; }
};

struct Value;
typedef std::pair<std::string, Value> Member;
typedef std::vector<Member> Object;
struct Value { int n; Value() : n(0) {} };

// A typedef puts off its own template-id alone: `default_delete<Node>`, which `unique_ptr<Node>` makes as its
// default, is made where it is read (found when the trial's projects were built again by 1.82).
struct Node;
typedef std::unique_ptr<Node> NodePtr;
struct Node { int v; NodePtr next; explicit Node(int x) : v(x) {} };

template <class K, class V> int count(std::map<K, V> &m) { return static_cast<int>(m.size()); }

enum class E { One = 7, Two };
struct Agg { int n; E e; };
template <class... T> struct H { Agg a; explicit H(T... t) : a(t...) {} };

int main() {
    volatile int two = 2;   // read at run time, so the table is read from memory
    A<int> a;
    A<int>::S s;
    s.v = 3;
    Item it;
    Object o;
    o.push_back(Member("a", Value()));
    o[0].second.n = 7;
    std::map<std::string, int> m;
    m["a"] = 1;
    m["b"] = 2;
    H<> h;
    Agg z = Agg();
    std::printf("%d %d %d %d\n", a.get(s), ctr::Accessor<Item, &Item::hook>::hookOf(it) == &it.hook ? 1 : 0,
                Tr<Box<int> >::v, Tr<int>::v);
    std::printf("%d %d %d %d\n", static_cast<int>(Tab<SqF, Seq<0, 1, 2, 3> >::v[two]), X<16>(2).brace().r,
                o[0].second.n, count(m));
    std::printf("%d %d %d %d\n", h.a.n, static_cast<int>(h.a.e), z.n, static_cast<int>(z.e));
    NodePtr list(new Node(1));
    list->next.reset(new Node(2));
    std::printf("%d %d\n", list->v, list->next->v);
    return 0;
}
