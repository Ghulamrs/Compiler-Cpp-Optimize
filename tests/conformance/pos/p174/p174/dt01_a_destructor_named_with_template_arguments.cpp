// [class.dtor]/14 with [expr.pseudo] and [temp.local]/1: an explicit destructor call names the class by a
// type-name, and a template-id is one - `p->~One<int>()`, `p->One<int>::~One<int>()` - as is the template's own
// name inside and outside the class, `p->~One()`; a path may hold a namespace and a template-id, a base may be
// named so, and the same forms follow a dot.
#include <cstdio>
#include <new>
#include <string>
#include <vector>

template <class T> struct One {
    T v;
    One(T v) : v(v) {}
    ~One() { std::printf("~One %d ", (int)v); }
    void again() { this->~One(); }
    void againNamed() { this->~One<T>(); }
};
template <class... A> struct Held {
    ~Held() { std::printf("~Held%d ", (int)sizeof...(A)); }
};
namespace ns {
template <class T, int N> struct Arr {
    ~Arr() { std::printf("~Arr%d ", N); }
};
}
template <class T> struct Wrap {
    T inner;
    Wrap(const T &t) : inner(t) {}
    ~Wrap() { std::printf("~Wrap "); }
};
template <class T> struct Base {
    ~Base() { std::printf("~Base "); }
};
struct Derived : Base<long> {
    ~Derived() { std::printf("~Derived "); }
};
template <class T> void destroyAs(T *p) { p->~T(); }
template <class T> void destroyOne(One<T> *p) { p->~One<T>(); }
template <class T> void destroyPath(One<T> *p) { p->One<T>::~One<T>(); }

int main() {
    char raw[64];
    One<int> *o = new (raw) One<int>(1);
    o->~One<int>();
    o = new (raw) One<int>(2);
    o->One<int>::~One<int>();
    o = new (raw) One<int>(3);
    o->~One();
    o = new (raw) One<int>(4);
    (*o).~One<int>();
    o = new (raw) One<int>(5);
    (*o).One<int>::~One<int>();
    o = new (raw) One<int>(6);
    o->again();
    o = new (raw) One<int>(7);
    o->againNamed();
    std::printf("\n");

    Held<> *h0 = new (raw) Held<>();
    h0->~Held<>();
    Held<int, char> *h2 = new (raw) Held<int, char>();
    h2->~Held<int, char>();
    h2 = new (raw) Held<int, char>();
    h2->~Held();
    Wrap<One<int> > *nested = new (raw) Wrap<One<int> >(One<int>(8));
    std::printf("| ");
    nested->~Wrap<One<int> >();
    std::printf("\n");

    ns::Arr<char, 3> *a = new (raw) ns::Arr<char, 3>();
    a->ns::Arr<char, 3>::~Arr<char, 3>();
    a = new (raw) ns::Arr<char, 3>();
    a->~Arr<char, 3>();
    Derived *d = new (raw) Derived();
    d->Base<long>::~Base<long>();
    d->~Derived();
    std::printf("\n");

    o = new (raw) One<int>(9);
    destroyAs(o);
    o = new (raw) One<int>(10);
    destroyOne(o);
    o = new (raw) One<int>(11);
    destroyPath(o);
    std::printf("\n");

    // the library's own
    typedef std::vector<int> Ints;
    Ints *v = new (raw) Ints(3, 7);
    v->~vector<int>();
    v = new (raw) Ints(2, 5);
    v->std::vector<int>::~vector<int>();
    std::string *s = new (raw) std::string("text");
    s->~basic_string<char>();
    s = new (raw) std::string("more");
    s->std::string::~string();
    int n = 0;
    typedef int Int;
    n.~Int();
    std::printf("done %d\n", n);
    return 0;
}
