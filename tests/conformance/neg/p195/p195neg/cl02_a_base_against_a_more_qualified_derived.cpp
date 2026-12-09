// [expr.cond]/3.3.1: of two classes one of which is a base of the other, the derived converts to the base only where
// the base's cv is at least the derived's, and no other conversion is tried - a B against a const D is ill-formed,
// though B's copy constructor would take the D. cpp11 1.94 copied it.
struct B { int b; };
struct D : B { int d; };
int main(int argc, char **) {
    B b = { 1 };
    const D cd = D();
    return (argc > 1 ? b : cd).b;
}
