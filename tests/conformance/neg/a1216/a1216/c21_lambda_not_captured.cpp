// The full-scale audit of 2026-12-16, C21 (w3\dg.cpp): a lambda that names an automatic it did not capture is refused,
// as it must be ([expr.prim.lambda]/12) - but with "'x' was not declared". The words are checked by the diagnostics
// folder (dg10); here only the refusal.
int main() { int x = 1; auto f = [](int a) { return a + x; }; return f(1); }
