// [temp.deduct]/8, [over.match.conv]: every conversion function template dropped - one whose non-type parameter's
// type does not substitute, one whose default argument does not - there is no conversion, and it is an error where
// the conversion is asked for.
#include <type_traits>
struct V {
    template <class T, typename std::enable_if<std::is_floating_point<T>::value, int>::type = 0> operator T() const { return T(2.5); }
    template <class T, class = typename std::enable_if<std::is_pointer<T>::value>::type> operator T() const { return T(); }
};
int main() {
    V v;
    int i = v;
    return i;
}
