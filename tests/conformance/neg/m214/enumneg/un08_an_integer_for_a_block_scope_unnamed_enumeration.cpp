// [dcl.enum]/1: an enumeration with no name declared in a block is a type of its own as well.
int main() {
    typedef enum { A, B } Local;
    Local l = 0;
    enum { P, Q } v = P;
    v = 1;
    return l + v;
}
