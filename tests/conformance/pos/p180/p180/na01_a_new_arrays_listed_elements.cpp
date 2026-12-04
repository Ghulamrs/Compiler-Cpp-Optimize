// [expr.new]/17 with [class.copy]/31: each listed element of `new T[n]{...}` is built from its initialiser -
// a temporary of T is the element itself, as it is for an array that is not allocated - and the rest are
// value-initialised; delete[] destroys them last first.
#include <cstdio>
#include <string>

static std::string log_;
struct T {
    char id;
    T() : id('0') { log_ += id; }
    explicit T(char c) : id(c) { log_ += c; }
    T(const T &o) : id(o.id) { log_ += '+'; log_ += id; }
    ~T() { log_ += '~'; log_ += id; }
};

int main() {
    { T *p = new T[2]{ T('x'), T('y') }; log_ += '|'; delete[] p; }
    std::printf("%s\n", log_.c_str()); log_.clear();
    { T *p = new T[3]{ T('a') }; log_ += '|'; delete[] p; }
    std::printf("%s\n", log_.c_str()); log_.clear();
    { T a[2] = { T('m'), T('n') }; log_ += '|'; }
    std::printf("%s\n", log_.c_str()); log_.clear();
    { T named('k'); T *p = new T[2]{ named, T('z') }; log_ += '|'; delete[] p; log_ += '|'; }
    std::printf("%s\n", log_.c_str());
    return 0;
}
