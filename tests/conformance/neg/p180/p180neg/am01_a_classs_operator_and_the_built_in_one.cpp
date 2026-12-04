// [over.match.oper]/3 with [over.built]/12: `c + 3` is the member through `Conv(3)` or the built-in
// `double + int` through the conversion function - each the better for one operand, so it is ambiguous.
struct Conv {
    int v;
    Conv(int x) : v(x) { }
    operator double() const { return v; }
    Conv operator+(const Conv &o) const { return Conv(v + o.v); }
};
int main() { Conv c(1); return (c + 3).v; }
