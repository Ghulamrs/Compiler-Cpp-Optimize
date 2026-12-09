// [expr.cond]/3: a D that holds two A subobjects does not bind to a reference to A, so an A lvalue against a D lvalue is
// ill-formed, and no copy of either is made.
struct A { int a; };
struct B1 : A {};
struct B2 : A {};
struct D : B1, B2 {};
int main(int argc, char **) {
    D d;
    A a = { 1 };
    A &r = argc > 1 ? d : a;
    return r.a;
}
