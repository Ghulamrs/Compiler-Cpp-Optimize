// [dcl.enum]/1: a variable declared with an enumeration that has no name is of that type, not an int.
enum { P, Q } v;
int main() {
    v = 1;
    return v;
}
