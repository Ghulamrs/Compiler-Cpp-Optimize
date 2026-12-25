// [dcl.enum]/10, [dcl.init]/16: an integer converts to an enumeration only by a cast, an enumeration with no name
// included - the typedef names a type of its own, [dcl.enum]/1. Up to cpp11 2.13 the type was int, and this compiled.
typedef enum { Red, Green } Colour;
int main() {
    Colour c = 1;
    return c;
}
