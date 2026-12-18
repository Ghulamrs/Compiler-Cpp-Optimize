// [dcl.init.ref]/5, [class.bit]/3: the assignment is an lvalue naming the bit-field, which has no address.
struct S { int a : 4; } s;
int main() { int &r = (s.a = 3); return r; }
