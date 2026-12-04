// What C++11 writes `noexcept` in the library, asked of each: [map], [set] and [array]'s observers,
// [support.initlist], [utility] (move, forward, swap), [pairs] and [tuple]'s swap and move assignment,
// [exception], [bad.alloc], [type.info], [unique.ptr], [util.smartptr] - and the destructors, which
// [res.on.exception.handling] has throw nothing. A type's own swap, found by its namespace, decides a pair's.
#include <cstdio>
#include <type_traits>
#include <utility>
#include <tuple>
#include <array>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <memory>
#include <initializer_list>
#include <exception>
#include <new>
#include <typeinfo>

#define T(...) std::printf("%-66s %d\n", #__VA_ARGS__, (int)(__VA_ARGS__))
#define N(...) std::printf("%-66s %d\n", "noexcept(" #__VA_ARGS__ ")", (int)noexcept(__VA_ARGS__))

struct Thrower { Thrower(Thrower &&); Thrower &operator=(Thrower &&); };
struct Mover { Mover(Mover &&) noexcept; Mover &operator=(Mover &&) noexcept; };
namespace own {
    struct Loud { };
    void swap(Loud &, Loud &);
    struct Quiet { };
    void swap(Quiet &, Quiet &) noexcept;
}
typedef std::unique_ptr<int> UP;
typedef std::shared_ptr<int> SP;
typedef std::weak_ptr<int> WP;
typedef std::map<int, int> MI;
typedef std::set<int> SI;
typedef std::array<int, 3> AI;
typedef std::pair<int, int> PI;
typedef std::tuple<int, double> TI;
typedef std::initializer_list<int> IL;
struct HoldsVector { std::vector<int> v; };
struct HoldsBoth { std::string s; UP u; };

int main() {
    T(std::is_nothrow_destructible<std::string>::value); T(std::is_nothrow_destructible<std::vector<int> >::value);
    T(std::is_nothrow_destructible<MI>::value); T(std::is_nothrow_destructible<UP>::value);
    T(std::is_nothrow_destructible<SP>::value); T(std::is_nothrow_destructible<HoldsVector>::value);
    T(std::is_nothrow_destructible<HoldsBoth>::value); T(std::is_nothrow_destructible<std::exception>::value);
    T(std::is_nothrow_move_constructible<std::string>::value); T(std::is_nothrow_move_constructible<UP>::value);
    T(std::is_nothrow_move_assignable<UP>::value); T(std::is_nothrow_move_constructible<SP>::value);
    T(std::is_nothrow_copy_constructible<SP>::value); T(std::is_nothrow_default_constructible<UP>::value);
    T(std::is_nothrow_default_constructible<SP>::value); T(std::is_nothrow_default_constructible<IL>::value);
    T(std::is_nothrow_move_constructible<TI>::value); T(std::is_nothrow_copy_constructible<TI>::value);
    T(std::is_nothrow_move_assignable<TI>::value); T(std::is_nothrow_move_constructible<PI>::value);
    T(std::is_nothrow_move_assignable<PI>::value);
    T(std::is_nothrow_move_constructible<std::tuple<Thrower, int> >::value);
    T(std::is_nothrow_move_constructible<std::tuple<Mover, int> >::value);
    T(std::is_nothrow_move_assignable<std::tuple<Thrower, int> >::value);
    T(std::is_nothrow_default_constructible<std::exception>::value); T(std::is_nothrow_copy_constructible<std::exception>::value);
    T(std::is_nothrow_default_constructible<std::bad_alloc>::value); T(std::is_nothrow_copy_constructible<std::bad_alloc>::value);

    MI m; SI si; AI a; IL il; PI p; TI t; UP u; SP sp; WP wp; std::string s; std::exception ex;
    int i = 0, j = 0; int x[3], y[3];
    Thrower *th = 0; Mover *mv = 0;
    std::pair<Thrower, int> *pt = 0; std::pair<Mover, int> *pm = 0;
    std::pair<own::Loud, int> *pl = 0; std::pair<own::Quiet, Mover> *pq = 0;
    std::tuple<Thrower, int> *tt = 0; std::tuple<Mover, int> *tm = 0;
    std::array<Thrower, 2> *at = 0; std::array<Mover, 2> *am = 0;
    N(m.size()); N(m.empty()); N(m.max_size()); N(m.begin()); N(m.end()); N(m.cbegin()); N(m.clear());
    N(si.size()); N(si.empty()); N(si.begin()); N(si.end()); N(si.clear());
    N(a.size()); N(a.empty()); N(a.max_size()); N(a.begin()); N(a.end()); N(a.cbegin()); N(a.data()); N(a.swap(a));
    N(at->swap(*at)); N(am->swap(*am));
    N(il.size()); N(il.begin()); N(il.end()); N(std::begin(il)); N(std::end(il)); N(IL());
    N(std::move(s)); N(std::move(i)); N(std::forward<int>(i)); N(std::forward<Thrower>(*th));
    N(std::swap(i, j)); N(std::swap(*th, *th)); N(std::swap(*mv, *mv)); N(std::swap(x, y));
    N(p.swap(p)); N(std::swap(p, p)); N(pt->swap(*pt)); N(pm->swap(*pm)); N(pl->swap(*pl)); N(pq->swap(*pq));
    N(p = static_cast<PI &&>(p)); N(*pt = static_cast<std::pair<Thrower, int> &&>(*pt));
    N(t.swap(t)); N(tt->swap(*tt)); N(tm->swap(*tm)); N(t = static_cast<TI &&>(t));
    N(u.get()); N(u.release()); N(u.reset()); N(u.swap(u)); N(UP()); N(UP(nullptr)); N(u = nullptr);
    N(sp.get()); N(sp.reset()); N(sp.use_count()); N(SP()); N(SP(sp)); N(sp = sp); N(WP(sp)); N(wp = sp); N(wp.lock());
    N(s.size()); N(s.c_str()); N(s.data()); N(s.clear()); N(s.begin());
    N(std::exception()); N(std::exception(ex)); N(std::bad_alloc()); N(std::terminate());
    N(typeid(int).name()); N(typeid(int) == typeid(long)); N(typeid(int).before(typeid(long))); N(typeid(int).hash_code());
    return 0;
}
