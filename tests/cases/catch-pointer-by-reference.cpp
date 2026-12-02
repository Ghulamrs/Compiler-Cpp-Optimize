// A refusal case up to 1.28 (catch-pointer-by-reference-refused): cpp11 1.90 compiles it, and its output and exit status are clang's.
// The runtime hands a handler the pointer itself for a pointer type, so a
// reference to one would bind to a value, not to the exception object.
int g;
int main() {
    try { throw &g; } catch (int *&p) { return *p; }
    return 0;
}
