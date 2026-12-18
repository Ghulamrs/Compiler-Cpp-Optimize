// [dcl.init.ref]/5: a non-const lvalue reference does not bind to a bit-field ([class.bit]/3), named through ?: or not.
struct S { int a : 4; int b : 4; int d; } s;
int main() { int &r = (s.d ? s.a : s.b); return r; }
