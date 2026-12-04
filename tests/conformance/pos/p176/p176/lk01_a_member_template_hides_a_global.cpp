// [basic.lookup.unqual]/8: inside a member function a name is looked up in the class - and its bases - before
// any namespace, whatever kind of member it names. A member function template of the name of a variable at
// namespace scope is the one called; so is one in a class template, in a member class template, and in a base.
#include <cstdio>

static bool go = false;                  // the program's own names, each also a member's below
static int size = 3;
static double scale = 2.0;
int twice(int x) { return 2 * x; }

struct Plain {
    template <class T> int go(T x) { return (int)x + 1; }
    int run() { return go(4); }
    static int stat() { return size<int>(); }
    template <class T> static int size() { return (int)sizeof(T) * 10; }
};
struct Member {
    int go(int x) { return x + 2; }
    int run() { return go(4); }
};
template <class U> struct InTemplate {
    template <class T> int go(T x) { return (int)x + 3; }
    int run() { return go(4); }
};
template <class U> struct Outer {
    template <class... A> struct bound {
        template <class X> int go(X x) { return (int)x + 4 + (int)sizeof...(A); }
        int run() { return go(4); }
    };
    int run() { bound<int, char> b; return b.run(); }
};
struct Base {
    template <class T> T scale(T x) { return x * 3; }
};
struct Derived : Base {
    int run() { return scale(5); }
};
struct Data {
    int size;
    Data() : size(5) {}
    template <class T> T twice(T x) { return x + x + 1; }
    int run() { return size + twice(1); }
};

int main() {
    Plain p; Member m; InTemplate<int> t; Outer<long> o; Derived d; Data data;
    std::printf("%d %d %d %d %d %d %d\n", p.run(), Plain::stat(), m.run(), t.run(), o.run(), d.run(), data.run());
    // and outside the classes the names are the program's again
    go = true;
    std::printf("%d %d %.1f %d\n", (int)go, size, scale, twice(4));
    return 0;
}
