// [meta.unary.cat], [meta.unary.comp]: an enumeration is_enum and compound, and neither is_integral, is_arithmetic nor
// is_fundamental - named, named by a typedef only, scoped, with a base, in a class, a namespace or extern "C",
// cv-qualified, as a decltype, deduced from an argument, and choosing an overload or a partial specialization.
// Up to cpp11 2.13 one with no name of its own (TStatus, CTyped, S::I2) was int to every trait.
#include <type_traits>
#include <cstdio>
enum Status { Ok, Bad };
typedef enum { T1, T2 } TStatus;
typedef enum NamedToo { N1 } NamedTypedef;
extern "C" { enum CStatus { C1 }; typedef enum { C2 } CTyped; }
enum class K { X }; enum Based : short { B1 };
struct S { enum In { I1 }; enum { I2 }; In m; static const Status st = Ok; };
namespace n { enum NsE { E1 }; }
template <class T> struct Probe {
    static const bool integral = std::is_integral<T>::value;
    static const bool isenum = std::is_enum<T>::value;
    static const bool arith = std::is_arithmetic<T>::value;
    static const bool scalar = std::is_scalar<T>::value;
    static const bool fund = std::is_fundamental<T>::value;
    static const bool compound = std::is_compound<T>::value;
    static const bool sgn = std::is_signed<T>::value;
    static const bool unsgn = std::is_unsigned<T>::value;
    static const bool conv = std::is_convertible<T, int>::value;
    static const bool from = std::is_convertible<int, T>::value;
};
#define CHECK(T) static_assert(!Probe<T>::integral && Probe<T>::isenum && !Probe<T>::arith && Probe<T>::scalar && !Probe<T>::fund && Probe<T>::compound && !Probe<T>::sgn && !Probe<T>::unsgn && !Probe<T>::from, #T)
CHECK(Status); CHECK(TStatus); CHECK(NamedToo); CHECK(NamedTypedef); CHECK(CStatus); CHECK(CTyped); CHECK(K); CHECK(Based);
CHECK(S::In); CHECK(n::NsE); CHECK(const Status); CHECK(volatile Status); CHECK(const volatile TStatus);
CHECK(decltype(Ok)); CHECK(decltype(S::I2)); CHECK(decltype(S().m)); CHECK(std::remove_reference<decltype((S::st))>::type);
static_assert(Probe<Status>::conv && !Probe<K>::conv, "to int");
template <class T> int deduced(T) { return std::is_enum<T>::value * 10 + std::is_integral<T>::value; }
template <class T> int byref(const T &) { return std::is_enum<T>::value * 10 + std::is_integral<T>::value; }
template <class T> typename std::enable_if<std::is_integral<T>::value, int>::type sel(T) { return 1; }
template <class T> typename std::enable_if<std::is_enum<T>::value, int>::type sel(T) { return 2; }
template <class T, bool = std::is_integral<T>::value> struct Spec { enum { v = 0 }; };
template <class T> struct Spec<T, true> { enum { v = 1 }; };
int main() {
    Status s = Bad; const Status cs = Ok; S o; o.m = S::I1; volatile Status vs = Ok;
    std::printf("%d %d %d %d %d %d %d %d\n", deduced(s), deduced(cs), deduced(Ok), deduced(o.m), deduced(K::X), deduced(T1), deduced(C1), deduced(S::I2));
    std::printf("%d %d %d %d\n", byref(s), byref(cs), byref(Bad), byref(vs));
    std::printf("%d %d %d %d %d\n", sel(s), sel(1), sel(T2), sel(K::X), sel(S::st));
    std::printf("%d %d %d %d\n", (int)Spec<Status>::v, (int)Spec<int>::v, (int)Spec<TStatus>::v, (int)Spec<const Status>::v);
    std::printf("%d %d\n", (int)std::is_same<std::underlying_type<Based>::type, short>::value, (int)std::is_same<std::make_unsigned<Based>::type, unsigned short>::value);
    return 0;
}
