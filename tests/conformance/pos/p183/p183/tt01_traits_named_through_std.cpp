// [contents]/2 and [basic.lookup.unqual]: the type traits are std's. They are named through `std::`, a
// using-declaration or a using-directive, and a program's own function template `rank` is not hidden by
// std::rank, which nothing brought into the global namespace. Until 1.83 a trait named bare at global scope in an
// expression was std's, and `rank(x)` of the program's own template was refused as the class template.
#include <cstdio>
#include <type_traits>

template <class T> int rank(const T &) { return 7; }

namespace la {
template <class T> int extent(const T &) { return 8; }
}

namespace user {
using std::is_same;
inline int same() { return is_same<int, int>::value ? 1 : 0; }
}

int main() {
    using namespace la;
    std::printf("%d %d %d\n", user::same(), (int)std::is_same<int, long>::value, rank(1.0));
    std::printf("%d %d %d\n", (int)std::rank<int[2][3]>::value, (int)std::extent<int[4]>::value, extent(2));
    return 0;
}
