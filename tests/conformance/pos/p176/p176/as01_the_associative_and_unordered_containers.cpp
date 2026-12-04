// [associative], [unord], [container.adaptors]: the members and C++11's additions - among them `m.insert({ "e", 5 })`
// after `m.insert(std::make_pair("d", 4))`, which until 1.76 was refused: the specialization of insert's template
// the earlier call made stood beside insert(const value_type &) as a second taker of the braced list.
#include <algorithm>
#include <cstdio>
#include <functional>
#include <iterator>
#include <map>
#include <queue>
#include <set>
#include <stack>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

struct Key {
    int k;
    bool operator==(const Key &o) const { return k == o.k; }
};
struct KeyHash { std::size_t operator()(const Key &k) const { return std::hash<int>()(k.k); } };
namespace std { template <> struct hash<Key> { size_t operator()(const Key &k) const { return hash<int>()(k.k * 2); } }; }
struct ByLength { bool operator()(const std::string &a, const std::string &b) const { return a.size() < b.size(); } };

template <class M> void showMap(const char *what, const M &m) {
    std::printf("%s:", what);
    for (const auto &e : m) std::printf(" %s=%d", e.first.c_str(), e.second);
    std::printf("\n");
}
template <class C> void sorted(const char *what, const C &c) {
    std::vector<int> v(c.begin(), c.end());
    std::sort(v.begin(), v.end());
    std::printf("%s:", what);
    for (int e : v) std::printf(" %d", e);
    std::printf("\n");
}

int main() {
    // map
    std::map<std::string, int> m = { { "b", 2 }, { "a", 1 } };
    m["c"] = 3;
    m.insert(std::make_pair("d", 4));
    m.insert({ "e", 5 });
    auto r1 = m.emplace("f", 6);
    auto r2 = m.emplace("a", 99);
    m.emplace_hint(m.end(), "g", 7);
    m.insert(m.begin(), std::pair<const std::string, int>("h", 8));
    showMap("map", m);
    std::printf("%d %d %d %d %d %d %s %d\n", (int)m.size(), (int)r1.second, (int)r2.second, r2.first->second, m.at("c"), (int)m.count("zz"),
                m.lower_bound("c")->first.c_str(), (int)std::distance(m.equal_range("d").first, m.equal_range("d").second));
    try { m.at("zz"); } catch (const std::out_of_range &) { std::printf("out_of_range\n"); }
    m.erase("a");
    m.erase(m.find("b"));
    auto after = m.erase(m.begin(), std::next(m.begin(), 2));
    std::printf("%s %s %s %d\n", after->first.c_str(), m.begin()->first.c_str(), m.rbegin()->first.c_str(), (int)(m.find("a") == m.end()));
    std::map<std::string, int, std::greater<std::string> > down(m.begin(), m.end());
    std::map<std::string, int> moved(std::move(m)), copy(moved);
    copy["z"] = 0;
    std::printf("%s %d %d %d %d %d\n", down.begin()->first.c_str(), (int)m.empty(), (int)moved.size(), (int)(moved < copy), (int)(moved == copy),
                (int)moved.key_comp()("a", "b"));
    std::multimap<int, char> mm = { { 2, 'b' }, { 1, 'a' }, { 2, 'c' }, { 2, 'd' } };
    mm.emplace(1, 'z');
    std::printf("multimap:"); for (auto &e : mm) std::printf(" %d%c", e.first, e.second);
    std::printf(" | %d %d\n", (int)mm.count(2), (int)mm.erase(1));

    // set
    std::set<int> s = { 5, 1, 3 };
    auto i1 = s.insert(3);
    auto i2 = s.emplace(4);
    s.insert({ 9, 8, 1 });
    s.erase(s.begin());
    std::printf("set:"); for (int e : s) std::printf(" %d", e);
    std::printf(" | %d %d %d %d %d %d\n", (int)i1.second, (int)i2.second, *s.lower_bound(6), *s.upper_bound(8), (int)s.count(5), *s.rbegin());
    std::set<std::string, ByLength> byLen = { "ccc", "a", "bb", "dd" };
    std::printf("%d %s %s\n", (int)byLen.size(), byLen.begin()->c_str(), byLen.rbegin()->c_str());
    std::multiset<int> ms = { 2, 2, 1, 2 };
    std::printf("%d %d %d\n", (int)ms.size(), (int)ms.count(2), (int)std::distance(ms.lower_bound(2), ms.upper_bound(2)));

    // unordered
    std::unordered_map<std::string, int> um = { { "x", 1 }, { "y", 2 } };
    um["z"] = 3;
    um.emplace("w", 4);
    um.insert({ "x", 100 });
    um.erase("y");
    int total = 0;
    for (auto &e : um) total += e.second;
    std::printf("%d %d %d %d %d %d %d %d\n", (int)um.size(), total, um.at("z"), (int)um.count("y"), (int)(um.find("w") != um.end()),
                (int)(um.bucket_count() > 0), (int)(um.load_factor() <= um.max_load_factor()), (int)(um.bucket("x") < um.bucket_count()));
    um.rehash(64);
    um.reserve(200);
    std::printf("%d %d %d\n", (int)(um.bucket_count() >= 64), um["x"], (int)um.size());
    std::unordered_set<int> us = { 3, 1, 4, 1, 5 };
    us.insert(9); us.emplace(2); us.erase(4);
    sorted("unordered_set", us);
    std::unordered_multiset<int> ums = { 1, 1, 2 };
    std::unordered_multimap<int, int> umm = { { 1, 10 }, { 1, 11 }, { 2, 20 } };
    auto range = umm.equal_range(1);
    int sum = 0;
    for (auto i = range.first; i != range.second; ++i) sum += i->second;
    std::printf("%d %d %d %d\n", (int)ums.count(1), (int)umm.count(1), sum, (int)(us == std::unordered_set<int>({ 5, 3, 2, 1, 9 })));
    std::unordered_map<Key, int> byKey;
    std::unordered_map<Key, int, KeyHash> byKey2(16);
    std::unordered_set<Key> keys = { { 1 }, { 2 }, { 1 } };
    byKey[Key{ 3 }] = 30; byKey2[Key{ 4 }] = 40;
    std::printf("%d %d %d %d\n", byKey.at(Key{ 3 }), byKey2[Key{ 4 }], (int)keys.size(), (int)byKey.hash_function()(Key{ 1 }) == (int)std::hash<int>()(2));
    std::unordered_map<std::string, std::vector<int> > lists;
    lists["a"].push_back(1); lists["a"].push_back(2); lists.emplace("b", std::vector<int>(3, 7));
    std::unordered_map<std::string, std::vector<int> > lists2(std::move(lists));
    std::printf("%d %d %d %d\n", (int)lists2.size(), (int)lists2["a"].size(), lists2["b"][2], (int)lists.empty());

    // adaptors
    std::stack<int> st;
    st.push(1); st.push(2); st.emplace(3);
    std::queue<std::string> q;
    q.push("a"); q.emplace(2, 'b'); q.push("c");
    std::priority_queue<int> pq;
    for (int e : { 3, 9, 1, 7 }) pq.push(e);
    pq.emplace(8);
    std::priority_queue<int, std::vector<int>, std::greater<int> > minq(pq.size() ? std::greater<int>() : std::greater<int>());
    for (int e : { 3, 9, 1 }) minq.push(e);
    std::printf("%d %d | %s %s %d | %d", st.top(), (int)st.size(), q.front().c_str(), q.back().c_str(), (int)q.size(), pq.top());
    pq.pop(); st.pop(); q.pop();
    std::printf(" %d %d %s %d\n", pq.top(), st.top(), q.front().c_str(), minq.top());
    std::stack<int, std::vector<int> > onVector;
    onVector.push(5);
    std::stack<int> st2(st);
    st2.swap(st);
    std::printf("%d %d %d\n", onVector.top(), (int)(st == st2), (int)st2.size());
    return 0;
}
