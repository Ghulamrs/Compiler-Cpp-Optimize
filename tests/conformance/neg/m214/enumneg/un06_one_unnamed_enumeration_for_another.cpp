// [dcl.enum]/1: two enumerations with no name are two types, and neither converts to the other.
typedef enum { Red, Green } Colour;
typedef enum { Up, Down } Way;
int main() {
    Colour c = Up;
    return c;
}
