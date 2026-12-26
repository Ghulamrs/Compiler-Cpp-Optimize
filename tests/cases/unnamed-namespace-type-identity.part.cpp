#include <typeinfo>
namespace { struct E { int a; virtual ~E() {} }; }
const std::type_info &other() { return typeid(E); }
void thrower() { throw E(); }
