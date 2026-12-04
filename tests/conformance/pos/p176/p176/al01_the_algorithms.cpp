// [algorithms], [iterators], [numeric.ops]: each algorithm once, C++11's among them.
#include <algorithm>
#include <cstdio>
#include <functional>
#include <iterator>
#include <list>
#include <numeric>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

template <class C> void show(const char *what, const C &c) {
    std::printf("%s:", what);
    for (const auto &e : c) std::printf(" %d", (int)e);
    std::printf("\n");
}
bool even(int x) { return x % 2 == 0; }
struct MoveOnly {
    int v;
    explicit MoveOnly(int v) : v(v) {}
    MoveOnly(MoveOnly &&o) noexcept : v(o.v) { o.v = -1; }
    MoveOnly &operator=(MoveOnly &&o) noexcept { v = o.v; o.v = -1; return *this; }
    bool operator<(const MoveOnly &o) const { return v < o.v; }
};

int main() {
    const std::vector<int> a = { 5, 2, 8, 2, 9, 1, 7 };
    std::vector<int> v(a);

    // non-modifying
    std::printf("%d %d %d %d %d %d %d\n", (int)std::all_of(a.begin(), a.end(), [](int x) { return x > 0; }),
                (int)std::any_of(a.begin(), a.end(), even), (int)std::none_of(a.begin(), a.end(), [](int x) { return x > 9; }),
                (int)std::count(a.begin(), a.end(), 2), (int)std::count_if(a.begin(), a.end(), even),
                (int)(std::find(a.begin(), a.end(), 9) - a.begin()), (int)(std::find_if_not(a.begin(), a.end(), [](int x) { return x != 8; }) - a.begin()));
    int sum = 0;
    std::for_each(a.begin(), a.end(), [&sum](int x) { sum += x; });
    const int pat[] = { 2, 9 };
    std::printf("%d %d %d %d %d %d\n", sum, (int)(std::search(a.begin(), a.end(), pat, pat + 2) - a.begin()),
                (int)(std::find_end(a.begin(), a.end(), pat, pat + 1) - a.begin()), (int)(std::find_first_of(a.begin(), a.end(), pat, pat + 2) - a.begin()),
                (int)(std::adjacent_find(a.begin(), a.end(), std::greater<int>()) - a.begin()), (int)(std::search_n(a.begin(), a.end(), 1, 7) - a.begin()));
    std::vector<int> b = { 5, 2, 8, 3 };
    auto mm = std::mismatch(a.begin(), a.begin() + 4, b.begin());
    std::printf("%d %d %d %d %d\n", *mm.first, *mm.second, (int)std::equal(a.begin(), a.begin() + 3, b.begin()),
                (int)std::is_permutation(b.begin(), b.end(), std::vector<int>({ 3, 8, 2, 5 }).begin()),
                (int)std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end()));

    // modifying
    std::vector<int> c(7), d, e(3);
    std::copy(a.begin(), a.end(), c.begin());
    std::copy_if(a.begin(), a.end(), std::back_inserter(d), even);
    std::copy_n(a.begin(), 3, e.begin());
    std::copy_backward(c.begin(), c.begin() + 3, c.end());
    show("copy", c); show("copy_if", d); show("copy_n", e);
    std::vector<std::string> s1 = { "a", "b", "c" }, s2(3);
    std::move(s1.begin(), s1.end(), s2.begin());
    std::move_backward(s2.begin(), s2.begin() + 2, s2.end());
    std::printf("%s%s%s %d\n", s2[0].c_str(), s2[1].c_str(), s2[2].c_str(), (int)s1[0].size());
    std::transform(v.begin(), v.end(), v.begin(), [](int x) { return x * 2; });
    std::transform(v.begin(), v.end(), a.begin(), v.begin(), std::minus<int>());
    std::replace(v.begin(), v.end(), 2, 0);
    std::replace_if(v.begin(), v.end(), [](int x) { return x > 8; }, 8);
    show("transform", v);
    std::fill(e.begin(), e.end(), 4);
    std::fill_n(std::back_inserter(e), 2, 6);
    int next = 10;
    std::generate(c.begin(), c.begin() + 3, [&next] { return next++; });
    std::generate_n(std::back_inserter(e), 2, [&next] { return next++; });
    show("fill", e); show("generate", c);
    v = a;
    v.erase(std::remove(v.begin(), v.end(), 2), v.end());
    v.erase(std::remove_if(v.begin(), v.end(), [](int x) { return x > 8; }), v.end());
    std::vector<int> u = { 1, 1, 2, 2, 2, 3, 1 }, uc;
    u.erase(std::unique(u.begin(), u.end()), u.end());
    std::unique_copy(a.begin(), a.end(), std::back_inserter(uc));
    std::reverse(v.begin(), v.end());
    show("remove", v); show("unique", u);
    std::rotate(v.begin(), v.begin() + 1, v.end());
    std::vector<int> rc, rv;
    std::rotate_copy(a.begin(), a.begin() + 2, a.end(), std::back_inserter(rc));
    std::reverse_copy(a.begin(), a.end(), std::back_inserter(rv));
    std::swap_ranges(rc.begin(), rc.begin() + 2, rv.begin());
    std::iter_swap(rc.begin(), rc.end() - 1);
    show("rotate", v); show("rotate_copy", rc); show("reverse_copy", rv);

    // partitions
    v = a;
    auto mid = std::stable_partition(v.begin(), v.end(), even);
    std::vector<int> evens, odds;
    std::partition_copy(a.begin(), a.end(), std::back_inserter(evens), std::back_inserter(odds), even);
    show("stable_partition", v); show("evens", evens); show("odds", odds);
    std::printf("%d %d %d\n", (int)(mid - v.begin()), (int)std::is_partitioned(v.begin(), v.end(), even),
                (int)(std::partition_point(v.begin(), v.end(), even) - v.begin()));

    // sorting and the sorted
    v = a;
    std::sort(v.begin(), v.end());
    std::vector<int> st = a, ps = a, nth = a, top(3);
    std::stable_sort(st.begin(), st.end(), std::greater<int>());
    std::partial_sort(ps.begin(), ps.begin() + 3, ps.end());
    std::partial_sort_copy(a.begin(), a.end(), top.begin(), top.end(), std::greater<int>());
    std::nth_element(nth.begin(), nth.begin() + 3, nth.end());
    show("sort", v); show("stable_sort", st); show("top", top);
    std::printf("%d %d %d %d %d %d\n", ps[0] * 100 + ps[1] * 10 + ps[2], nth[3], (int)std::is_sorted(v.begin(), v.end()),
                (int)(std::is_sorted_until(a.begin(), a.end()) - a.begin()), (int)std::binary_search(v.begin(), v.end(), 7),
                (int)(std::upper_bound(v.begin(), v.end(), 2) - std::lower_bound(v.begin(), v.end(), 2)));
    auto er = std::equal_range(v.begin(), v.end(), 2);
    std::vector<int> x = { 1, 3, 5 }, y = { 2, 3, 6 }, merged, un, in, df, sd;
    std::merge(x.begin(), x.end(), y.begin(), y.end(), std::back_inserter(merged));
    std::set_union(x.begin(), x.end(), y.begin(), y.end(), std::back_inserter(un));
    std::set_intersection(x.begin(), x.end(), y.begin(), y.end(), std::back_inserter(in));
    std::set_difference(x.begin(), x.end(), y.begin(), y.end(), std::back_inserter(df));
    std::set_symmetric_difference(x.begin(), x.end(), y.begin(), y.end(), std::back_inserter(sd));
    std::vector<int> im = { 1, 4, 2, 3 };
    std::inplace_merge(im.begin(), im.begin() + 2, im.end());
    show("merge", merged); show("union", un); show("intersection", in); show("difference", df); show("symmetric", sd); show("inplace", im);
    std::printf("%d %d\n", (int)(er.second - er.first), (int)std::includes(un.begin(), un.end(), x.begin(), x.end()));

    // heaps, min and max, permutations
    std::vector<int> h = a;
    std::make_heap(h.begin(), h.end());
    h.push_back(10); std::push_heap(h.begin(), h.end());
    std::pop_heap(h.begin(), h.end()); const int popped = h.back(); h.pop_back();
    std::printf("%d %d %d %d", popped, h.front(), (int)std::is_heap(h.begin(), h.end()), (int)(std::is_heap_until(a.begin(), a.end()) - a.begin()));
    std::sort_heap(h.begin(), h.end());
    auto mmx = std::minmax_element(a.begin(), a.end());
    auto mmv = std::minmax(4, 9);
    auto mml = std::minmax({ 3, 1, 4 });
    std::printf(" | %d %d %d %d %d %d %d %d %d %d\n", std::min(3, 4), std::max(3, 4), std::min({ 5, 2, 7 }), std::max({ 5, 2, 7 }, std::less<int>()),
                *std::min_element(a.begin(), a.end()), *std::max_element(a.begin(), a.end()), *mmx.first + *mmx.second, mmv.first * 10 + mmv.second,
                mml.first * 10 + mml.second, (int)std::is_sorted(h.begin(), h.end()));
    std::vector<int> p = { 1, 2, 3 };
    std::next_permutation(p.begin(), p.end());
    std::next_permutation(p.begin(), p.end());
    std::prev_permutation(p.begin(), p.end());
    show("permutation", p);

    // a move-only element sorts and rotates by moves alone
    std::vector<MoveOnly> mo;
    for (int k : { 3, 1, 2 }) mo.emplace_back(k);
    std::sort(mo.begin(), mo.end());
    std::rotate(mo.begin(), mo.begin() + 1, mo.end());
    std::printf("%d %d %d\n", mo[0].v, mo[1].v, mo[2].v);

    // numeric
    std::vector<int> io(5), ps2, ad;
    std::iota(io.begin(), io.end(), 3);
    std::partial_sum(io.begin(), io.end(), std::back_inserter(ps2));
    std::adjacent_difference(a.begin(), a.end(), std::back_inserter(ad));
    show("iota", io); show("partial_sum", ps2); show("adjacent_difference", ad);
    std::printf("%d %d %d %d\n", std::accumulate(a.begin(), a.end(), 0), std::accumulate(a.begin(), a.end(), 1, std::multiplies<int>()) % 1000,
                std::inner_product(x.begin(), x.end(), y.begin(), 0), (int)std::accumulate(s2.begin(), s2.end(), std::string("")).size());

    // iterators
    std::list<int> l = { 1, 2, 3, 4, 5 };
    auto it = l.begin();
    std::advance(it, 2);
    std::istringstream words("7 8 9");
    std::vector<int> read((std::istream_iterator<int>(words)), std::istream_iterator<int>());
    std::ostringstream out;
    std::copy(read.begin(), read.end(), std::ostream_iterator<int>(out, ","));
    std::vector<int> fr;
    std::copy(l.begin(), l.end(), std::back_inserter(fr));
    std::copy(a.begin(), a.begin() + 2, std::inserter(fr, fr.begin() + 1));
    std::vector<std::string> ms = { "p", "q" }, md(std::make_move_iterator(ms.begin()), std::make_move_iterator(ms.end()));
    const int raw[] = { 4, 5, 6 };
    std::printf("%d %d %d %d %s %d %s %d %d %d\n", *it, *std::next(it), *std::prev(it, 2), (int)std::distance(it, l.end()), out.str().c_str(),
                *std::reverse_iterator<std::vector<int>::iterator>(read.end()), md[1].c_str(), (int)ms[1].size(), *std::begin(raw) + *(std::end(raw) - 1),
                (int)(std::end(a) - std::begin(a)));
    show("inserters", fr);
    return 0;
}
