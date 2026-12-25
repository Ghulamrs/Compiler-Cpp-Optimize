// [basic.lookup.unqual]: a call of the program's own hash, move or swap is not std's template of that name, in a
// function, in a template and in its signature. Up to cpp11 2.13 `move(4)` was std::move and `hash(v)` refused.
#include <cstdio>
#include <functional>
#include <string>
#include <utility>
int hash(int a) { return a + 1; }
int move(int a) { return a + 2; }
int swap(int a) { return a + 3; }
template <class V> auto g(V v) -> decltype(hash(v)) { return hash(v); }
template <class V> auto h(V v) -> decltype(move(v)) { return move(v); }
namespace n { struct Q { int k; }; template <class T> int move(T) { return 100; } int own() { return move(1); } }
int brought() { using std::move; std::string s = "ab"; std::string t = move(s); return (int)t.size(); }
int main() {
    n::Q q = { 1 };
    std::string s = "xyz";
    std::string t = move(s);
    std::printf("%d %d %d %d %d %d %d\n", hash(4), move(4), move(4.5), g(1), h(1), h(2.5), swap(4));
    std::printf("%d %d %d %d\n", n::own(), move(q), brought(), (int)t.size());
    return 0;
}
