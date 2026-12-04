// [dcl.init.ref]/5 with [over.match.copy]/1: the temporary a reference to const binds is copy-initialised, and
// the constructor and the conversion function are equally good.
struct Src;
struct Dst { int how; Dst() : how(0) { } Dst(const Src &) : how(1) { } };
struct Src { operator Dst() const { return Dst(); } };
int main() { Src s; const Dst &r = s; return r.how; }
