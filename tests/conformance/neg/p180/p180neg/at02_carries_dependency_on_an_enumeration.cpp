// [dcl.attr.depend]/1: the attribute may be applied to the declarator-id of a parameter-declaration or of a
// function declaration.
enum class [[carries_dependency]] E { a };
int main() { return (int)E::a; }
