// [class.base.init]/8 and [intro.execution]/10: a member a constructor's list leaves out is default-initialised,
// its constructor's default arguments evaluated there, and their temporaries destroyed once it is built. Until 1.81
// they were left pending, and destroyed at the end of the next inline member function's first statement - on that
// function's frame, a guard on its `this` and a destructor on its stack: a long long parameter arrived as 0.
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

static int made = 0, gone = 0;
struct Tag {
    int v;
    Tag() : v(7) { made++; }
    Tag(const Tag &o) : v(o.v) { made++; }
    ~Tag() { gone++; }
};
struct Uses {
    int v;
    explicit Uses(const Tag &t = Tag()) : v(t.v) {}
};

class Names {
public:
    Names() {}
    int id(const std::string &key);
    const std::string &name(int v) const { return names_[static_cast<std::size_t>(v)]; }
    long long weigh(long long w) const { return w * 2; }
private:
    std::unordered_map<std::string, int> ids_;
    std::vector<std::string> names_;
};
int Names::id(const std::string &key) {
    std::unordered_map<std::string, int>::const_iterator it = ids_.find(key);
    if (it != ids_.end()) return it->second;
    int v = static_cast<int>(names_.size());
    ids_[key] = v;
    names_.push_back(key);
    return v;
}

class Holder {
public:
    Holder() : k_(3) {}
    int both() const { return u_.v + w_.v + k_; }
    long long pass(long long x) const { return x; }
private:
    Uses u_;
    int k_;
    Uses w_;
};

int main() {
    Names ng;
    ng.id("source");
    ng.id("target");
    ng.id("source");
    std::printf("%s %s %lld\n", ng.name(0).c_str(), ng.name(1).c_str(), ng.weigh(10));
    {
        int before = made - gone;
        Holder h;
        std::printf("%d %lld %d\n", h.both(), h.pass(10000000000LL), made - gone - before);
    }
    std::printf("made == gone: %d\n", made == gone);
    return made == gone ? 0 : 1;
}
