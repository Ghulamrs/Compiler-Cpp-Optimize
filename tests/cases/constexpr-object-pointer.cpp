// A refusal case up to 1.28 (constexpr-object-pointer-refused): cpp11 1.90 compiles it, and its output and exit status are clang's.
// A pointer member is an address, which the object fold does not hold yet: refused by name.
struct N { const char *s; constexpr N(const char *a) : s(a) {} };
constexpr N n("hi");
int main() { return n.s[0]; }
