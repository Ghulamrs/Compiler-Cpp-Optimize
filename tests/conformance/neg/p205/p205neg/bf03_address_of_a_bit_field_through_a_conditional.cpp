// [expr.unary.op]/4: the address of a bit-field cannot be taken, named through ?: or not ([expr.cond]/4).
struct S { int a : 4; int b : 4; int d; } s;
int main() { int *p = &(s.d ? s.a : s.b); return *p; }
