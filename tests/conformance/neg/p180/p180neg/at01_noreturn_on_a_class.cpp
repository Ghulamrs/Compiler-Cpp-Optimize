// [dcl.attr.noreturn]/1: the attribute may be applied to the declarator-id in a function declaration.
struct [[noreturn]] S { int v; };
int main() { S s = { 0 }; return s.v; }
