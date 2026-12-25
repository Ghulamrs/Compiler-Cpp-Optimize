// [over.match.best]/2: two conversion function templates that both substitute for the type asked for are ambiguous.
// (Up to cpp11 2.13 the first was never a candidate, and this compiled.)
#include <type_traits>
struct V {
    template <class T, class = typename std::enable_if<std::is_integral<T>::value>::type> operator T() const { return T(7); }
    template <class T, typename std::enable_if<sizeof(T) == sizeof(int), int>::type = 0> operator T() const { return T(8); }
};
int main() {
    V v;
    int i = v;
    return i;
}
