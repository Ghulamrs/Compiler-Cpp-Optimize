// [expr.unary.noexcept]/3: every potentially-evaluated call of the operand counts - the constructor an implicit
// conversion calls, the copy that initialises a by-value parameter, the copy a cast makes - and what an
// unevaluated operand inside the operand names does not. [class.dtor]/3: a destructor with no
// exception-specification has the implicit one's, which [meta.unary.prop]'s is_nothrow_destructible reads.
#include <cstdio>
#include <type_traits>

#define T(...) std::printf("%-58s %d\n", #__VA_ARGS__, (int)(__VA_ARGS__))
#define N(e) std::printf("%-58s %d\n", "noexcept(" #e ")", (int)noexcept(e))

struct C { C(int); C &operator=(const C &) noexcept; };
struct D { D(int) noexcept; D &operator=(const D &) noexcept; };
struct E { E(int); E &operator=(E) noexcept; };
struct F { operator C() const; };
struct G { operator D() const noexcept; };
struct K { K(); K(const K &); ~K(); };
struct M { M() noexcept; M(const M &); M(M &&) noexcept; };
struct P { int a; double b; };
struct X1 { ~X1() noexcept(false); };
struct X2 { X1 x; };
struct X3 : X1 { };
struct X4 { ~X4() throw(int); };
struct Y1 { ~Y1(); };
struct V { virtual int a() const noexcept; virtual int b() const; virtual ~V(); };
struct W : V { int a() const noexcept override; };
void takeC(const C &) noexcept;
void takeD(const D &) noexcept;
void takeE(E) noexcept;
void takeK(K) noexcept;
void takeM(M) noexcept;
void takeP(P) noexcept;
K makeK() noexcept;
M makeM() noexcept;
X1 makeX() noexcept;
Y1 makeY() noexcept;
void g1() throw();
void g2() throw(int);
void g3() noexcept(true);
void g4() noexcept(false);
void g5() noexcept(sizeof(int) == sizeof(unsigned));

int main() {
    C *c = 0; D *d = 0; K *k = 0; M *m = 0; P *p = 0; V *v = 0; W *w = 0; int i = 0;
    void (*pn)() noexcept = 0; void (*pt)() = 0;
    T(std::is_nothrow_assignable<C &, int>::value); T(std::is_nothrow_assignable<D &, int>::value);
    T(std::is_nothrow_assignable<E &, int>::value); T(std::is_nothrow_assignable<C &, F>::value);
    T(std::is_nothrow_assignable<D &, G>::value);
    N(takeC(1)); N(takeD(1)); N(takeE(1)); N(takeC(F())); N(takeD(G())); N(*c = 1); N(*d = 1);
    N(takeK(*k)); N(takeM(*m)); N(takeM(static_cast<M &&>(*m))); N(takeM(makeM())); N(takeK(makeK())); N(takeP(*p));
    N(static_cast<K>(*k)); N((K)*k); N(K(*k)); N(M(*m)); N(M(static_cast<M &&>(*m)));
    N(sizeof(K(*k))); N(sizeof(makeK())); N(noexcept(takeK(*k))); N(i + (int)sizeof(C(1)));
    N(makeX()); N(makeY()); N(X1()); N(X2()); N(Y1()); N(K()); N(M());
    N(g1()); N(g2()); N(g3()); N(g4()); N(g5()); N(pn()); N(pt());
    N(v->a()); N(v->b()); N(w->a()); N(w->b());
    T(std::is_nothrow_destructible<X1>::value); T(std::is_nothrow_destructible<X2>::value);
    T(std::is_nothrow_destructible<X3>::value); T(std::is_nothrow_destructible<X4>::value);
    T(std::is_nothrow_destructible<Y1>::value); T(std::is_nothrow_destructible<Y1[3]>::value);
    T(std::is_nothrow_destructible<K>::value); T(std::is_nothrow_destructible<V>::value);
    T(std::is_nothrow_destructible<P>::value); T(std::is_nothrow_destructible<int>::value);
    T(std::is_nothrow_constructible<K>::value); T(std::is_nothrow_constructible<M>::value);
    T(std::is_nothrow_constructible<M, M>::value); T(std::is_nothrow_constructible<M, const M &>::value);
    T(std::is_nothrow_constructible<Y1>::value); T(std::is_nothrow_copy_constructible<K>::value);
    return 0;
}
