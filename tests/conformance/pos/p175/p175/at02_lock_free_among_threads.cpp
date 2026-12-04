// [atomics.lockfree], [atomics.types.operations.req]: on x86-64 an atomic scalar of 1, 2, 4 or 8 bytes is
// lock-free, the macros say 2, and every operation is indivisible among four threads at once: counters of each
// size come out exact, a lock made of compare_exchange guards a plain variable, and each cell a shared cursor
// hands out is claimed by one thread. (On the C6747 no type is lock-free and no thread starts.)
#include <atomic>
#include <cstdio>
#include <thread>

enum class Colour : unsigned char { red, green, blue };
struct Pair { int a, b; };

template <class T> void integer(const char *what) {
    std::atomic<T> a(static_cast<T>(5));
    T was = a.fetch_add(static_cast<T>(3));
    T e = static_cast<T>(8);
    bool hit = a.compare_exchange_strong(e, static_cast<T>(20));
    T miss = static_cast<T>(1);
    bool hit2 = a.compare_exchange_strong(miss, static_cast<T>(99));
    T x = a.exchange(static_cast<T>(-2));
    a.fetch_sub(static_cast<T>(1));
    T minus3 = a.load();
    a.store(static_cast<T>(0x5a));
    T o = a.fetch_or(static_cast<T>(0x05));
    T n = a.fetch_and(static_cast<T>(0x0f));
    T r = a.fetch_xor(static_cast<T>(0x03));
    T pre = ++a;
    T post = a--;
    a += static_cast<T>(10);
    a -= static_cast<T>(4);
    a |= static_cast<T>(0x40);
    a &= static_cast<T>(0x7e);
    a ^= static_cast<T>(0x01);
    std::printf("%-18s %d %d %lld %d %d %lld %lld %lld | %lld %lld %lld %lld %lld | %lld lock-free %d\n", what, (int)sizeof(T),
                (int)was, (long long)e, (int)hit, (int)hit2, (long long)miss, (long long)x, (long long)minus3,
                (long long)o, (long long)n, (long long)r, (long long)pre, (long long)post, (long long)a.load(), (int)a.is_lock_free());
}

static std::atomic<int> counter(0);
static std::atomic<long long> wide(0);
static std::atomic<unsigned char> narrow(0);
static std::atomic<unsigned short> word(0);
static std::atomic<unsigned> bits(0);
static std::atomic<int> spin(0);
static std::atomic<int *> cursor;
static long long guarded = 0;
static int cells[4096];

static void work(int id) {
    for (int i = 0; i < 20000; ++i) {
        counter.fetch_add(1);
        wide += 0x100000001LL;
        ++narrow;
        word.fetch_add(3);
        bits.fetch_xor(1u << (id + 8));         // each thread flips its own bit an even number of times
        // a lock made of compare_exchange: the plain variable inside it is counted exactly
        int free_ = 0;
        while (!spin.compare_exchange_weak(free_, 1)) free_ = 0;
        ++guarded;
        spin.store(0);
    }
    for (int i = 0; i < 1000; ++i) *cursor.fetch_add(1) = id + 1;      // every cell claimed by exactly one thread
}

int main() {
    integer<signed char>("signed char");
    integer<unsigned char>("unsigned char");
    integer<short>("short");
    integer<unsigned short>("unsigned short");
    integer<int>("int");
    integer<unsigned>("unsigned");
    integer<long>("long");
    integer<long long>("long long");
    integer<unsigned long long>("unsigned long long");
    integer<char16_t>("char16_t");
    integer<char32_t>("char32_t");
    integer<wchar_t>("wchar_t");

    std::atomic<bool> b(false);
    bool bw = b.exchange(true);
    bool be = true;
    bool bh = b.compare_exchange_strong(be, false);
    std::printf("bool %d %d %d %d lock-free %d\n", (int)bw, (int)bh, (int)b.load(), (int)(bool)b, (int)b.is_lock_free());

    std::atomic<Colour> c(Colour::green);
    Colour ce = Colour::red;
    bool ch = c.compare_exchange_strong(ce, Colour::blue);
    Colour cw = c.exchange(Colour::blue);
    std::printf("enum %d %d %d %d lock-free %d\n", (int)ch, (int)ce, (int)cw, (int)c.load(), (int)c.is_lock_free());

    std::atomic<float> f(1.5f);
    float fe = 1.5f;
    bool fh = f.compare_exchange_strong(fe, 2.25f);
    float fw = f.exchange(-0.5f);
    std::atomic<double> d(0.1);
    double de = 0.2;
    bool dh = d.compare_exchange_strong(de, 9.0);
    d.store(3.125);
    std::printf("float %d %.2f %.2f, double %d %.1f %.3f lock-free %d %d\n", (int)fh, fw, f.load(), (int)dh, de, d.load(),
                (int)f.is_lock_free(), (int)d.is_lock_free());

    long data[8] = { 0, 10, 20, 30, 40, 50, 60, 70 };
    std::atomic<long *> p(data + 2);
    long *p0 = p.fetch_add(3);
    long *p1 = p++;
    long *p2 = --p;
    p -= 4;
    long *pe = data + 1;
    bool ph = p.compare_exchange_strong(pe, data + 7);
    std::printf("pointer %ld %ld %ld %ld %d %ld lock-free %d\n", *p0, *p1, *p2, *pe, (int)ph, *p.load(), (int)p.is_lock_free());
    std::atomic<const char *> s("abc");
    const char *s0 = s.fetch_add(1);
    std::printf("%s %c\n", s.load(), *s0);

    std::atomic<Pair> pair(Pair{ 1, 2 });
    Pair want = { 1, 2 };
    bool pairHit = pair.compare_exchange_strong(want, Pair{ 3, 4 });
    Pair got = pair.exchange(Pair{ 5, 6 });
    std::printf("class %d %d %d %d\n", (int)pairHit, got.a, got.b, pair.load().b);

    std::printf("macros %d %d %d %d %d %d %d %d %d %d\n", ATOMIC_BOOL_LOCK_FREE, ATOMIC_CHAR_LOCK_FREE, ATOMIC_CHAR16_T_LOCK_FREE,
                ATOMIC_CHAR32_T_LOCK_FREE, ATOMIC_WCHAR_T_LOCK_FREE, ATOMIC_SHORT_LOCK_FREE, ATOMIC_INT_LOCK_FREE,
                ATOMIC_LONG_LOCK_FREE, ATOMIC_LLONG_LOCK_FREE, ATOMIC_POINTER_LOCK_FREE);
    std::atomic_int free1(4);
    int was = std::atomic_fetch_add(&free1, 6);
    int e2 = 10;
    bool h2 = std::atomic_compare_exchange_strong(&free1, &e2, 1);
    std::atomic_thread_fence(std::memory_order_seq_cst);
    std::printf("free functions %d %d %d %d\n", was, (int)h2, std::atomic_load(&free1), (int)std::atomic_is_lock_free(&free1));

    cursor = cells;
    std::thread t0(work, 0), t1(work, 1), t2(work, 2), t3(work, 3);
    t0.join(); t1.join(); t2.join(); t3.join();
    int claimed = 0, by[5] = { 0, 0, 0, 0, 0 };
    for (int i = 0; i < 4096; ++i) { if (cells[i] != 0) claimed++; by[cells[i]]++; }
    std::printf("threads: %d %lld %d %d %u %lld | %d cells, %d %d %d %d, %d left\n", counter.load(), wide.load(), (int)narrow.load(),
                (int)word.load(), bits.load(), guarded, claimed, by[1], by[2], by[3], by[4], (int)(cells + 4096 - cursor.load()));
    return 0;
}
