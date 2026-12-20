// **A small leaf called indirectly is kept inside one 64-byte line** at -O2: one
// named in a vtable or a table of function pointers gets `.p2align 6,,L-1` in
// front of its label, which pads exactly when its L bytes would cross a line. A
// leaf called directly is inlined at -O2, so its copy gets nothing, and neither
// does a function that calls. run.sh checks the pads on both x86 targets; the
// pad holds no code, so every level must print the same.
extern "C" int printf(const char *, ...);

struct Shape {
    virtual ~Shape() {}
    virtual int area() const = 0;
};

struct Sq : Shape {
    int s;
    explicit Sq(int v) : s(v) {}
    int area() const { return s * s; }
};

struct Rc : Shape {
    int w, h;
    Rc(int a, int b) : w(a), h(b) {}
    int area() const { return w * h; }
};

int twice(int n) { return n * 2; }
int thrice(int n) { return n * 3; }
int (*const table[])(int) = { twice, thrice };

int direct(int n) { return n + 7; }

int caller(int n) { printf("caller %d\n", n); return n; }

int main() {
    Sq sq(3);
    Rc rc(4, 5);
    const Shape *shapes[] = { &sq, &rc };
    long long sum = 0;
    for (int i = 0; i < 1000; ++i) sum += shapes[i & 1]->area();
    for (int i = 0; i < 10; ++i) sum += table[i & 1](i);
    sum += direct(5);
    printf("sum %lld\n", sum);
    return caller(0);
}
