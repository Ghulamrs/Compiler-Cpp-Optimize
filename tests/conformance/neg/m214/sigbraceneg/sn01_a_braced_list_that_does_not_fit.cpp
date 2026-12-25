// [temp.deduct]/8: a braced list in a signature that does not fit its parameter - two elements for a class of one
// member - leaves no specialization, and the call is refused.
struct E { int exact() const { return 4; } int two() const { return 2; } };
struct P { int a; };
int f(P p) { return p.a; }
template <class T> auto h(const T &v) -> decltype(f({v.exact(), v.two()})) { return 1; }
int main() {
    E e;
    return h(e);
}
