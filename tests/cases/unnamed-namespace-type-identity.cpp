#include <cstdio>
#include <typeinfo>
namespace { struct E { int a; virtual ~E() {} }; }
const std::type_info &other(); void thrower();
int main() {
    std::printf("%d %d ", typeid(E) == other(), typeid(E) == typeid(E));
    try { thrower(); } catch (E &) { std::printf("wrong\n"); } catch (...) { std::printf("other\n"); }
    try { throw E(); } catch (E &) { std::printf("own\n"); }
    std::printf("%d\n", typeid(E).name()[0] == '*');
}
