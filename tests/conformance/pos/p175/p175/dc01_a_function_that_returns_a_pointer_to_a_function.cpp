// [dcl.fct], [dcl.name]: a function that returns a pointer or a reference to a function, or to an array -
// `int (*pick(double))(double)` - declared, named by a typedef, and written as a type-id with the name left out,
// `int (*(double))(double)`, where the parenthesis after the `*` opens the parameter list the name stood before.
#include <cstdio>
#include <type_traits>

int twice(double d) { return (int)(d * 2); }
int thrice(double d) { return (int)(d * 3); }
int (*pick(double which))(double) { return which < 1 ? twice : thrice; }
int (&same(double))(double) { return twice; }
typedef int (*Picker(double))(double);
typedef int (&Samer(double))(double);
int table[3] = { 1, 2, 3 };
int (*rows(int))[3] { return &table; }
int (&row(int))[3] { return table; }
typedef int (*Rows(int))[3];

template <class T> struct Result;
template <class R, class A> struct Result<R(A)> { typedef R type; };
template <class T> struct Count;
template <class R> struct Count<R()> { enum { value = 0 }; };
template <class R, class A> struct Count<R(A)> { enum { value = 1 }; };
template <class R, class A, class B> struct Count<R(A, B)> { enum { value = 2 }; };

int (*none())(double) { return twice; }
void (*signal_like(int, void (*)(int)))(int) { return 0; }

int main() {
    std::printf("%d %d %d\n", pick(0)(1.5), pick(2)(1.5), same(0)(2.5));
    std::printf("%d %d\n", (*rows(0))[1], row(0)[2]);

    // the typedefs name the functions, not what they return
    Picker *pp = pick;
    Samer &sr = same;
    Rows *rp = rows;
    std::printf("%d %d %d\n", pp(5)(2.0), sr(0)(4.0), (*rp(0))[0]);
    std::printf("%d %d %d %d\n", (int)std::is_function<Picker>::value, (int)std::is_function<Samer>::value,
                (int)std::is_same<Picker, decltype(pick)>::value, (int)std::is_same<Rows, decltype(rows)>::value);

    // the same types with the name left out
    std::printf("%d %d %d %d\n", (int)std::is_same<Picker, int (*(double))(double)>::value,
                (int)std::is_same<Samer, int (&(double))(double)>::value,
                (int)std::is_same<decltype(rows), int (*(int))[3]>::value,
                (int)std::is_same<decltype(row), int (&(int))[3]>::value);
    std::printf("%d %d %d\n", (int)std::is_same<Result<int (*(double))(double)>::type, int (*)(double)>::value,
                (int)std::is_same<decltype(none), int (*())(double)>::value,
                (int)std::is_same<decltype(signal_like), void (*(int, void (*)(int)))(int)>::value);
    std::printf("%d %d %d\n", (int)Count<int (*())(double)>::value, (int)Count<int (*(double))(double)>::value,
                (int)Count<void (*(int, void (*)(int)))(int)>::value);
    std::printf("%d\n", (int)std::is_same<std::result_of<int (*(double))(double)>::type, int>::value);

    // and a pointer to such a function, which was always read
    int (*(*indirect)(double))(double) = pick;
    std::printf("%d %d\n", indirect(0)(3.0), (int)(sizeof(int (*(*)(double))(double)) == sizeof(void *)));
    return 0;
}
