// A vector of elements that are only their bytes is regrown, copied and cleared as bytes, and a map or
// a set under std::allocator takes its nodes in blocks and reuses an erased one. Neither may be seen:
// the values come back as written, a class element is still built and destroyed once each, and nodes
// survive swap, move, copy, clear and reuse. `live` is what is constructed and not yet destroyed.
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

struct Pod { int a; short b; char c; double d; };

static int live = 0;
struct Counted {
    int v;
    Counted(int x) : v(x) { live++; }
    Counted(const Counted &o) : v(o.v) { live++; }
    ~Counted() { live--; }
    bool operator<(const Counted &o) const { return v < o.v; }
};

static long sumOf(const std::vector<Pod> &v) {
    long s = 0;
    for (std::size_t i = 0; i < v.size(); i++) s += v[i].a * 3 + v[i].b + v[i].c + (long)v[i].d;
    return s;
}

static void vectors() {
    std::vector<Pod> v;
    for (int i = 0; i < 1000; i++) { Pod p = { i, (short)(i * 7), (char)(i % 100), i * 0.5 }; v.push_back(p); }
    std::vector<Pod> w(v);
    long before = sumOf(v);
    v.clear();
    std::printf("pod %ld %ld %u %u\n", before, sumOf(w), (unsigned)v.size(), (unsigned)w.size());
    v = w;
    v.shrink_to_fit();
    std::printf("pod again %ld %d\n", sumOf(v), (int)(v.capacity() == v.size()));
    std::vector<int> n;
    for (int i = 0; i < 77; i++) n.push_back(i * i);
    std::vector<int> m;
    m = n;
    n.clear();
    n.push_back(5);
    std::printf("int %d %d %u %u\n", m[76], n[0], (unsigned)m.size(), (unsigned)n.size());
    std::vector<unsigned char> none, other(none);
    std::printf("empty %u\n", (unsigned)other.size());
    {
        std::vector<Counted> c;
        for (int i = 0; i < 40; i++) c.push_back(Counted(i));
        std::vector<Counted> d(c);
        c.clear();
        std::printf("counted %d %d\n", live, d[39].v);
    }
    std::printf("counted after %d\n", live);
}

static long total(const std::map<int, std::string> &m) {
    long s = 0;
    for (std::map<int, std::string>::const_iterator i = m.begin(); i != m.end(); ++i) s += i->first * (long)i->second.size();
    return s;
}

static void trees() {
    std::map<int, std::string> a, b;
    for (int i = 0; i < 300; i++) a[(i * 37) % 301] = std::string((std::size_t)(i % 9 + 1), 'x');
    for (int i = 0; i < 300; i += 3) a.erase((i * 37) % 301);
    for (int i = 0; i < 150; i++) a[1000 + i] = "reused";
    b[1] = "one";
    std::printf("map %u %ld\n", (unsigned)a.size(), total(a));
    a.swap(b);
    std::printf("swapped %u %u %ld\n", (unsigned)a.size(), (unsigned)b.size(), total(b));
    a[2] = "two";
    b.erase(b.begin());
    std::map<int, std::string> c(b);
    std::map<int, std::string> d(std::move(b));
    std::printf("copied %u %ld %ld\n", (unsigned)c.size(), total(c), total(d));
    d.clear();
    d[7] = "seven";
    c = d;
    a = std::move(c);
    std::printf("cleared %u %u %ld\n", (unsigned)d.size(), (unsigned)a.size(), total(a));
    {
        std::set<Counted> s;
        for (int i = 0; i < 200; i++) s.insert(Counted((i * 53) % 211));
        for (int i = 0; i < 200; i += 2) s.erase(Counted((i * 53) % 211));
        for (int i = 0; i < 50; i++) s.insert(Counted(500 + i));
        std::multiset<Counted> t(s.begin(), s.end());
        t.insert(Counted(500));
        std::printf("set %u %u %d %d\n", (unsigned)s.size(), (unsigned)t.size(), live, s.begin()->v);
    }
    std::printf("set after %d\n", live);
}

int main() {
    vectors();
    trees();
    return 0;
}
