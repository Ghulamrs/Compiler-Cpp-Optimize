// A reference data member, lvalue and rvalue, to a class of more than 255 bytes, compiled with -g by run.sh: the
// DWARF writer had no reference type and wrote it as a base type the referent's size, `.byte 604`, which the
// assembler refused (cpp11 1.97, found building GRIDE's solve3-cpp11 Debug for arm64-darwin, 2026-12-10).
extern "C" int printf(const char *, ...);

struct Big { char b[600]; int k; };

struct Hold {
    Big &r;
    int &&t;
    Hold(Big &b, int &&x);
};

// out of line: clang emits only the C2 form of one written in its class, on x86_64-linux
Hold::Hold(Big &b, int &&x) : r(b), t(static_cast<int &&>(x)) {}

int main() {
    Big a;
    a.k = 4;
    int z = 3;
    Hold h(a, static_cast<int &&>(z));
    h.r.k += 10;
    printf("%d %d %d\n", h.r.k, h.t, a.k);
    return 0;
}
