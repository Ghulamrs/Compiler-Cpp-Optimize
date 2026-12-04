// [memory], [time], [ratio], [rand.eng], [re]: smart pointers, durations, engines and regular expressions.
#include <chrono>
#include <cstdio>
#include <memory>
#include <random>
#include <ratio>
#include <regex>
#include <string>
#include <utility>
#include <vector>

struct Node : std::enable_shared_from_this<Node> {
    static int alive;
    int v;
    std::weak_ptr<Node> parent;
    std::shared_ptr<Node> child;
    explicit Node(int v) : v(v) { alive++; }
    virtual ~Node() { alive--; }
    std::shared_ptr<Node> self() { return shared_from_this(); }
};
int Node::alive = 0;
struct Leaf : Node {
    Leaf() : Node(99) {}
};
struct Closer {
    int *count;
    void operator()(int *p) const { ++*count; delete p; }
};
std::unique_ptr<Node> make(int v) { return std::unique_ptr<Node>(new Node(v)); }

int main() {
    // unique_ptr
    int closed = 0;
    {
        std::unique_ptr<int> a(new int(1)), b;
        b = std::move(a);
        std::unique_ptr<int, Closer> c(new int(2), Closer{ &closed });
        std::unique_ptr<int[]> arr(new int[3]);
        arr[0] = 5; arr[2] = 7;
        std::unique_ptr<Node> n = make(3);
        std::unique_ptr<Node> base(new Leaf());
        int *raw = b.release();
        b.reset(raw);
        b.swap(a);
        std::printf("%d %d %d %d %d %d %d %d %d\n", (int)(bool)b, *a, *c, arr[0] + arr[2], n->v, base->v, (int)(b == nullptr), (int)(a != b),
                    (int)(sizeof(std::unique_ptr<int>) == sizeof(int *)));
        std::vector<std::unique_ptr<Node> > owned;
        owned.push_back(make(4));
        owned.emplace_back(new Node(5));
        owned.push_back(std::move(n));
        std::printf("%d %d %d\n", Node::alive, (int)(n.get() == nullptr), owned[2]->v);
    }
    std::printf("%d %d\n", closed, Node::alive);

    // shared_ptr and weak_ptr
    {
        std::shared_ptr<Node> p = std::make_shared<Node>(1);
        std::shared_ptr<Node> q = p, r(new Leaf()), fromUnique(make(7));
        std::weak_ptr<Node> w = p;
        p->child = std::make_shared<Node>(2);
        p->child->parent = p;
        // The counts are read first: beside them in one call, the temporaries of lock() and self() would be counted
        // or not as the arguments happen to be evaluated.
        const long pCount = p.use_count(), rCount = r.use_count();
        const bool pUnique = p.unique();
        std::printf("%ld %ld %d %d %d %d %d\n", pCount, rCount, (int)pUnique, (int)w.expired(), w.lock()->v,
                    p->child->parent.lock()->v, p->self().get() == p.get());
        std::shared_ptr<Leaf> down = std::dynamic_pointer_cast<Leaf>(r);
        std::shared_ptr<Leaf> none = std::dynamic_pointer_cast<Leaf>(p);
        std::shared_ptr<const Node> cn = p;
        std::shared_ptr<Node> back = std::const_pointer_cast<Node>(cn);
        std::shared_ptr<void> erased = r;
        std::shared_ptr<int> alias(p, &p->v);
        int freed = 0;
        std::shared_ptr<int> custom(new int(8), [&freed](int *x) { freed++; delete x; });
        std::printf("%d %d %ld %d %d %d\n", (int)(bool)down, (int)(bool)none, p.use_count(), *alias, (int)(std::static_pointer_cast<Node>(erased) == r),
                    (int)(p < q || q < p));
        q.reset(); back.reset(); cn.reset(); alias.reset(); custom.reset();
        p.reset(new Node(9));
        std::printf("%d %d %d %ld %d\n", freed, (int)w.expired(), (int)(bool)w.lock(), w.use_count(), Node::alive);
        try { std::shared_ptr<Node> gone(w); } catch (const std::bad_weak_ptr &) { std::printf("bad_weak_ptr\n"); }
        std::shared_ptr<Node> m = std::allocate_shared<Node>(std::allocator<Node>(), 11);
        std::printf("%d %d %d\n", m->v, (int)std::owner_less<std::shared_ptr<Node> >()(m, m), (int)(std::get_deleter<Closer>(m) == nullptr));
    }
    std::printf("%d\n", Node::alive);
    int value = 3;
    std::printf("%d %d %d\n", (int)(std::addressof(value) == &value), (int)std::pointer_traits<int *>::pointer_to(value)[0],
                (int)std::is_same<std::allocator_traits<std::allocator<int> >::pointer, int *>::value);
    std::allocator<std::string> al;
    std::string *block = al.allocate(2);
    std::allocator_traits<std::allocator<std::string> >::construct(al, block, 3, 'z');
    std::uninitialized_fill_n(block + 1, 1, std::string("u"));
    std::printf("%s %s\n", block[0].c_str(), block[1].c_str());
    std::allocator_traits<std::allocator<std::string> >::destroy(al, block);
    block[1].~basic_string();
    al.deallocate(block, 2);

    // chrono and ratio
    using namespace std::chrono;
    const seconds s(90);
    const minutes m = duration_cast<minutes>(s);
    const milliseconds ms = s + milliseconds(250);
    const duration<double> half = milliseconds(500);
    const hours h(2);
    std::printf("%lld %lld %lld %.2f %lld %lld %d %d %d\n", (long long)s.count(), (long long)m.count(), (long long)ms.count(), half.count(),
                (long long)duration_cast<seconds>(h).count(), (long long)(ms % seconds(1)).count(), (int)(s > minutes(1)), (int)(seconds(60) == minutes(1)),
                (int)((s / 2).count()));
    std::printf("%lld %lld %lld %lld %d %d\n", (long long)(microseconds(1) - nanoseconds(1)).count(), (long long)duration_cast<microseconds>(ms).count(),
                (long long)(h * 3).count(), (long long)(seconds(7) / seconds(2)), (int)duration<int, std::ratio<1, 4> >(8).count(),
                (int)duration_cast<seconds>(duration<int, std::ratio<1, 4> >(8)).count());
    const steady_clock::time_point t0 = steady_clock::now();
    const steady_clock::time_point t1 = t0 + milliseconds(5);
    const system_clock::time_point epoch = system_clock::from_time_t(0);
    std::printf("%d %lld %d %d %d %lld\n", (int)steady_clock::is_steady, (long long)duration_cast<milliseconds>(t1 - t0).count(), (int)(t1 > t0),
                (int)(steady_clock::now() >= t0), (int)(system_clock::now() > epoch), (long long)system_clock::to_time_t(epoch + hours(24)));
    typedef std::ratio_add<std::ratio<1, 2>, std::ratio<1, 3> > sum;
    typedef std::ratio_multiply<std::ratio<2, 3>, std::ratio<3, 4> > prod;
    std::printf("%lld/%lld %lld/%lld %d %d %lld %lld\n", (long long)sum::num, (long long)sum::den, (long long)prod::num, (long long)prod::den,
                (int)std::ratio_less<std::ratio<1, 3>, std::ratio<1, 2> >::value, (int)std::ratio_equal<std::ratio<2, 4>, std::ratio<1, 2> >::value,
                (long long)std::milli::den, (long long)std::kilo::num);

    // the engines: the standard gives each one's 10000th value
    std::mt19937 mt;
    std::mt19937_64 mt64;
    std::minstd_rand0 lc0;
    std::minstd_rand lc;
    std::ranlux24_base r24;
    std::ranlux48_base r48;
    std::ranlux24 rl24;
    std::knuth_b kb;
    mt.discard(9999); mt64.discard(9999); lc0.discard(9999); lc.discard(9999); r24.discard(9999); r48.discard(9999); rl24.discard(9999);
    kb.discard(9999);
    std::printf("%lu %llu %lu %lu %lu %llu %lu %lu\n", (unsigned long)mt(), (unsigned long long)mt64(), (unsigned long)lc0(), (unsigned long)lc(),
                (unsigned long)r24(), (unsigned long long)r48(), (unsigned long)rl24(), (unsigned long)kb());
    std::mt19937 seeded(42), again(42);
    std::seed_seq seq = { 1, 2, 3 };
    std::vector<unsigned> generated(4);
    seq.generate(generated.begin(), generated.end());
    std::mt19937 fromSeq(seq);
    const unsigned long first = (unsigned long)seeded();
    const bool sameBefore = seeded == again;
    again();
    const bool sameAfter = seeded == again;
    const unsigned long fromSeqFirst = (unsigned long)fromSeq();
    std::printf("%lu %d %d %u %lu %lu\n", first, (int)sameBefore, (int)sameAfter, generated[0], fromSeqFirst,
                (unsigned long)(std::mt19937::max() - std::mt19937::min()));

    // regular expressions
    const std::string text = "id=42; name=alice; id=7";
    std::regex pair("([a-z]+)=([a-z0-9]+)");
    std::smatch found;
    const bool any = std::regex_search(text, found, pair);
    std::printf("%d %s %s %s %d %d %s|%s\n", (int)any, found[0].str().c_str(), found[1].str().c_str(), found.str(2).c_str(), (int)found.size(),
                (int)found.position(0), found.prefix().str().c_str(), found.suffix().str().c_str());
    std::printf("%d %d %d %d\n", (int)std::regex_match("2026-11-19", std::regex("\\d{4}-\\d{2}-\\d{2}")), (int)std::regex_match("abc", std::regex("a.c")),
                (int)std::regex_match("ABC", std::regex("abc", std::regex::icase)), (int)std::regex_match("abcd", std::regex("abc")));
    std::printf("%s %s %s\n", std::regex_replace(text, pair, "$2:$1").c_str(), std::regex_replace(text, std::regex("id"), "ID", std::regex_constants::format_first_only).c_str(),
                std::regex_replace(std::string("a1b22c"), std::regex("[0-9]+"), "#").c_str());
    int count = 0; std::string keys;
    for (std::sregex_iterator i(text.begin(), text.end(), pair), end; i != end; ++i) { count++; keys += (*i)[1].str() + ","; }
    std::string pieces;
    const std::regex separator("; ");
    for (std::sregex_token_iterator i(text.begin(), text.end(), separator, -1), end; i != end; ++i) pieces += "[" + i->str() + "]";
    std::cmatch cm;
    std::regex_search("x=1 yy=22", cm, std::regex("(\\w+)=(\\d+)$"));
    std::printf("%d %s %s %s %s %d\n", count, keys.c_str(), pieces.c_str(), cm[1].str().c_str(), cm[2].str().c_str(), (int)cm[2].matched);
    try { std::regex broken("(unclosed"); } catch (const std::regex_error &e) { std::printf("regex_error %d\n", (int)(e.code() == std::regex_constants::error_paren)); }
    std::printf("%d %d %d %d\n", (int)std::regex_match("aaa", std::regex("a{2,3}")), (int)std::regex_match("ab", std::regex("a|b")),
                (int)std::regex_search("foo.bar", std::regex("\\.b")), (int)std::regex_match("x-y", std::regex("[[:alpha:]]-[^0-9]")));
    return 0;
}
