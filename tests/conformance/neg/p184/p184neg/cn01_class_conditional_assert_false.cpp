// [dcl.dcl]/4: a static_assert over a `?:` of class values that folds to false is refused. Since 1.84 such a `?:`
// folds; the arm the condition does not choose is not the answer.
struct P { int r; constexpr P(int v) : r(v) {} };
constexpr P pick(bool b) { return b ? P(3) : P(4); }
static_assert(pick(false).r == 3, "the else arm is 4");
int main() { return 0; }
