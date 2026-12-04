// [tuple], [pairs], [function.objects], [util.smartptr.hash]: the forms of use, one after another - among them
// what 1.75 mended: tuple_cat with a pair, tuple_element of a const pair, a tuple of an rvalue reference copied,
// make_tuple with std::ref, a function assigned nullptr, and the hash of a unique_ptr and a shared_ptr.
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

struct MoveOnly {
    int v;
    explicit MoveOnly(int v) : v(v) {}
    MoveOnly(MoveOnly &&o) : v(o.v) { o.v = -1; }
    MoveOnly &operator=(MoveOnly &&o) { v = o.v; o.v = -1; return *this; }
    MoveOnly(const MoveOnly &) = delete;
};
struct Counted {
    static int copies, moves;
    Counted() {}
    Counted(const Counted &) { copies++; }
    Counted(Counted &&) { moves++; }
    Counted &operator=(const Counted &) { copies++; return *this; }
    Counted &operator=(Counted &&) { moves++; return *this; }
};
int Counted::copies = 0, Counted::moves = 0;
struct Acc {
    int total;
    int add(int a, int b) { total += a + b; return total; }
    int get() const { return total; }
};
int sub(int a, int b) { return a - b; }
std::tuple<int, std::string, double> three() { return std::make_tuple(1, std::string("one"), 1.5); }

int main() {
    // tuple: made, read, assigned, compared, joined
    std::tuple<int, std::string, double> t(7, "seven", 7.5);
    std::tuple<long, std::string, float> u(t);                     // converting copy
    std::tuple<int, std::string, double> v = three();
    std::get<0>(v) += 10;
    int a; std::string b; double c;
    std::tie(a, b, c) = t;
    std::tie(std::ignore, b, std::ignore) = v;
    std::printf("%d %s %.1f | %ld %s %.1f | %d %s\n", a, std::get<1>(t).c_str(), c, std::get<0>(u), std::get<1>(u).c_str(),
                (double)std::get<2>(u), std::get<0>(v), b.c_str());
    std::printf("%d %d %d %d %d %d\n", (int)(t == t), (int)(t != v), (int)(t < v), (int)(v > t), (int)(t <= t), (int)(t >= v));
    auto joined = std::tuple_cat(t, std::make_tuple('x', 2u), std::tuple<>(), std::make_pair(3L, 4.5f));
    std::printf("%d %d %c %u %ld %.1f\n", (int)std::tuple_size<decltype(joined)>::value, std::get<0>(joined), std::get<3>(joined),
                std::get<4>(joined), std::get<5>(joined), (double)std::get<6>(joined));
    int n = 1;
    auto refs = std::make_tuple(std::ref(n), std::cref(n), n);
    std::get<0>(refs) = 5;
    std::printf("%d %d %d\n", n, std::get<1>(refs), std::get<2>(refs));
    std::tuple<int, int> p2(std::make_pair(3, 4));
    std::tuple<long, long> p3;
    p3 = std::make_pair(5, 6);
    std::swap(p2, p2);
    std::tuple<MoveOnly, int> mo(MoveOnly(9), 1);
    std::tuple<MoveOnly, int> mo2(std::move(mo));
    std::printf("%d %d %ld %ld %d %d\n", std::get<0>(p2), std::get<1>(p2), std::get<0>(p3), std::get<1>(p3), std::get<0>(mo2).v,
                std::get<0>(mo).v);
    std::tuple<Counted, Counted> cc;
    Counted::copies = Counted::moves = 0;
    std::tuple<Counted, Counted> cc2(cc);
    std::tuple<Counted, Counted> cc3(std::move(cc));
    cc2 = cc3;
    cc2 = std::move(cc3);
    std::printf("copies %d moves %d\n", Counted::copies, Counted::moves);
    std::tuple<int &, const std::string &> view(n, b);
    std::get<0>(view) = 6;
    std::tuple<int &&> fw = std::forward_as_tuple(std::move(n));
    std::printf("%d %s %d\n", n, std::get<1>(view).c_str(), std::get<0>(fw));
    std::printf("%d %d\n", (int)std::is_same<std::tuple_element<1, std::tuple<int, char, long> >::type, char>::value,
                (int)std::is_same<std::tuple_element<0, const std::pair<int, char> >::type, const int>::value);

    // pair
    std::pair<int, std::string> p(1, "one"), q = std::make_pair(2, std::string("two"));
    std::pair<long, std::string> conv(p);
    std::pair<std::string, std::vector<int> > pw(std::piecewise_construct, std::forward_as_tuple(3, 'z'), std::forward_as_tuple(2, 9));
    std::swap(p, q);
    std::printf("%d %s %d %s %ld | %s %d %d | %d %d %d\n", p.first, p.second.c_str(), q.first, q.second.c_str(), conv.first,
                pw.first.c_str(), (int)pw.second.size(), pw.second[1], (int)(p < q), (int)(p == q), (int)(q <= p));
    std::printf("%d %s %d\n", std::get<0>(p), std::get<1>(p).c_str(), (int)std::tuple_size<std::pair<int, char> >::value);
    std::map<std::pair<std::string, int>, std::string> names;
    names[std::make_pair(std::string("k"), 1)] = "first";
    names.insert(std::make_pair(std::make_pair(std::string("k"), 2), std::string("second")));
    names.emplace(std::piecewise_construct, std::forward_as_tuple("j", 0), std::forward_as_tuple(3, '!'));
    for (auto &e : names) std::printf("%s%d=%s ", e.first.first.c_str(), e.first.second, e.second.c_str());
    std::printf("\n");

    // function objects
    using namespace std::placeholders;
    Acc acc = { 0 };
    std::function<int(int, int)> f = sub;
    std::function<int(int, int)> g = std::bind(sub, _2, _1);
    auto h = std::bind(&Acc::add, &acc, _1, 10);
    auto nested = std::bind(sub, std::bind(sub, _1, 1), _2);
    std::function<int()> k = std::bind(&Acc::get, std::cref(acc));
    auto mf = std::mem_fn(&Acc::add);
    auto md = std::mem_fn(&Acc::total);
    const int f1 = f(9, 4), g1 = g(9, 4), h1 = h(5), n1 = nested(10, 3), k1 = k(), m1 = mf(acc, 1, 1), d1 = md(acc);
    std::printf("%d %d %d %d %d %d %d\n", f1, g1, h1, n1, k1, m1, d1);
    std::function<int(int, int)> empty;
    try { empty(1, 2); } catch (const std::bad_function_call &) { std::printf("bad_function_call\n"); }
    f = nullptr;
    std::printf("%d %d %d\n", (int)(bool)f, (int)(f == nullptr), (int)(bool)g);
    std::plus<int> plus;
    std::less<std::string> less;
    std::printf("%d %d %d %d %d\n", plus(2, 3), (int)less("a", "b"), std::multiplies<int>()(4, 5), (int)std::logical_not<bool>()(false),
                std::bit_xor<int>()(6, 3));
    std::reference_wrapper<int> rw = std::ref(n);
    rw.get() = 42;
    std::vector<std::reference_wrapper<int> > rws(2, rw);
    rws[1].get()++;
    std::printf("%d %d\n", n, (int)(std::hash<std::string>()("abc") == std::hash<std::string>()(std::string("abc"))));
    std::unique_ptr<int> up(new int(3));
    std::shared_ptr<int> sp = std::make_shared<int>(4);
    std::printf("%d %d %d\n", (int)(std::hash<std::unique_ptr<int> >()(up) == std::hash<int *>()(up.get())),
                (int)(std::hash<std::shared_ptr<int> >()(sp) == std::hash<int *>()(sp.get())), (int)(std::hash<int>()(7) == std::hash<int>()(7)));
    return 0;
}
