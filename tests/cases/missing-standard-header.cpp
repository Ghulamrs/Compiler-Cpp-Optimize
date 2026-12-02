// A refusal case up to 1.28 (missing-standard-header-refused): cpp11 1.90 compiles it, and its output and exit status are clang's.
// A C++11 standard header include/ does not hold is refused by name - the
// header's own name and that it is not provided - where it had been "cannot
// find <tuple> - looked in ...". clang with libc++ or libstdc++ compiles this.
#include <tuple>

int main(void) { return 0; }
