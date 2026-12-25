// [expr.ass]/3 with [dcl.enum]/10: an integer is not assigned to an enumeration that has no name either.
typedef enum { Red, Green } Colour;
int main() {
    Colour c = Red;
    c = 3;
    return c;
}
