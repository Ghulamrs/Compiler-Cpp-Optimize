// [expr.prim.lambda]/11: an automatic of the enclosing function is named in a lambda's body only through a capture.
int main() { int x = 1; auto f = [](int a) { return a + x; }; return f(1); }
