// [dcl.init.aggr]/2: each member of an aggregate is copy-initialised from its initialiser, so a member of
// class Dst given a Src meets the same two candidates, equally good.
struct Src;
struct Dst { int how; Dst() : how(0) { } Dst(const Src &) : how(1) { } };
struct Src { operator Dst() const { return Dst(); } };
struct Holds { Dst m; };
int main() { Src s; Holds h = { s }; return h.m.how; }
