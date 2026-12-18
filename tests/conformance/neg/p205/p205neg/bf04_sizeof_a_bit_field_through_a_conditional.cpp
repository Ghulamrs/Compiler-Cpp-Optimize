// [expr.sizeof]/1: sizeof is not applied to a bit-field, and c ? s.a : s.b is one ([expr.cond]/4).
struct S { int a : 4; int b : 4; int d; } s;
int main() { return (int)sizeof(s.d ? s.a : s.b); }
