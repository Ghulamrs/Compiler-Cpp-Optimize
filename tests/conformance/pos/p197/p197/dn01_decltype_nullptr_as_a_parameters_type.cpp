// cpp11 2.0 (from the Linux line, 1.91): [dcl.type.simple]/4 - decltype(e) is a type whatever its operand, so
// f(decltype(nullptr) a) declares a function. 1.97 read it as an object and stopped, "expected an expression".
#include <cstdio>

int f(decltype(nullptr) a) { return a == nullptr ? 1 : 0; }
int h(decltype(0) n, decltype(nullptr) = nullptr) { return n + 1; }

int main()
{
    std::printf("%d %d\n", f(nullptr), h(41));
    return 0;
}
