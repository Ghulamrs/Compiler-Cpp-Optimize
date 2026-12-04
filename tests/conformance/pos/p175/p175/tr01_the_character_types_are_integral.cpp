// [meta.unary.cat], [meta.unary.comp], [meta.unary.prop] with [basic.fundamental]/7: wchar_t, char16_t and
// char32_t are integral types, and plain char is signed or unsigned as it is. And [over.ics.rank]/3 for the
// implied object: of two conversion functions to one type the one that fits the object is taken, which is how
// `int x = a;` reads a std::atomic<int> - <atomic> declares `operator T() const volatile` beside `operator T() const`.
#include <cstdio>
#include <type_traits>
#include <atomic>

template <class T> void say(const char *name) {
    std::printf("%-9s integral %d arithmetic %d fundamental %d scalar %d signed %d unsigned %d compound %d | %d %d\n", name,
                (int)std::is_integral<T>::value, (int)std::is_arithmetic<T>::value, (int)std::is_fundamental<T>::value,
                (int)std::is_scalar<T>::value, (int)std::is_signed<T>::value, (int)std::is_unsigned<T>::value,
                (int)std::is_compound<T>::value,
                (int)sizeof(typename std::make_signed<T>::type), (int)std::is_signed<typename std::make_signed<T>::type>::value);
}

struct Both {
    int v;
    operator int() const volatile { return 1; }
    operator int() const { return 2; }
    operator int() { return 3; }
};
struct Flag {
    operator bool() const volatile { return true; }
    operator bool() const { return false; }
};

int main() {
    say<char>("char");
    say<signed char>("schar");
    say<unsigned char>("uchar");
    say<wchar_t>("wchar_t");
    say<char16_t>("char16_t");
    say<char32_t>("char32_t");
    say<const char32_t>("const c32");
    say<int>("int");
    say<unsigned long>("ulong");
    std::printf("bool: integral %d unsigned %d; float: signed %d; void: fundamental %d\n", (int)std::is_integral<bool>::value,
                (int)std::is_unsigned<bool>::value, (int)std::is_signed<float>::value, (int)std::is_fundamental<void>::value);
    typedef decltype(nullptr) Null;
    std::printf("nullptr_t: fundamental %d %d scalar %d arithmetic %d compound %d\n", (int)std::is_fundamental<Null>::value,
                (int)std::is_fundamental<const volatile Null>::value, (int)std::is_scalar<Null>::value,
                (int)std::is_arithmetic<Null>::value, (int)std::is_compound<Null>::value);

    // two conversion functions to one type, told apart by the object
    Both plain = { 0 };
    const Both fixed = { 0 };
    volatile Both shaky = { 0 };
    const volatile Both both = { 0 };
    int a = plain, b = fixed, c = shaky, d = both;
    std::printf("%d %d %d %d | %d %d\n", a, b, c, d, (int)plain + 10, static_cast<int>(fixed) + 10);
    Flag flag;
    volatile Flag vflag;
    bool f1 = flag, f2 = vflag;
    std::printf("%d %d %s %s\n", (int)f1, (int)f2, flag ? "yes" : "no", vflag ? "yes" : "no");

    // which is how an atomic is read
    std::atomic<int> n(41);
    std::atomic<bool> on(true);
    volatile std::atomic<long long> wide(7);
    std::atomic<char16_t> ch(u'a');
    int got = n;
    long long w = wide;
    bool isOn = on;
    ch.fetch_add(1);
    ++ch;
    std::printf("%d %lld %d %d %d %d\n", got + 1, w, (int)isOn, (int)(bool)on, n == 41 ? 1 : 0, (int)ch.load());
    if (on && n) std::printf("converted in a condition\n");
    return 0;
}
