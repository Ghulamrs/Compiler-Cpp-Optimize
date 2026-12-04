// [alg.sorting], [alg.modifying.operations]: an algorithm that rearranges a range asks that an element can be
// moved and swapped, not copied - a vector of a move-only type is sorted, heaped, partitioned, rotated,
// reversed, made unique and has elements removed, by moves alone.
#include <algorithm>
#include <cstdio>
#include <functional>
#include <iterator>
#include <memory>
#include <utility>
#include <vector>

struct Only {
    int v;
    explicit Only(int v) : v(v) {}
    Only(Only &&o) noexcept : v(o.v) { o.v = -1; }
    Only &operator=(Only &&o) noexcept { v = o.v; o.v = -1; return *this; }
    Only(const Only &) = delete;
    Only &operator=(const Only &) = delete;
    bool operator<(const Only &o) const { return v < o.v; }
    bool operator==(const Only &o) const { return v == o.v; }
};
std::vector<Only> make(std::initializer_list<int> values) {
    std::vector<Only> out;
    for (int x : values) out.emplace_back(x);
    return out;
}
void show(const char *what, const std::vector<Only> &v) {
    std::printf("%s:", what);
    for (const Only &e : v) std::printf(" %d", e.v);
    std::printf("\n");
}
bool even(const Only &o) { return o.v % 2 == 0; }
bool down(const Only &a, const Only &b) { return b.v < a.v; }

int main() {
    std::vector<Only> v = make({ 5, 2, 8, 2, 9, 1, 7, 3, 6, 4, 12, 11, 10, 15, 14, 13, 18, 17, 16, 20, 19 });
    std::sort(v.begin(), v.end());
    show("sort", v);
    std::sort(v.begin(), v.end(), down);
    show("sort down", v);
    std::stable_sort(v.begin(), v.end());
    show("stable_sort", v);
    v = make({ 5, 2, 8, 2, 9, 1, 7 });
    std::partial_sort(v.begin(), v.begin() + 3, v.end());
    std::printf("partial_sort: %d %d %d\n", v[0].v, v[1].v, v[2].v);
    v = make({ 5, 2, 8, 2, 9, 1, 7 });
    std::nth_element(v.begin(), v.begin() + 3, v.end());
    std::printf("nth_element: %d\n", v[3].v);

    v = make({ 5, 2, 8, 2, 9, 1, 7 });
    std::make_heap(v.begin(), v.end());
    v.emplace_back(10);
    std::push_heap(v.begin(), v.end());
    std::pop_heap(v.begin(), v.end());
    std::printf("heap: %d %d\n", v.back().v, v.front().v);
    v.pop_back();
    std::sort_heap(v.begin(), v.end());
    show("sort_heap", v);

    std::stable_partition(v.begin(), v.end(), even);
    show("stable_partition", v);
    std::printf("partition: %d\n", (int)(std::partition(v.begin(), v.end(), even) - v.begin()));
    std::sort(v.begin(), v.end());
    std::rotate(v.begin(), v.begin() + 2, v.end());
    show("rotate", v);
    std::reverse(v.begin(), v.end());
    show("reverse", v);
    v.erase(std::unique(v.begin(), v.end()), v.end());
    v.erase(std::remove_if(v.begin(), v.end(), even), v.end());
    show("unique, remove_if", v);
    std::swap(v.front(), v.back());
    std::iter_swap(v.begin(), v.begin() + 1);
    std::swap_ranges(v.begin(), v.begin() + 1, v.end() - 1);
    show("swaps", v);
    std::vector<Only> to;
    std::move(v.begin(), v.end(), std::back_inserter(to));
    std::printf("moved: %d %d %d\n", (int)to.size(), to[0].v, v[0].v);
    std::vector<Only> merged = make({ 1, 4, 2, 3 });
    std::inplace_merge(merged.begin(), merged.begin() + 2, merged.end());
    std::next_permutation(merged.begin(), merged.end());
    show("inplace_merge, next_permutation", merged);
    std::printf("%d %d %d\n", std::min_element(merged.begin(), merged.end())->v, std::max_element(merged.begin(), merged.end())->v,
                (int)std::is_sorted(to.begin(), to.end()));

    // a container of unique_ptr, the commonest move-only element
    std::vector<std::unique_ptr<int> > owned;
    for (int x : { 3, 1, 2 }) owned.emplace_back(new int(x));
    std::sort(owned.begin(), owned.end(), [](const std::unique_ptr<int> &a, const std::unique_ptr<int> &b) { return *a < *b; });
    std::reverse(owned.begin(), owned.end());
    std::printf("%d %d %d\n", *owned[0], *owned[1], *owned[2]);
    return 0;
}
