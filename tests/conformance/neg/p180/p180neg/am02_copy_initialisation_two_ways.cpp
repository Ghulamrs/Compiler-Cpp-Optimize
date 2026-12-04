// [over.match.copy]/1: copy-initialising a Dst from a Src, Dst's constructor from a Src and Src's conversion
// function to Dst are both candidates, and here nothing tells them apart - [over.match.best].
struct Src;
struct Dst { int how; Dst() : how(0) { } Dst(const Src &) : how(1) { } };
struct Src { operator Dst() const { return Dst(); } };
int main() { Src s; Dst d = s; return d.how; }
