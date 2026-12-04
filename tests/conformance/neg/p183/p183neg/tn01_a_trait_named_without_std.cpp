// [contents]/2 and [basic.lookup.unqual]: `is_same` is std's, and nothing here brings it to the global namespace.
// Until 1.83 a class template of std named bare in an expression was found all the same.
#include <type_traits>
int main() { return is_same<int, int>::value ? 0 : 1; }
