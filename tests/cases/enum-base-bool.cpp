// A refusal case up to 1.28 (enum-base-bool-refused): cpp11 1.90 compiles it, and its output and exit status are clang's.
// [dcl.enum]/5: the underlying type is an integral type other than bool.
enum Flag : bool { Off, On };
int main() { return Off; }
