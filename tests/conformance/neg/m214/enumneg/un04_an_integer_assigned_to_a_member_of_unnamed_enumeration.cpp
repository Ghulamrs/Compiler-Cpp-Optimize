// [dcl.enum]/1: a member declared with an enumeration that has no name is of that type, not an int.
struct S { enum { X, Y } m; };
int main() {
    S s;
    s.m = 1;
    return s.m;
}
