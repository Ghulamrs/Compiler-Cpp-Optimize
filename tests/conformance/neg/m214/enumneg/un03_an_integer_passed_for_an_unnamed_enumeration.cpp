// [over.match.viable]/3: no conversion takes an int to the parameter, an enumeration a typedef names.
typedef enum { Red, Green } Colour;
int f(Colour c) { return c; }
int main() { return f(2); }
