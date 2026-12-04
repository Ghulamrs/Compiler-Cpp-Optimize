// [expr.cond]/1 with [class.temporary]/3: only the arm evaluated creates its temporaries, and only those are
// destroyed at the end of the full-expression. Until 1.81 an arm's temporaries were guarded only where the
// conditional's result was a class: `c ? x : atoi(s.substr(k).c_str())` destroyed a string never built, and
// `c ? make().v : 2` the temporary twice where it was.
#include <cstdio>
#include <cstdlib>
#include <string>

static int made = 0, gone = 0;
struct T {
    int v;
    explicit T(int x) : v(x) { made++; }
    T(const T &o) : v(o.v) { made++; }
    ~T() { gone++; }
    int &ref() { return v; }
};
static T make(int x) { return T(x); }
static int global = 50;
static void sink(const T &) {}
static void other() {}

static int parse(const std::string &body) {
    std::size_t comma = body.find(',');
    int m = std::atoi(body.substr(0, comma).c_str());
    int n = comma == std::string::npos ? m : (comma + 1 == body.size() ? -1 : std::atoi(body.substr(comma + 1).c_str()));
    return m * 100 + n;
}

int main() {
    std::printf("%d %d %d\n", parse("2,"), parse("2,3"), parse("4"));
    int sum = 0;
    for (int i = 0; i < 6; i++) {
        int before = made - gone;
        sum += i % 2 ? make(i).v : 2;
        sum += i % 3 == 0 ? 1 : (i % 3 == 1 ? make(10).v : T(20).v + make(1).v);
        double d = i > 2 ? make(i).v * 0.5 : 0.25;
        int len = i % 2 ? (int)std::string("odd, and long enough to leave the small buffer").size() : 0;
        int &lv = i % 2 ? global : make(i).ref();
        (void)lv;
        i % 2 ? sink(T(i)) : other();
        sum += (int)(d * 4) + len;
        if (made - gone != before) std::printf("unbalanced at %d: %d\n", i, made - gone - before);
    }
    std::printf("sum %d, made %d, gone %d\n", sum, made, gone);
    return made == gone ? 0 : 1;
}
