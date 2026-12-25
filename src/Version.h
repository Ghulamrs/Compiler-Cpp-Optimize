#ifndef CXX1_VERSION_H
#define CXX1_VERSION_H

// **The release, in one place.**
//
// 1.24 (2026-10-21) is 1.23 - mended against clang on macOS - with what 1.10 found against cl on
// Windows: masm and link started without cmd, CPP11_DECLINES empty or 0 as unset, `volatile` said as a
// warning at its line, deduction inside a template-id matching the argument as it is, the UCRT's
// headers (time_t of eight bytes, _time64, _findfirst, <sys/stat.h>, <windows.h>, <direct.h>), the
// string members 1.23 lacked, <algorithm>'s last functions inside std, and the headers copied
// beside cpp11.exe.
//
// 1.25 (2026-10-21): a braced list inside the braces that call a constructor initialises the
// parameter it reaches - `const CMatrix<3, 3> X = { {1.0, 2.0, 3.0}, ... }` makes each row the
// CVector<3> of CMatrix(CVector<3>, CVector<3>, CVector<3>), as cl and clang++ -std=c++11 do - and a
// braced call argument goes to the overloads whose parameter such a list can initialise.
//
// 1.26 (2026-10-21): the first five fixes of the 1.25 review - a temporary bound to `T &&`, `auto &&`
// or `const T &` is the call's own object and lives to the reference's scope's end, a temporary a
// reference holds a member of is destroyed there too, a static local whose initialiser throws is
// built again on the next call, the implicit move assignment exists and a written copy assignment
// suppresses the implicit move constructor, and a 256 MB stack with the parser's nesting bounded by
// name where 80 parentheses or a 40-deep template recursion used to overflow it.
//
// 1.27 (2026-10-21): the 1.25 review's two remaining items. Breadth - overload ranking by cv and by
// the nearer base, a user-defined conversion's second standard conversion, deduction keeping a
// reference's const and seeing through `T (&)[N]`, `const T &&`, ADL on an enumeration's operators,
// a nested class reading the outer class's later and private members, a local class's members by
// the written name, `decltype` of a comparison, of a string literal and of `c ? x : cx`, `PB::v`
// and `Base<T>::v` through `this`, `a[arr]`, `return {4, 5}`, `S{"s", 1}` for an aggregate holding a
// std::string, `int a[]{...}`, `const int &r{9}`, `throw` as an expression, `__func__`, a UTF-8 BOM,
// `(1, 3)` as a constant, `-1 > 0u` in `#if`, `_Pragma`, a function-like macro's name at the end of
// an expansion rescanned with the tokens after it, pointers to member functions in arrays and against
// null, `&Outer::K`, `const int Outer::K;` holding its value, a lambda reading the enclosing
// function's constants, a member of an rvalue being an xvalue, and a function template's signature
// read in its own namespace. Library - vector::at and array::at throw out_of_range on every target,
// vector moves where the standard moves and takes a move-only element type, std::swap moves, a map's
// element is pair<const K, V> - its insert takes the pair<K, V> make_pair gives, and a pair<K, V> is
// made from it - std::declval.
//
// 1.28 (2026-10-22): the 1.25 review's wrong-code set. A static local of an inline, in-class or
// template function is one object for the program - in a COMDAT under cl's name, `?n@?1??f@@YAHXZ@4HA`
// with its `?$TSS0@...` guard, and under Itanium's `_ZZ1fvE1n` with `_ZGV`, so a cpp11 unit and a cl
// unit share it; `int *` and `const int *` thrown in one unit write their `_CTA2PEAH` once; a member
// template called with explicit arguments, `s.m<int>(1)`, keeps its definition in the unit; and three
// ill-formed programs are refused: `static_cast` between pointers to unrelated objects, an `explicit
// operator bool` in copy-initialisation, and `--` on a bool.
//
// 1.29 (2026-10-22): -g through GRIDE's own masm, the PDB line's cpp11 part. In the MASM spelling
// -g is no longer refused: the lines go out as the `.FILE n, "path"` and `.LINE line, n` directives
// GRIDE's masm reads, by the `.cv_loc` rules, and the CodeView the gnu spelling writes for clang -
// S_GPROC32 with the display name, parameters and locals, blocks, globals, the types - is spelled
// for masm as `.debug$S` and `.debug$T` SEGMENTs, a mergeable function's ASSOCIATIVE with its
// COMDAT; the driver assembles with the masm beside this program, and link /DEBUG makes the PDB.
// For the debugger that reads it: every name is whole, with its namespaces, as cl's PDB spells it -
// `std::basic_string<char>::size`, `geo::Box<int>::count`, `geo::Pair::Pair` - a template specialization
// with its arguments, `biggest<int>`, and a handler funclet is a procedure of its own with its lines,
// cl's `` `f'::`1'::catch$0 ``, so a breakpoint in a catch block lands on its line and the stack names
// the frame. Without -g the output is unchanged.
//
// 1.30 (2026-10-23): three fixes GRIDE's Windows runtime needs. `p - n` with n an integer narrower
// than the pointer - an `unsigned`, and `unsigned long` on Windows - widens n before it negates it:
// on every 64-bit target p - n was p + (2^32 - n) (RTS6x's `text_ + sizeof text_ - length_`); the
// C6000's output is unchanged. In the MASM spelling a C name that is a MASM keyword - `fabs`, C90's
// `div`, `length` - is the symbol's own name, given up with `OPTION NOKEYWORD:<...>` as ml64 has it,
// where a definition had been renamed `$fabs`; in such a file a `div` instruction is written as its
// bytes. And -g with a dynamic initialiser names the `$LNend$` and `$LNprolog$` labels its code
// defines, so GRIDE's masm takes the file.
//
// 1.31 (2026-10-28): Phase 1 of the road to strict C++11 (the 1.30 verification, Fable 5.1), measured
// by tests\conformance: the silent wrong code, the crashes and the four most dangerous accepted
// programs. A mem-initialiser's temporaries die at the end of it, the base's and the delegated
// constructor's too; `d.L::v` reaches a virtual base's member through L's own subobject; `throw x`
// moves from a local, a parameter, an xvalue or a prvalue where [class.copy]/31-32 allow it; `new
// T[n]` with n below zero or past a size_t throws std::bad_array_new_length; `decltype(cs.m)` is the
// member's declared type, a reference member's included; an enumeration is spelt by its own name
// in a specialization's key, so `k<E>` is not `k<int>` and `Box<E>` not `Box<int>`; a member
// initialiser in a class with no constructor reads `this` of the object being built; partial
// specializations are ordered with their packs, `A<T, U, Ts...>` against `A<T, T, Ts...>` no longer
// crashing; the register allocator demotes every node it cannot colour once a function has taken
// sixteen rounds, so a 3000-term expression compiles at -O2 in seconds, the colouring otherwise as
// it was. Refused now: a static_cast casting const away, an assignment through a copy assignment
// [class.copy]/23 deletes, a conversion to an ambiguous base, an `explicit` conversion function used
// by a built-in operator. CPP11_PASS_TIMES prints each optimiser pass's time.
//
// 1.32 (2026-10-28): W13, and the first of Phase 2's C++98 holes. On x86_64-windows every vbtable
// pointer of the complete object is set - those inside its virtual bases too - a shared one's table
// begins with its base's order, and two subobjects of one class get tables of their own; a virtual
// base with virtual bases of its own no longer crashes. Compiled now: a pure virtual destructor; a
// parameter of function type; `char s[] = {"ab"}`; `static_cast<B &>(d)`; a pointer to member, and
// `bool b = p`, where a bool is wanted; a local class of a member function reading its class's
// private members; `: m{v}` and `: B{v}` mem-initialisers, without narrowing; an exception
// specification on a pointer to function, held to [except.spec]/5 and refused in a typedef; a
// function template's default argument naming its parameters, a class template's member's too.
//
// 1.33 (2026-10-29): Phase 2's template parameters and member function types. A non-type template
// parameter may be a pointer, a reference, a pointer to member or std::nullptr_t, its type built on an
// earlier parameter's or not - `template <int *P>`, `template <void (&F)()>`, `template <int S::*PM>`,
// `template <class T, T *P>` - and its argument `&gv`, an array or a function named bare, `&S::m`, `&S::f`
// or a null pointer of its type, every use of the parameter rebuilt in the function that reads it; both
// ABIs name the specialization as cl and clang do, `??$deref@$1?gv@@3HA@@YAHXZ`, `_Z5derefIXadL_Z2gvEEEiv`.
// A floating or class type for one is refused where it is written. `int (S::*)(int) const` is a type of
// its own, `P8S@@EBAHH@Z` and `M1SKFiiE`: `&S::f` of a const f has it, a non-const pointer refuses it, and
// it is the only kind a const object is called through; an alias declaration reads one. `0` and `nullptr`
// reach a pointer to member as a call's argument.
//
// 1.34 (2026-10-29): `volatile` in the type system. A qualifier beside const on every type, `this`
// included: `volatile int *` is not `int *` and neither converts to the other's pointee without a cast,
// a reference to a non-volatile type binds no volatile object, `f() volatile` is a member of its own,
// overloads and deduction keep the qualifier (`const T &` given a `const volatile int` deduces T as
// `volatile int`), a `const volatile` object is no constant, and the class a compiler writes the copy
// constructor of is not copied from a volatile one. cl's and clang's names - `?g@@3HC`, `PECH`,
// `?h@S@@QECAHXZ`, `PVKi`, `_ZNVK1S1kEv` - and <type_traits>' is_volatile, remove_volatile, add_cv; a
// file that writes it is still compiled without -O, the optimiser's passes not yet asking it. And
// R5, R8, R11, R15, R22, R26 of the plan's Phase 2: the surrogate call through a conversion to a
// function pointer, default arguments added over declarations, `using N::f; using M::f;` as one
// overload set - `auto p = std::strlen;` with it - `M C::*` deduced, `T &&` given a string literal,
// `f(std::string &&)` chosen for `f("lit")`, `auto &rf = fn;`, a braced list bound to a reference to
// an array, an aggregate's reference members, and `alignas(T)` in a class template's head. Merged in
// with them: the preprocessor as translation phases 1-4 over pp-tokens, with hide sets and `#if` on
// intmax_t (Phase 3); on x86_64-windows a handler's own try, cleanups and rethrow as funclets inside
// its funclet, function-try-blocks, `dynamic_cast<T &>`, and two or more polymorphic bases with a table
// each, cl's adjustors and RTTI (Phase 6); and the library's C names, `abs` in its argument's type, and
// the manipulators on either stream (Phase 7a). With the last: C++ overloads beside the one function of a
// name with C linkage ([dcl.link]/6), so <stdlib.h>'s `abs(int)` keeps C's linkage and the TI and
// Windows runtimes that define it build again, and a redeclaration that changes C++ linkage to C is
// refused ([dcl.link]/5).
//
// 1.35 (2026-10-29): Phase 2's R6, R16, R20, R28. A conversion function template is deduced from the
// type a conversion asks for ([temp.deduct.conv]) - `template <class T> operator T *()` at `double *dp =
// s;` - and loses a tie to a function that is not one; a constexpr function template is made where a
// constant needs it (`Arr<sq(3)>`, `int a[sq(3)]`); `noexcept(e)` on a template is folded with its
// arguments; `new T[n]{a, b}` builds the listed elements where they live and destroys them if a later
// one throws, `new auto(e)` and `new T[n][3]` beside it. A template has no C linkage ([temp]/4),
// `extern "C++"` inside `extern "C"` is C++, `operator new` returns `void *`. Merged in with them: on
// x86_64-windows a polymorphic virtual base, its overriders entered at the base, and cl's vtordisp
// with its thunks (Phase 6); and the streams' iostate with a sentry, the unformatted and positioning
// members, and <string> to C++11 - char_traits, u16string, u32string, hash, every to_string (Phase 7a).
//
// 1.36 (2026-10-29): Phase 2's R7, R10, R12, R27. A member function or static data member of one
// specialization written out, `template <> int S<int>::f()` and `template <> int S<int>::s = 2;`, in
// place of the template's; explicit specializations of a deleted function template, whose own
// specializations are deleted; `template <class U> friend class H;` and friend function templates, and
// member alias templates, `S::M<int>`; a placement `new` whose constructor throws frees through the
// matching placement `operator delete` with the same arguments, `delete` takes the usual one beside it,
// and `::new` and `::delete` pass a class's own over. Merged in with them: on x86_64-windows thread_local,
// a noexcept function that ends the program when an exception leaves it, and `throw(T...)` honoured
// through unexpected() (Phase 6).
//
// 1.37 (2026-10-29): Phase 2's R21, its ranking half. A braced argument among overloads that take
// different types there is made for the one it converts to best ([over.ics.list], [over.ics.rank]/3):
// an initializer_list<X> before anything else, then the worse of its elements' conversions - `f({1})`
// takes f(initializer_list<int>) over f(int), `k({"s"})` takes `const char *` over std::string - and
// two that take it equally well are refused by name.
//
// 1.38 (2026-10-29): what Phase 2's R-list left open. `::g` and `::f()` are looked up in the global
// namespace alone ([basic.lookup.qual]/4); a C function declared in a namespace is reached through it
// ([dcl.link]/6); a literal class where an integral constant is wanted goes through its conversion
// function ([expr.const]/5), `P()` of a class with no constructor folds to zeroes, and `constexpr
// explicit` is read in either order; an overloaded name in a braced list is the one its element's type
// names ([over.over]/1).
//
// 1.39 (2026-10-29): Phase 2's R21, its other half. An initializer_list of class objects made inside an
// expression - `count({T(1), T(2)})` - has its elements as temporaries of the full expression, built
// in place and destroyed at its end, last first, or as far as they were built when one throws; an
// element made from a prvalue of its own class or through a converting constructor is constructed
// where it lives, the copy cl and clang leave out, in a declaration too.
//
// 1.40 (2026-10-29): a file that writes `volatile` keeps its -O on x86_64: each function that reads or
// writes a volatile lvalue is written past the optimizer and walks no callee in place, nor is it walked in
// another, and the rest of the file is optimized as before - the C6000 and arm64 still compile such a file
// without -O. Itanium names carry clang 17's `Tn<type>` before a non-type argument whose parameter's type
// is another parameter's, `_Z1fIiTnT_Li3EEiv`.
//
// 1.41 (2026-10-29): Phase 2's R7, its member templates ([temp.expl.spec]/16). `template <> template <>
// int S<int>::g(char)` is S<int>'s member template's specialization at char, found by every later use
// that deduces it, and `template <> template <class U> int S<char>::g(U)` defines S<char>'s anew; a
// member class of one specialization is still refused.
//
// 1.42 (2026-10-29): deduction from a braced list ([temp.deduct.call]/1, CWG 1591): `il({1, 2})` deduces
// initializer_list<T>'s T from the elements, `cnt({1, 2, 3})` a `T (&&)[N]`'s T and N, and any other
// parameter takes the list as a non-deduced context; the list is then made for the specialization's
// parameter, an array reference's as a temporary of the call.
//
// 1.43 (2026-10-30): Phase 4 begins. The type-trait built-ins clang and cl share - __is_class, __is_enum,
// __is_pod, __is_trivially_copyable, __is_constructible(T, Args...), __is_convertible_to, __is_assignable,
// __has_virtual_destructor and the rest, and __underlying_type(E) - which <type_traits> is written over.
// Names in a template are bound where it is written ([temp.res]/10): an unqualified call no longer sees an
// overload declared after the template, argument-dependent lookup still does, and a base that depends on a
// template parameter is left out of unqualified lookup ([temp.dep]/3). Phase 7a's <algorithm>, <numeric>
// and <limits>.
//
// 1.44 (2026-10-30): expressions over a template's parameters in a function template's signature - a
// `sizeof(T)` array bound, a qualified call, `std::declval<T>()`, a type trait - read as patterns and
// spelled as clang spells them; a function template only declared is a candidate; trailing template
// arguments a call does not write are deduced; explicit instantiation; a string literal bound to a reference
// to an array where it lies. Phase 5's first four batches (classes, initialisation, statements, unions,
// loops, friends, required diagnostics) and Phase 7a's <memory>, <utility> and <exception>.
//
// 1.45 (2026-10-30): member function templates defined outside their class, or only declared (the sizeof
// idiom), chosen among every member template of the name with substitution failure; partial specializations
// on an array's bound and on function types, a pack among the parameters, and a function type as a template
// argument (what std::function is written over); the [temp.mem] and [temp.names]/4 rules on member templates.
// Phase 5's batches 5-6 (access, constant expressions, template declarations) and Phase 7a's containers and
// <type_traits> over the built-ins.
//
// 1.46 (2026-10-30): member class templates (allocator::rebind) and member alias templates of class
// templates, named bare, qualified, through a base and after 'template'; a member class of a class
// template specialization declared and defined only where needed ([temp.inst]/1), so an explicit
// specialization of it may follow the class's first use. Phase 5's range-for over a temporary's member
// and Phase 7a's get<I> for pair and array, result_of and <type_traits> on 1.45's patterns.
//
// 1.47 (2026-11-02): packs expanded in base lists, mem-initializer lists, lambda captures, alignas, a call
// in a trailing return type and a template's fixed parameters; a function type's trailing pack deduced
// ([temp.deduct.type]/10); Tup<H, T...> in a partial specialization's arguments; member templates of a
// variadic class template; a function template named without a call ([over.over]/2); static auto members.
//
// 1.48 (2026-11-02): the wrong code the library found - a throwing constructor in placement new freed the
// storage, assignment through an empty base overwrote a member, a template in any namespace beat the named
// non-template - with argument-dependent lookup through bases and template arguments, implicit members'
// noexcept, typename-qualified non-type parameters, unnamed classes as template arguments; Phase 5's access
// to private member types and enumerators, friend-only functions, constexpr over arrays and addresses.
//
// 1.49 (2026-11-02): templates the program never instantiates are read once with stand-in arguments, their
// own errors said ([temp.res]/8-10) - Phase 4 finished; the library's compiler items: operator templates only
// where lookup reaches them, explicit and converting constructor templates, bodies of unchosen candidates
// left unsaid, ::operator new by name, initializer-list constructors with defaults, braced assignments.
//
// 1.50 (2026-11-02): Phase 7b begins - <functional> (function, bind, mem_fn, hash), <tuple>, <iterator> and
// <string>'s iterator ranges, with what they met: deduction from pointers to member functions, assignment to
// class prvalues, specializations only where deduced, copy-initialisation without explicit constructors,
// member templates ranked, pointers to members through template-ids, and class-to-scalar casts refused.
// 1.51 (2026-11-03): Phase 7b's containers - deque, list, forward_list, stack, queue, the unordered maps and
// sets, bitset, vector<bool> - with vector and basic_string<charT, traits, Allocator> going through
// allocator_traits, tuple's uses-allocator constructors and pair's piecewise one; and what they met: wrong
// code where `return os << s.str();` returned a copy's address and `B(std::move(d))` moved a copy, a trait
// asked inside a function clearing that function's slots, ADL through specializations, member templates'
// namespaces and partial ordering with packs, `void()`, and C++11's converting constructors with defaults.
// 1.52 (2026-11-03): Phase 7b finished - list, forward_list, deque and the unordered containers take their
// storage from the allocator, rebound, and build elements through allocator_traits; map, multimap, set and
// multiset keep an allocator and emplace in place, map::operator[] building its element piecewise; and what
// they met: template template parameters passed on and matched with packs, empty pack expansions, a
// template's own parameters hiding a template of their name, member defaults read in their class, trait
// trials leaving functions marked used, and packs lost across a nested inline body.
// 1.53 (2026-11-03): Phase 7c part 1 - <ratio>, <chrono>, <system_error> (ios_base::failure one), <cerrno>
// with all of [errno]'s names, <typeindex>, <complex>, <valarray>, <random> with the standard's engine
// values, <cmath>'s float, long double and integer overloads; and what they met: wrong code where `: m()`
// skipped a default constructor taking defaults, block typedefs that were global, short-circuit constants,
// constexpr bodies with typedefs, decltype as a nested name, and bound parameters in member templates.
// 1.54 (2026-11-03): Phase 7e - <atomic>, <mutex>, <condition_variable>, <thread> and <future> over the
// operating system's lock, condition variable and thread (atomics through one lock: the compiler emits no
// interlocked instruction) - and Phase 7d: tms6747 is a freestanding implementation, __STDC_HOSTED__ 0; the
// implicit object parameter ranked by its added qualifiers; nested #include to Annex B's 256.
// 1.55 (2026-11-03): the iostreams as the standard's templates - basic_streambuf, basic_ios, basic_istream,
// basic_ostream and the string and file streams over it, wide streams included, std::endl and its kin
// templates, one cout per program. Compiler: an overloaded name right of << and >> resolved by the member
// operator's parameter; a typedef of a specialization declared before its template's definition; a pointer
// to a specialization put off while its base is made; earlier declarations' defaults under their own names;
// a written template argument matched exactly in deduction; a base of a virtual base reached through the
// table (wrong code); template-id vbtable names.
// 1.56 (2026-11-03): <strstream> ([depr.str.strstreams]); a body compiled in the middle of another function -
// a constructor template made for an initialiser - keeps its entry-zeroed flags and its statements'
// temporaries in its own frame (wrong code: a std::function made in a variadic template wrote a parameter).
// 1.57 (2026-11-03): <locale> and <codecvt> - the locale with every standard facet, a stream's numbers through
// its num_put and num_get, imbue and getloc, wstring_convert and wbuffer_convert, codecvt_utf8/utf16; the
// time and money manipulators through their facets. Compiler: operator member templates defined outside a
// class; a protected base destructor in an implicit one; a default template argument read in its own
// namespace; a conditional's same-typed arms keep their type; escapes in wide literals are code units;
// <stdlib.h>'s MB_CUR_MAX.
// 1.58 (2026-11-04): <regex> - the six grammars on a backtracking machine, leftmost-longest for POSIX's, with
// regex_traits, sub_match, match_results, regex_match, regex_search, regex_replace and both iterators. Compiler:
// k::name in an expression is k's, not a class template of the namespace around it; a function template's
// default arguments are read in its namespace; a member's definition no longer reads its table entry after
// the body has grown the table (a crash).
// 1.59 (2026-11-04): a destructor that throws at the end of its scope runs once and the objects still alive are
// destroyed; a destructor with no specification is non-throwing, [except.spec]/14; a throw in a noexcept function
// calls std::terminate, not abort; noexcept(pf()) reads a pointer's own noexcept; throw of a prvalue builds the
// exception object in place. Language: pointer to member to bool and the boolean conversion's rank, friend T,
// function-type parameters, decltype of a function, T(4); as a temporary, lists of initializer_lists of two,
// overloaded function arguments decided by the other arguments, the lvalue/rvalue reference tie-break of
// [temp.deduct.partial]/9, packs of template template parameters, inherited constructor templates.
// 1.60 (2026-11-04): <scoped_allocator>. A throwing destructor leaves its object's other members, bases and array
// elements to be destroyed; a return in a destructor goes on to them; an initialiser's temporaries and object are
// destroyed under a throw. Friends defined in a namespace's class template are defined; noexcept on friends, data
// members and parameters; d.base::f() through a member typedef and a class's own private base by name; a trait no
// longer asks for a constructor template's body; tag dispatch rules a candidate out before its body; a reference
// binds a derived object with no constructor asked; an empty base is not copied over what follows it on the
// Microsoft layout. Census complete.
// 1.61 (2026-11-04): one name, one template per namespace - class templates, alias templates and function templates
// of a name in several namespaces, a program's own `vector` beside the library's. Template names are looked up:
// `vector<int>` with nothing bringing it here and `k::Box<int>` for a Box k has not are refused, two using-directives
// finding two templates are ambiguous; using-declarations of class templates; `::X<int>` and `::g(1)`. Release links
// by docs/Build_Policy.md: 7.45 MB to 4.73 MB.
// 1.62 (2026-11-05): the other three targets and Phase 8. By the Fable lane: every program with <iostream> compiles on
// the Itanium targets again, -O2 is -O2 on the C6747 and arm64-darwin past a header's `volatile`, wide file streams go
// through codecvt, Annex B's quantities are tested at the limit, IMPLEMENTATION-DEFINED.md. Three C6000 -O2 miscompiles
// that -O2 reached; the scheduler and a chain of bases in time linear in the program. atomic_flag lock-free on all four
// targets. Every error in a file, warnings, the instantiation chain. `typeid` of a pointer to member and delegation
// under virtual bases on Itanium, a null pointer under `typeid`, a class abstract through a later base; on Windows a
// pointer handler catches a thrown nullptr and every kind of pointer is thrown; va_arg of a class on all four.
// 1.63 (2026-11-10): the user's Sample14A - the C6000 passes in time linear in a block (MVKL/MVKH folded, copies
// forwarded and dropped in one pass each, a push and pop kept in A16-A31 found by lookup) and the x86-64 address
// folds stopped where nothing further down can refuse them, the code they write unchanged. With the runtimes review's
// fixes: an object with no constructor and a destructor is destroyed at exit, a binary operand calling setjmp is
// evaluated first on x86-64 Linux, and the driver's own link takes GRIDE's runtime when it is beside the compiler.
// 1.64 (2026-11-10): the runtimes review's open items (docs/Runtime_Design.md section 16). -g changes no instruction on
// x86-64: a call is walked in place under -g, its body on the call's line; what -g alone writes (locations, lexical
// blocks' labels, the function's begin label) reaches the optimizer as events marked debug, which make no block of
// the flow graph and stop no pass - so grt's Release libraries carry CodeView, their code the same byte for byte.
// The C6000 scheduler (C6xSched.cpp, C6xPipe.cpp) is c90's too. The warning "read here and nothing has been assigned
// to it" counts a local bound to a non-const reference as assigned by the call. -masm=masm: a file may name `dup`,
// the word given up and its zero fills written out.
// 1.65 (2026-11-11): two defects the comparison of the 1.63 and 1.64 installations found in both, by building every
// example. A function declared with a default argument and defined without one was refused - "every parameter after
// one with a default needs a default of its own" - when the function defined before it had used std::string: a
// top-level parameter list with no default left the last list read anywhere, an instantiated member's, to be merged
// into its own (cppparse's PathUtil.cpp, which 1.30 compiled; [dcl.fct.default]/4). And the C6000 scheduler let a
// double result's low word, which lands a cycle before its high word, reach a register in the same cycle as an earlier
// load into it - `LDBU *m, A4` then `INTDP A16, A5:A4` - where sim6747 stops (SPRUFE8 3.8.8; the examples' cpp-table
// at -O2): the write-after-write distance counts the early word, in a block, across blocks and in the pipeliner, for
// c90 as for cpp11. Conformance set p167 holds both, the second run on the C6747 by RTS6x's c6747.ps1.
// 1.66 (2026-11-11): the user's LabelIndex in the C6000 loop passes, joined to 1.65's scheduler (it was written on
// 1.64's). Where each label of the text stands and how many instructions name it are kept in an index, rebuilt when the
// text has been edited, where hoistInvariants, inductionPointers and widenFills scanned the whole text for every
// conditional branch and pipelineLoops for every branch; and pipelineLoops leaves a forward conditional branch before
// asking recognise and recogniseWindow, which both answered "the head is not above". A switch of 16,384 cases took
// 282 s for the C6747 at -O2 and takes 3 s. The code written is the same: 1,143 sources - the conformance programs,
// the examples and the runtime probes - give 1.65's C6747 assembly at -O2 byte for byte.
// 1.67 (2026-11-13): a cv-qualifier after a type's name. `T const &`, `std::size_t const n`, `S volatile s` - a
// `const` or `volatile` after a class, a typedef, a qualified name or a template parameter - were refused with
// "expected a name": the specifiers' reader took them after a built-in type in its own loop but returned as soon as
// it had any other, and left the qualifier for the declarator ([dcl.type]/1; open since the review of 1.62 noted it).
// And `const` or `volatile` written twice among one declaration's specifiers - `const int const`, `S volatile
// volatile` - is refused, where every release took the second silently ([dcl.type]/2); one a typedef holds is not
// a second. Conformance set p168: one program of every place the qualifier may follow a name, three refused.
// 1.68 (2026-11-13): what the conformance suite's first whole run on the C6747 found that no document listed
// (tests\conformance\run-conformance-c6747.ps1: 1,008 of 1,096 valid programs at 1.67). The difference of two
// pointers is of the type <cstddef> calls ptrdiff_t on every target - the C6747 gave `long` where its ptrdiff_t is
// `int`, so `decltype(q - p)`, an overload and a deduced argument each saw another type ([expr.add]/6). The type_info
// of a class that only a `throw(T...)` list names is emitted where the list is the unwinder's table, which names it -
// it was dropped as unused and the program did not link (q200 b33). And __STDCPP_THREADS__ is 1 on the hosted
// targets, not defined on the C6747 ([cpp.predefined]/2). Conformance set p169; EXCLUSIONS.md says which text is
// tracked, IMPLEMENTATION-DEFINED.md lists mbstowcs and nexttoward among what RTS6x lacks.
// 1.69 (2026-11-18): a handler's locals when an exception leaves the handler ([except.ctor]/1), on the Itanium targets and
// the C6000. A cleanup inside a handler hands over to the handler's own end and does not resume, so no enclosing cleanup
// runs after it - and its pad destroyed its own block's objects alone: `catch (int e) { T t(e); { T u(e); throw; } }` left
// t standing, and so did a `try` in a handler whose own handler threw or that caught nothing. A pad now destroys what
// the handler's block built since it was entered, as a `try` body's always did for the `try`; EXCLUSIONS.md loses the
// item (the suite's eh05 and eh09 on the C6747). And on x86_64-windows a handler's by-value parameter is destroyed
// when an exception leaves the handler - a throw from its block, or `throw;` ([except.handle]/16): the handler's
// funclet had no state for it, so `catch (E e) { throw 1; }` left e standing, on Microsoft's runtime and GRIDE's
// alike (found by p170's first program, which the C6747 passed and Windows did not). Conformance set p170.
// 1.70 (2026-11-18): several files in one command say how they get on (the user's: cppparse's 39 files were all
// started within five seconds and the screen then stood still for ten more, which reads as a compiler that hangs).
// A file says when it is done, with its seconds and the count so far - `[thread 4] done Sema.cpp - 9.8 s, 31 of 39` -
// and while files are compiling and nothing has been written for two seconds, a line says how many are done and
// which are in hand, the longest first. The threads are made three at a time, a set at work - each with its file in
// hand and said - before the next set is made, and none is made for work the earlier ones have taken; the assembler's
// runs the same. -nologo keeps all of it off, and a single file's output is as it was. No instruction changes.
// 1.71 (2026-11-18): an exception leaving a noexcept function calls std::terminate on the Itanium targets and the
// C6000 ([except.spec]/9, [except.terminate]/2). The pad that ends such a function called abort itself, so a handler
// set with set_terminate was never reached (the suite's nx01; a destructor's implicit noexcept the same, eh02).
// With RTS6x 1.5, whose unwinder now takes a throw(T...) list for the barrier it is, EXCLUSIONS.md loses the item.
// 1.72 (2026-11-18): on the C6000 a function that reads or writes a volatile object keeps its -O (the first
// measurement against TI's cl6x: 70.7 times its cycles on a register read in a loop, because such a function was
// written as at -O0, the whole of it - and on a DSP every device register is volatile). A volatile local stays in
// memory; the loads and stores of each expression that touches a volatile lvalue are marked in the text the
// scheduler reads (`*A4!v`), and the scheduler keeps a marked access as written: never the remake of another, never
// dropped where its value is unused, in its order among the marked ones, its loop left to run as written. Fewer marked
// accesses after the passes than before writes the function again as at -O0 (CPP11_VOLATILE_O0 asks for that way).
// tests\volatile holds thirty shapes of access whose loads and stores, counted and listed by sim6747 1.5's --watch,
// are the same at -O0, -O1 and -O2. Beside the master oracle, CCS 7.4's cl6x 8.2.2, they are the same but where it
// reads C++03's rules: it makes no read for a volatile lvalue whose value is discarded (`v;`, the left of a comma,
// a delay loop of them), which C++11 [expr]/11 makes one; and `b = ++v` it reads back, which cpp11 does not.
// 1.73 (2026-11-19): <tuple>'s constructors from a pair belong to a tuple of two elements ([tuple.cnstr]/17-22).
// They were candidates for any tuple, so forward_as_tuple(std::move(key)) of a key that is itself a pair - what
// map's operator[] makes of an rvalue key - took the pair apart instead of holding it, and
// `std::map<std::pair<int, std::vector<long> >, V> m; m[Key(a, b)]` was refused ("'__cxx1_head' is 'struct pair<...>'
// and this is 'int'"). Found by the cppparse example at cpp's 5f463e2 (eh\EhClFunclets.cpp); the suite's mk01.
// The headers alone change; the compiler's code is 1.72's.
// 1.74 (2026-11-19): two of what Fable 5.1's note on 1.62 and 1.73's own finding left.
// A member value-initialised in a constructor's list, `: m()`, was zeroed or had its default constructor run by an
// index into the functions, "none" being the count of functions when the list was read - and the members built
// before it add functions. A constructor template instantiated for an earlier member took that index, and
// `: first(std::forward<A>(a)...), second()` then called it on an int `second` and did not zero it: pair's
// piecewise constructor with a key that is a pair of a class, which is map's operator[] with such an rvalue key
// (the call was to a constructor nothing wrote out, so the program did not link - 1.73's exclusion, gone). "None"
// is a value of its own now. The suite's vi01.
// On the C6747 `typeid(*p)` tests p and a null one throws std::bad_typeid ([expr.typeid]/2) through
// `__cxa_bad_typeid`, as on the other Itanium targets: RTS6x has the routine since 1.3, and TI's own runtime has
// it (CCS 7.4, cl6x 8.2.2), which is what the compiler had waited to know. The exclusion goes.
// 1.75 (2026-11-19): <atomic> lock-free, which Fable 5.1's note on 1.62 had as the library's one item, and what
// its test found in passing.
// On x86-64 and arm64 an atomic scalar of 1, 2, 4 or 8 bytes - bool, the integers, an enumeration, a pointer,
// float, double - is lock-free: is_lock_free() true, the ATOMIC_*_LOCK_FREE macros 2. Its operations are sixteen
// functions the backend writes into each file that calls them, as it writes atomic_flag's exchange
// (`__cxx1_atomic_<load|xchg|add|cas>_<1|2|4|8>`, Spelling.h): `xchg`, `lock xadd` and `lock cmpxchg` on x86-64 in
// MASM's and AT&T's spellings, exclusive load-and-store pairs on arm64. and, or and xor are the compare-and-exchange
// retried; every order is given as seq_cst. A class, and every type on the C6747, stays under the one lock.
// Four threads on Windows count exactly with each size, and GRIDE's masm encodes the sixteen as ml64 does (but for
// the order of two prefixes); the Linux and arm64 texts are assembled by clang and not run, as all of those targets.
// `int x = a;` of a std::atomic<int> was refused: of two conversion functions to one type - <atomic> declares
// `operator T() const volatile` beside `operator T() const` - the compiler took neither. The one that fits the
// object is taken, the less qualified of two that fit ([over.ics.rank]/3).
// is_integral, and so is_arithmetic, is_fundamental and is_scalar, said false of wchar_t, char16_t and char32_t
// (atomic<char16_t> had no fetch_add), and is_signed and is_unsigned both said false of plain char and of those
// three; is_fundamental said false of std::nullptr_t. <type_traits> has them (a sweep of every unary trait over
// forty-eight kinds of type, beside cl's and clang's answers, found the last and no more).
// A like sweep of the relations and the transformations found two faults of the compiler's.
// cv brought to a reference by a typedef or a template argument was kept as a type of its own: `const T` with
// T = int & behaved as int & and was not the same type, so add_const<int &>::type was not int & ([dcl.ref]/1,
// [meta.trans.cv]). TypeTable gives a reference no cv.
// A type-id for a function that returns a pointer or reference to a function or an array, the name left out -
// `int (*(double))(double)` - was "expected ')'": the parenthesis after the `*` was read as one more parenthesised
// declarator, where it opens the parameter list. And `typedef int (*Picker(double))(double);` dropped that list
// and named the pointer the function returns.
// A third sweep, of tuples, pairs and function objects in use, found these.
// A reference was not bound through a class's conversion function to an lvalue ([dcl.init.ref]/5): `int &r =
// std::ref(n);` and `bump(std::ref(n))` were refused, a `const int &` took a copy, and make_tuple(std::ref(n))
// did not compile - reference_wrapper's whole use. bindReference binds what the function returns, and
// rankArgument counts it a user-defined conversion.
// In the headers: std::function made from or assigned nullptr was refused (its template took std::nullptr_t
// beside the constructor meant for it); tuple_cat took tuples only, not a pair; tuple_element of a const pair or
// tuple was refused, and tuple_size knew const alone; a tuple of an rvalue reference could not be copied where
// forward_as_tuple's is returned; std::hash of unique_ptr and shared_ptr was not there. is_trivially_constructible
// <int, C> said true where C's conversion function does the work.
// Left as it is, rare: is_nothrow_assignable<C, int> says true where the int is converted by a constructor that
// may throw (EXCLUSIONS.md).
// The suite's p175: at01, at02, tr01, cr01, dc01, rb01, tu01.
//
// 1.76 (2026-11-19): what a second round of sweeps beside cl found - the sequence containers, the associative and
// unordered ones with the adaptors, the algorithms, strings with their conversions and the streams, smart pointers
// with <chrono>, <ratio>, <random>'s engines and <regex>, threads with locks and futures. Six programs, each built
// by cl and by cpp11 and their outputs laid side by side; five faults, one of them silent.
// The silent one, in the x86-64 optimizer at -O2: a function that kept a pointer to function in a preserved
// register and called through it (`call *%r13`) had that register's save dropped as unused - dropUnusedSaves
// counted registers named as operands and as bases, not the one an indirect call goes through - so its caller's
// value in the register was lost. partition_copy, its predicate the sixth argument, was one such: a count computed
// before the call read 0 after it. Present since at least 1.73; -O0 and -O1 were right.
// A braced list as an argument, where an overload set holds a function and a specialization of a template beside
// it that take the same type, goes to the function ([over.match.best]/1): `m.insert({ "e", 5 })` after
// `m.insert(std::make_pair("d", 4))` was refused as ambiguous, the earlier call's specialization standing beside
// insert(const value_type &).
// A member function template hides a variable of the same name at namespace scope inside its class, as any member
// does: a program with a global `go` did not compile <future>, whose packaged_task has a member template `go`.
// In the headers: std::sort, stable or not, of move-only elements was refused (the pivot was copied; it is now
// followed in place); stoi, stol, stoul, stoll, stoull, stof, stod and stold on Windows printed a message and
// ended the program where [string.conversions]/2 has them throw invalid_argument and out_of_range.
// condition_variable::wait_until and wait_for said no_timeout for a wait that had timed out, once in twenty runs:
// the clock was asked afterwards, and the system's wait, counted in whole milliseconds, can end a fraction of one
// before the time point. The wait's own answer is used.
// On the C6747, in a function whose code passes 61 KB - its exception table is then in the 32-bit form - a handler
// was not found and the program ended in std::terminate when an earlier try block of the function had a piece
// with no instruction in it: a try is split around the regions inside it, such a piece was written with the
// length 0, and in that form a first word of 0 ends the table. Found by the strings sweep's main, 64 KB
// unoptimized; such a piece is now left out.
// And what a report from the field brought (CCS's SampleExt, Debug, "does not fit in SHRAM"): `<iostream>` made
// the four wide streams in every program - basic_filebuf<wchar_t>, the wide stream classes and the facets they
// reach, a quarter of the code of a program that prints with std::cout, 39 KB unoptimized on the C6747. They are
// made in a program that names one of them: `[[__cxx1::when_spelled(name)]]`, this compiler's own attribute for
// its headers, has a declaration read only in a unit that spells the name after it.
// Seen on the way and left for the next release: `X<void>::f()` is refused where f is a static data member that
// is a pointer to function.
// The suite's p176: sq01, as01, al01, st01, sm01, th01, so01, lk01, ws01, ex01.
//
// 1.77 (2026-11-20): the gaps 1.76 left, and what filling them showed. A probe of `noexcept` beside cl - five
// hundred questions of the language and the library - was the measure; it began as one line of EXCLUSIONS.md.
// Wrong code, silent: `static_cast<K>(k)` and `(K)k` of an object to its own class were the object itself - no
// copy constructor ran, and `static_cast<K>(k).set(7)` wrote into k ([expr.static.cast]/4); the same cast of a
// derived object to a base by value, read through `.`, ended in the code generator. A call written in a
// namespace that has a function of the name never reached the global namespace's function of a global class
// (`swp(c, c)` inside `lib` with a `lib::swp`), and a template's call missed the function of the argument's
// namespace declared after the template - so `n::swap(E &, E &)`, declared after <utility>, was not what
// std::swap of an array of E, pair<E, C>::swap or iter_swap called ([basic.lookup.argdep], [temp.dep.candidate]).
// Refused where valid: `X<void>::f()` through a static data member that is a pointer to function; `delete (T *)p`
// ([expr.delete]/1, a cast-expression); `dynamic_cast` to the operand's own class or a base of a class with no
// virtual function ([expr.dynamic.cast]/3, /5); `a = b` of a class that writes both assignments `= default`;
// `noexcept(noexcept(x.swap(y)))` and every exception-specification that names the function's parameters
// ([basic.scope.block]/2).
// What `noexcept(e)` and the traits answered wrong: is_nothrow_destructible said false of every class with a
// destructor of its own ([class.dtor]/3 makes it noexcept), and with it is_nothrow_move_constructible of
// unique_ptr and of everything holding one; the constructor an implicit conversion calls, the copy that
// initialises a by-value parameter and the copy a cast makes were not counted (is_nothrow_assignable<C &, int>,
// the last line of 1.75's list); what a `sizeof` or `decltype` inside the operand names was counted; a call of a
// virtual function was "through a pointer" whatever the function promised; a member template's specialization
// had no exception-specification at all, so `shared_ptr<B>(d)` could throw; a move assignment written
// `= default` had none either, and `noexcept = default` was not noexcept.
// What it cost in code: a `noexcept` specialization of a function template carried a handler calling
// std::terminate whatever its body - std::move's too - because the count of calls was not started at the body;
// and a specialization named only in an unevaluated operand was written into the program ([basic.def.odr]/2),
// so what it called had to be defined for the link.
// In the headers, what C++11 writes noexcept and was not: the observers of map, multimap, set, multiset and
// array, initializer_list, move, forward, swap and pair's and tuple's swap (as the standard conditions them),
// tuple's copy, move and move assignment, the constructors of exception, bad_alloc, bad_cast and bad_typeid,
// terminate, type_info's members, duration's default constructor; and the leaf helpers a destructor calls
// (the tree's walk, char_traits, allocator::deallocate, the string's internals), vector's move constructor.
// `what()` is left without it: a program's override written without noexcept, which cl takes, would be refused.
// Measured on the C6747 with CCS's SampleExt: 4.8 KB less unoptimized, 2.6 KB less at -O2, the output the same.
// Left, in EXCLUSIONS.md: a member declared after it named in a member's exception-specification (CWG 1330);
// `noexcept(e)` on a variadic function template; a copy constructor [class.copy]/7 deletes for a written move
// assignment is still called; `T t(e);` where a template's T is a reference; and - no fault, a cost - a temporary
// copied into the object it initialises where [class.copy]/31 lets the copy be left out, as cl and clang leave it.
// An unevaluated operand puts back the marks of use it made, each its own (a mark is what has a specialization's
// body written): 0.3 s more on the suite's heaviest program, 1.3 s to 1.6 s.
// The suite's p177: dm01, dc01, nx01, df01, cc01, ad01, ns01, ns02, lb01.
//
// 1.78 (2026-11-20): the copies [class.copy]/31 lets an implementation leave out, left out - the cost 1.77's
// probe measured and listed. A temporary of a class that would be copied or moved into an object of that class
// is that object: a local (`K h = K(5);`, `K h(K(5));` - the variable takes the temporary's frame slot), a
// by-value argument (`take(K(5))` - the temporary's address is what is passed; who destroys it stays as the ABI
// has it for a copy), the returned object of a class with no destructor (`return M(a);` called M's move; one
// with a destructor was built in place already), a temporary's own argument (`K(K(5))`), and - the temporary's
// constructor given the object's address - an object at namespace scope, a static member, a static local, an
// array's element, a member named in an initialiser list (`k(K(a))`), the object of `new K(K(6))`. The
// constructor left out is still the one that is chosen and checked: accessible, and not explicit in a
// copy-initialisation. What is not left out: an arm of `?:` (cl copies one there too), and a derived temporary
// into a base. With it a program that counts its constructors prints cl's and clang's numbers.
// Refused where valid, met on the way: `K g(K(42));` at namespace scope was read as a function's declaration
// ([dcl.ambig.res]/1: `K(42)` is no parameter).
// Measured on the C6747 at -O2: 0.6 % less code over the suite's seventeen sweep programs, 3.6 % in the one of
// tuples and pairs; none in CCS's SampleExt, which writes no such initialisation.
// The suite's p178: ce01, ce02, dg01.
//
// 1.79 (2026-11-20): three of 1.77's listed gaps, and what three sweeps of the language beside cl found - lambdas,
// classes, templates with the rest of C++11, each a program built by cl and by cpp11 and the outputs compared.
// Refused where valid: a reference initialised in parentheses, `int &r(v);` - in a block, as a static local, at
// namespace scope, and as `T t(e);` where a template's T is a reference ([dcl.init]/16); a reference to a pointer
// given an array or a function, `void f(const char *const &); f("s");`, and with it `std::tuple<int, const char
// *> t(1, "s");` and make_tuple of a string literal ([dcl.init.ref]/5 with [conv.array]); a lambda with an
// exception-specification, `[]() noexcept { }` ([expr.prim.lambda]/5); a pointer to a member of the class being
// defined, written inside it, on Windows (`int Outer::*pick();` - a member function pointer made there takes
// cl's shape for the class's model once the class is complete); a member function whose parameter list is
// inside its declarator's parentheses - `int (*f())(int);`, `int (C::*g())();`, `int (&h())[3];` - which was a
// data member, or was declared with no parameters ([dcl.fct]); a template template parameter's pack deduced
// from a template that lists its parameters one by one, `C<T...>` against `std::vector<int>`
// ([temp.deduct.type]/9).
// Accepted where ill-formed: the copy constructor of a class that writes a move assignment is deleted
// ([class.copy]/7) - such a class was copied by its bytes; three programs of the suite now refused.
// Answered wrong: `noexcept(e)` on a variadic function template was never read - a pack, or a non-type
// parameter, made the specification wait - so `noexcept(std::swap(t, t))` of two tuples said false.
// Left, in EXCLUSIONS.md: `c + 3` where c's class has both `operator+` and a conversion to double is ambiguous
// and is taken as the member's; an attribute on a declaration it does not apply to is not refused.
// The suite's p179: rf01, pb01, nv01, mp01, tt01; neg dc01, dc02, dc03.
//
// 1.80 (2026-11-20): the three gaps 1.79 listed, and what four more sweeps beside cl and clang found - expressions,
// conversions and overload resolution; declarations and initialisation; exceptions and lifetimes; the library.
// Refused where valid: a template-argument list with an operator in parentheses inside it, as an argument of a
// call - `f(std::is_same<decltype(a < b), bool>::value)`, `X<(n >> 1)>` (fifteen scans counted the angles
// inside the parentheses; groupCloseAt); an assignment or a prefix `++` assigned to again - `(a = b) = c`,
// `(a += 1) += 2`, `++ ++a`, `(++a)++` - and `&(a = b)`, which the code generator refused ([expr.ass]/1); unary
// `-`, `~`, `*` and a subscript on a class with a conversion function to a number or a pointer, `p == nullptr` for
// such a class, and of two conversion functions the one the object chooses ([over.built], [over.match.conv]/1);
// `&*pf` and `(&*pf)(2)` for a pointer to a function, which was `&pf`; `enum E : bool` ([dcl.enum]/2);
// `const int &r = {9};` in a block, and with or without `=` at namespace scope and as a static
// ([dcl.init.list]/3); a braced element of an initializer_list whose class has an initializer-list constructor
// the items do not fit, `std::vector<S> v{{"x", "y"}, {'a'}}` ([over.match.list]/1); a function type written
// after a pointer operator, `const char *()`, `int *(int)` ([dcl.name]); a conversion to a member class of a
// class template's specialization through its constructor, where being a parameter's type had not defined the
// class ([temp.inst]/1); a member's `noexcept(e)` that names a member declared below it (CWG 1330 - read again
// when the class is complete, round by round until nothing changes), and there and in a trailing return type a
// non-static member function called by its bare name or through `this` ([expr.prim.general]/3).
// In <string>: `s.erase(0)`, `s.erase(0, 0)`, `s.replace(0, 0, t)`, `s.insert(0, 0, c)` were ambiguous - the
// iterators are pointers and 0 is a null pointer constant; the iterator overloads that have a position overload
// beside them take a `__where`, which a pointer converts to.
// Answered wrong: `f(e)` for `enum E : short` chose f(int) over f(short), and f(short) beside f(long) was
// ambiguous ([conv.prom]/4, CWG 1601); `static_cast<D>(s)` and `(D)s` called s's conversion function where D
// has a constructor from it - a cast from another class is `D t(s);`; `P(v)` for a class P with no constructor
// and a v whose class converts to P copied v's bytes as if they were a P; `decltype(S().*pm)` was `int` and is
// `int &&` (CWG 1213); a member's `noexcept(e)` that calls a member declared below it answered its early
// reading. Permitted and now as cl: `new T[n]{T(1), T(2)}` builds each element in place.
// Accepted where ill-formed: `c + 3` where the class's own operator and the built-in one through its
// conversion function are each the better for one operand ([over.match.oper]/3); `D d = s;`, `const D &r = s;`,
// an array's or an aggregate's element from s, where D's constructor from S and S's conversion function to D
// are equally good ([over.match.copy]/1 - an argument and a returned value were refused already);
// `[[noreturn]]` and `[[carries_dependency]]` on a class or an enumeration.
// Left, in EXCLUSIONS.md: a member's noexcept asked inside its class before the class is complete; `this->m`
// of a data member in a trailing return type in the class body; on Windows, a local aligned beyond 16 bytes in
// a function with a try or a destructor.
// The suite's p180: ta01, as01, bo01, fd01, ep01, dc01, rb01, nl01, sz01, na01, ne01, op01; neg am01-am04,
// at01, at02.
//
// 1.81 (2026-11-24): the wrong code the user trial of Setup 1.10.5 found - three users, 73 programs of their own,
// every fault reduced and judged by clang. Answered wrong, silently: an object of a class whose copy is a call,
// returned by value, was built in the callee's frame and its bytes moved to the caller's - an object holding its
// own address pointed back into the dead frame, and every std::map, std::set and std::list returned by value
// walked on past its end ([class.copy]/31-32: a temporary of the class is now built at the caller's address, the
// named return value is the caller's object where every `return` of its scope names it, and anything else is
// moved or copied there by its constructor - returnInPlace); a virtual call's class result was copied by its
// bytes into another temporary and destroyed under the copy (`(.vc = &obj, call)` was not seen as a call -
// resultCall); `return make(x).b;` destroyed the temporary before copying its member; a temporary in an arm of
// `?:` whose result is not a class was destroyed whichever arm ran ([expr.cond]/1); the temporaries of a member's
// default construction in a constructor - `allocator_type()` for an unordered_map - were left pending and
// destroyed in the next inline member function, on its frame; `const B<T> *` was not deduced from a pointer
// variable to a derived class, only from `&x` ([temp.deduct.call]/2), and an overload taking `...` was chosen;
// an enumeration inside a function type was keyed as its underlying type, so `Name<void(Color)>` was
// `Name<void(int)>` ([temp.type]/1). Missing code: an explicit instantiation definition of a class or a member
// emitted nothing nobody called in the unit ([temp.explicit]/8); a constexpr function was not inline
// ([dcl.constexpr]/2), and one in a header two units include was "already defined".
// Listed in EXCLUSIONS.md: the 29 shapes of valid C++11 the trial found refused, a crash, three of the library.
// The suite's p181: rv01, nr01, vc01, co01, mt01, um01, dp01, ef01, ei01 (two units), ci01 (two units).
//
// 1.82 (2026-11-25): the 29 shapes of valid C++11 the user trial of Setup 1.10.5 found refused, and its crash.
// The crash: a typedef gave an unnamed class its name for linkage wherever one named it, not only where its
// declaration defines the class ([dcl.typedef]/9) - `typedef T type;` in a template over an unnamed union, and the
// union's name held a specialization over itself: std::swap of one recursed until the stack ran out. Lookup: a
// friend's body written in its class finds the class's statics ([class.friend]/7, friendScope_); a lambda's `[&]`
// keeps a const object const, its operator() in a member template is no member template's, its parameters may
// expand a pack; `name<...>` in a class's body is its member template before a namespace's; a member template of a
// global class reads in the global namespace wherever asked for, and argument-dependent lookup reaches a namespace's
// function template beside an ordinary function found first; a function template's specialization keeps its own
// namespace; `la::rank(x)` beside another namespace's class template rank; a using-directive's names join the
// global namespace's ([namespace.udir]/2); `ns::S::S()`'s mem-initializers read in ns; a static member's default
// argument sees the class template's parameters. Templates: a member template's declarator in parentheses
// (`(*f())(void *)`); `&C::f<T>` of a static member template; a nested type in an out-of-line member's parameters;
// `Hook T::*M` read in its template's namespace; a partial specialization leaving defaults out; an array bound's
// parentheses in an out-of-line static member; `X{r}` for the injected-class-name; a typedef of a specialization
// over an incomplete class waits for a use ([temp.inst]/1); `const K` and `K` were one key spelling, and
// `std::map<K, V> &` deduced K twice; a pack pattern's end counted a member template's `>` against parentheses;
// `sizeof...` in a signature (`sZ`); zero-initialising an enum class. constexpr: a list temporary folds; a
// constexpr friend or operator returning its class keeps no const; a call through a function-pointer argument.
// Special members: a defaulted copy assignment beside a written move assignment. A friend function template
// defined in its class ([temp.friend]). Found when the trial's projects were built again: a call named by a
// block's `using std::cos;` is unqualified for argument-dependent lookup, which makes the associated namespaces'
// function templates (ad::cos<T> from ad::sin<T>), and such a using-declaration hides the namespace's own
// templates of the name; a typedef puts off its own template-id alone, not what its arguments make.
// The suite's p182: fr01, un01, la01, mt01, nl01, tp01, cx01.
//
// 1.83 (2026-11-25): the library faults the user trial of Setup 1.10.5 found, and one its case found beside
// them. A namespace's class template named bare in an expression where nothing brings it is refused as in a
// type ([basic.lookup.unqual]; `is_same<int, int>::value` at global scope was std's), and a function template a
// call can reach is not hidden by such a class template (a program's own `rank` beside std::rank). On the C6747,
// math.h's `trunc` and `round` are inline functions in C++ and macros for RTS6x's names in C alone ([headers]/6:
// <sstream>, <cmath>, <iostream> in that order failed in <fstream>, ios_base::trunc taken by the macro), and
// numeric_limits says what CCS 7.4's <limits> says - denorm_absent, denorm_min() the least normal value, not IEC
// 559 - the C674x flushing subnormals as sim6747 does. And fpclassify and isnormal of a float judge it as a
// float, not widened to a double, where every subnormal float was normal. The suite's p183: tt01, ho01, dn01; neg
// tn01.
//
// 1.84 (2026-11-30): the wrong code the electrical engineer's trial of 1.83 found on the C6747, and what the user
// trial of Setup 1.10.5 had left. At -O2 the C6000 pipeliner held a store and a later load of the same bytes in
// order only across one turn: `y[i] = y[i - 2] * 0.5f` read y[i] before the turn two back had written it once three
// turns overlapped, and a feedback comb in place over interleaved I/Q samples was wrong in 59 of 62 - the edge is
// now at the nearest turn the two may meet (the trial's sweep: 16 of 100 shapes wrong, now none). A `?:` of class
// values folds in a constant expression ([expr.const]/2; `static_assert(pw(5).r == 32, "")`). A using-directive's
// names are found at the nearest namespace enclosing both it and the namespace it names, and join that
// namespace's own there ([namespace.udir]/2: `using namespace a::c;` in a::b had a's g hide c's, and g(1.5)
// called g(int)). A member typedef of a specialization over a class still incomplete waits for a use, as one at
// namespace and block scope does ([temp.inst]/1: `struct Node { typedef std::pair<int, Node> Entry; };`). And two
// messages: `(void)x` is no read of x, and a call no candidate takes names the function as written, never an
// argument-dependent lookup set's key ("$adl:item#245"). The suite's p184: pr01, cq01, ud01, td01; neg cn01.
//
// 1.85 (2026-11-30): four of the electrical engineer's small recommendations, with c90 1.4, sim6747 1.7 and RTS6x
// 1.8 beside it. TI's placement and alignment pragmas, DATA_ALIGN, DATA_SECTION and CODE_SECTION, are ignored as
// every other pragma is but warned of (a buffer for EDMA was silently 24 bytes off a 64-byte line); c90 refuses
// `#pragma pack` for the C6747 as cpp11 does. TI's cl6x macros _TMS320C6X, _TMS320C6740, __TI_EABI__ and
// __little_endian__ are defined on tms6747, and an error that lands on one of TI's keywords or intrinsics
// (`interrupt`, `cregister`, `restrict`, `near`, `far`, `_sadd`, `_mpy2`, ...) says it is TI's and what to write
// instead - the words are ordinary names to ISO C and C++, and stay so. sim6747 --run -p profiles a linked program
// by function, and an option --run does not know is named, not opened as the file. c90 takes a structure or union
// in va_arg on Windows x64 and the C6747; RTS6x's division flushes a subnormal operand and result to zero as the
// C674x's own arithmetic does (DBL_MIN / 2 was printed as 1.1e-308 and compared equal to zero); and building Setup
// stops when the Help's table of versions names another Setup. The suite's p185: tm01, dv01.
//
// 1.86 (2026-11-30): the electrical engineer's recommendation 3, with RTS6x 1.9 and grt 1.2 beside it - a
// single-precision library for the C6747. RTS6x has C99's float functions, all 57 (sqrtf to fmaf), declared in the
// shared math.h, and <cmath>'s float overloads call them where they computed in double and rounded; grt compiles the
// same sources for Windows, where the suite's programs take the Microsoft runtime's own. Twelve are worked in double
// by kernels written for a float's 24 bits over the double library's tables (src\math\FloatMath.h): sinf, cosf and
// tanf by a reduction by pi/2 in two parts and short series, expf and exp2f by exp's table of 2^(j/128), logf, log2f
// and log10f by log's, atanf and atan2f by atan(j/16), powf from the two, and sqrtf by Newton's method with an exact
// test of the midpoint, so correctly rounded; seven are done on the bits (fabsf, copysignf, truncf, floorf, ceilf,
// roundf, nextafterf), fmaf corrects a double sum that lies halfway, and the rest are the double function rounded
// once. Over a million arguments each every one is within 0.501 ulp of the double function, and within an ulp on the
// C6747 (RTS6x's floatmath test, c6747.ps1). Cycles per call on the C6747 against the double route: sinf and cosf
// 2.1 times fewer, tanf 7.5, atanf 7.1, exp2f 5.7, log10f 4.5, logf 2.4, floorf 2.2, powf 2.1, expf, sqrtf and
// atan2f 1.4.
//
// 1.87 (2026-12-01): the electrical engineer's recommendation 4 - the C6000's code for DSP loops - with c90 1.5 beside
// it, whose C6000 code goes through the same passes. At -O2 alone (-O1 is 1.86's, the level to fall back on):
// inductionPointers takes a load into its own address register and an index counted down (a FIR's x[c - k]), and puts
// each pointer on the side whose .D the loop uses less; steppedBases makes a base address the loop forms from its
// counter each turn (a biquad stage's q + s*28) a pointer stepped once a turn; renameTemporaries gives a value the
// allocator wrote into a register written again later in the run a register of its own, before the loop passes and
// before the scheduling; unrollShortLoops writes out a counted loop of 1 to 8 turns known from constants (64
// instructions at most); a local scalar whose address is never formed is marked in its frame operand (!p), its loads
// kept out of a loop that does not store it and not ordered against stores through pointers; two accesses through one
// value are told apart by their offsets; a function with a loop and no call keeps eight more locals (B16-B23). The
// pipeliner balances a body over the two sides - a copy folded into the instruction that made its value, a load moved
// to the other side's data path, the count's step on the freer side - so that a Q15 FIR's kernel is LDH || LDH ||
// MPY32 || ADD || ADD, one cycle a tap. Two faults met on the way and mended: the pipeliner left a carried register dead
// at the exit in a copy, which the remainder loop reads (a pointer stepped by ADD); and a private slot's store inside a
// volatile expression (!p!v) was taken for a pointer store. The trial's kernel_bench (cycles, 1.86 -> 1.87, TI cl6x):
// float FIR 83,100 -> 77,400 (70,810); Q15 FIR 87,600 -> 51,600 (20,887); biquad 66,000 -> 33,000 (16,025); FFT
// 186,900 -> 94,800 (61,163); 4x4 matrix x1000 1,872,300 -> 758,400. The trial's 37 programs print and exit as with
// 1.86, 1.135 times as fast (geometric mean, RTS6x built by 1.87). The suite's p187: sp01, pv01.
//
// 1.88 (2026-12-02): the next round on recommendation 4, with c90 1.6 beside it (the same passes). At -O2: a ?: whose
// arms are plain values - constants, variables, casts, compares, the cheap arithmetic, no call, store, volatile,
// division or *p - is a select, the condition and both arms evaluated and `[A1] MV A6, A4` choosing (Tms6747::visit of
// Conditional); a local no pointer reaches, stored and read back in one straight run, is read from the register it was
// stored from (forwardPrivateSlots); the cleanup rounds and foldAddressing run before the pipeliner too; the pipeliner's
// address forms take a pointer stepped by its own ADD or ADDK; a round of 3, 5 or 6 turns where the power of two above
// is more, the rounds counted by MPY32U by the reciprocal (a Q15 FIR of 64 taps leaves one turn to the remainder loop
// where it left seven); a loop of a few turns known from constants is pipelined only where that pays for its prologue
// and epilogue; a local object's address carries its bytes (`SUBAW A15!o232_64, 58, A4`), so that the pipeliner's
// address forms and the block scheduler (accessObjects) tell accesses to two local arrays apart. Three faults the select
// met and mended, each a pass that ended a value's web at a predicated write, which keeps the old value where its
// predicate fails: numberValues renamed the else constant past it (p165's fl01, p156's st04 and st07, five more), and
// hoistInvariants and hoistConstantPairs moved it out of a loop (l7a's numeric_operations: inner_product with
// `a == b ? 1 : 0` summed the second range). CPP11_C6XTRACE=2 prints the early passes' text too. kernel_bench (cycles,
// 1.87 -> 1.88, TI cl6x): Q15 FIR 51,600 -> 33,900 (20,887); FFT 94,800 -> 86,400 (61,163); CRC-32 41,100 -> 33,300
// (32,920); biquad 33,000 -> 35,100 (16,025: its stage loop pipelined at II 9 pays past about eight stages, and the
// benchmark's four take the sequential path); float FIR 77,400 -> 77,100; 4x4 matrix x1000 758,400 as it was - what it
// lacks is registers, not the order of its accesses. The trial's 37 programs print and exit as with 1.86, 1.149 times as
// fast. The suite's p187: se01, se02, ob01.
//
// 1.89 (2026-12-02): the biquad and the FFT of recommendation 4, with c90 1.7 beside it (the same passes). At -O2, in the
// pipeliner (C6xPipe.cpp): a pointer the body steps once by a constant and reads only as the base of `*P`, `*+P(k)`,
// `*-P(k)` keeps its name - each access's offset moved back by the steps it has seen at its cycle, the epilogue stepping
// it on for the turns in flight and the exit taking those steps off (holdPointers) - where the renaming kept three
// copies of a biquad stage's pointer, rounds of four turns, and four stages ran as written; a step folded into an access
// (`*P++`) is unfolded for it. Addresses the text cannot compare - two pointers a function was given - are told apart by
// a test before the kernel: the accesses whose forms differ by a constant make a cluster, and for each pair of clusters
// one of which is stored through, the guard compares the ranges the two sweep over the whole loop (a stride that is a
// register multiplied out, a count over a million or a stride over 1023 failing it) and runs the loop as written where
// they meet (emitApart) - an FFT's butterflies overlap at II 18 where a turn took 51 cycles. For that the address forms
// take a pointer's value where the loop is entered as a term (`entry:R`), a value the block before the head cannot spell
// as one (`pre:R#n`), and a stride that is a register as the turns gone times it (`t*R`); a constant set several labels
// up is asked of the whole text (constantAt). In the scheduler's passes (C6xSched.cpp): steppedBases takes a register the
// body writes again by giving the pointer a register of its own, shares one pointer among registers that hold one
// address, and takes a stride that is a register shifted (`cw[k * step]`); a product of two constants is the constant;
// what a function returns alone is live at its return (a void function's A4 and A5 were, and an ADD into A5 could not
// become an offset). One fault found and mended, in 1.87 and 1.88 unseen: the names the pipeliner's renaming left unused
// went back to its pool, and the loop's bound - read by the compare alone, no line of the body - went with them, to
// become a copy where a loop needed many (p187's pb01; 1.88 compiles it rightly, the loop not overlapped there).
// kernel_bench (cycles, 1.88 -> 1.89, TI cl6x): biquad 35,100 -> 23,400 (16,025); FFT 86,400 -> 66,600 (61,163); 4x4
// matrix x1000 758,400 -> 730,200. The suite's p187: hp01, sb01, ap01, pb01.
//
// 1.90 (2026-12-02): -xc++ (the user's "Treat .c as .cpp, if c++ project selected"). A .c file is still turned away by
// name - C read as C++ goes wrong where the two disagree, in silence - unless the caller says the file is C++: -xc++,
// or TI's spelling of the same, --cpp_default, which a project brought from CCS may stand on. The file is then
// compiled as any .cpp is: nothing of the language changes with the name. The driver only; no pass and no back end
// is touched, and the code of every program is 1.89's.
// 1.91 in GRIDE (2026-12-02): names in UTF-8, with c90 1.8 and every program of the toolchain beside it (utf8.manifest
// in toolchain/msbuild, given to all of them by toolchain/Directory.Build.props). A narrow main() had its arguments in
// the machine's ANSI code page: a source whose name that page cannot hold - an Urdu name on a Western machine - was
// "cannot open ????.cpp", and a name it could hold was written into a message in that page where every reader of the
// output expects UTF-8. Nothing of the compiler's source changed; the code of every program is 1.89's.
//
// 1.91 here (2026-12-03), apart from GRIDE's: the eleven faults 1.90's test cases recorded. Four programs 1.28 compiled and 1.90 refused: a
// capture taken for a parameter, so a lambda body could not shadow it; `decltype(nullptr)` read as an initialiser's
// first token; `auto main() -> int`, its return type checked before the arrow. Six wrong names: a parameter's
// top-level volatile kept (`_Z1fVPi`), C++20's Tn, an inherited constructor template spelled substituted, a static
// reference's temporary with an extra '?' on Windows. throw-pointer-base-adjust's nullptr_t row is deliberate.
//
// 1.92 here (2026-12-03): 1.91 built with g++ 11 under -Werror, the code unchanged. Three files used std::find with no
// <algorithm>, which libc++ and MSVC include for them and libstdc++ does not; and `c ? Type::kThisConst : 0u` mixes an
// enumerator with unsigned, which g++'s -Wextra refuses - written unsigned(...) at the four places.
//
// 1.93 here (2026-12-03): cl names a constructor inherited from a constructor template as the class's own constructor
// template - `??$?0N@DCT@@QEAA@N@Z` - where 1.92 wrote the plain `??0DCT@@QEAA@N@Z` that clang for this ABI also
// writes; cl is the Microsoft ABI's authority, and names-vs-cl is what said so.
//
// 1.92 in GRIDE (2026-12-04): TI's `#pragma INTERRUPT` and `#pragma NMI_INTERRUPT` are refused on tms6747, with c90 1.9 beside
// it (the user's trial of declarations against CCS 7.4's cl6x, 130 of them: "Only the pragma"). The keyword
// `interrupt` was refused with a note since 1.85; the pragma, which asks for the same thing, was read and dropped as
// every unknown pragma is - and the function it named was compiled as an ordinary one, B B3 at its end and no register
// saved, where cl6x saves what the routine uses and returns through IRP (NRP for the NMI). Wired to a vector it would
// have run and then destroyed the interrupted code's registers. Now an error on tms6747 saying what TI's pragma does
// and what to write instead; on the other targets, where no interrupt comes, a warning that it is ignored. The
// preprocessor only: no pass and no back end is touched, and the code of every program that compiled is 1.91's.
//
// 1.93 in GRIDE (2026-12-04): interrupts on the C6747, with c90 1.10, asm6x 1.5, sim6747 1.9, vm6747 1.6 and compile 1.7 beside
// it (the user's "Now we should build a timer driven interrupt in tms6747 in GRIDEd and GRIDE 2.0. Also add a feature
// to generate a preprocessed file of some .cpp file. Also add the provision that any project could have .asm file in
// it", with CCS 7.4 for reference, and of two ways to write the routine: "Both").
// TI's `interrupt` is taken, and 1.92's refusal of #pragma INTERRUPT is gone with it: `interrupt void isr()`,
// `__interrupt`, `#pragma INTERRUPT` before a function (TI's C++ form) and `#pragma INTERRUPT(isr)` make the function an
// interrupt service routine. At the name the program gave is an entry that takes its frame, saves the EABI's
// save-on-call registers with ILC and RILC, calls the function's body - compiled as any function, under <name>$body -
// puts everything back and returns through IRP (NRP for #pragma NMI_INTERRUPT). The word is the specifier at namespace
// scope only and a name everywhere else. cl6x saves only what a routine that calls nothing uses; this saves all.
// An input named .asm or .s is assembled with the rest and linked, as cl6x takes one. -E takes -o, and TI's
// --preproc_only (-ppo) writes <name>.pp; where GRIDE_PREPROCESS_DIR names a folder a compile leaves <name>.pp there and
// goes on, which is what an outlook's Preprocess File runs.
// **Code that an interrupt may cut into** was wrong in two places, found by running the timer example under 29 timer
// periods at each level: the prologue stored the saved registers below a stack pointer it had not yet moved, and the
// scheduler let the epilogue give the frame up before reading B3 back from it. The frame is now taken first, and a
// frame access keeps its place against a move of B15 (C6xSched.cpp). The code of a function is otherwise 1.91's: 39
// runs of the examples at -O0, -O1 and -O2 print what 1.91's builds print.
//
// 1.94 here (2026-12-04): the two 1.91s brought together - GRIDE's (aff0784), which changed this file's history and no
// source, and this tree's 1.91 to 1.93. The code is 1.93's.
//
// 1.95 here (2026-12-04): GRIDE's 1.92 and 1.93 (5b0496e) - the C6000's interrupt routines, .asm and .s inputs, -E -o and
// --preproc_only, and the two frame orders an interrupt could cut into - merged three-way with this tree's 1.91 to 1.94,
// no line in conflict. Both lines' 1.92 and 1.93 are kept, each said to be whose.
//
// 1.94 in GRIDE (2026-12-04): TI's `__cregister`, with c90 1.11 and asm6x 1.6 beside it (the user's review of what CCS 7.4's
// headers ask of a compiler, TI's own account of it read on its site - SPRUI04 7.5.3 - and "Yes, cregister").
// `extern __cregister volatile unsigned int CSR;` at namespace scope makes CSR the control register of that name;
// `cregister` without the underscores is the word too where more of the declaration follows it. A control register is
// no object: a read of one is a call of __cregister_get_<NAME>() and a write a call of __cregister_set_<NAME>(value),
// routines of one MVC each that the C6747 backend writes into the file for the registers it uses - a call, so that
// the scheduler, which reorders what it can, keeps a write of CSR or IER where the program put it. A write of a
// read-only register (IFR, TSCH, PCE1, DNUM, EFR), a read of a write-only one (ISR, ICR, ECR) and the address of any
// are errors here; cl6x leaves the first two to its assembler. include\c\c6x.h declares the 29 registers of the C6740
// as TI's header of that name does - the intrinsics and their types are not in it. Nothing else of the compiler is
// touched: the examples at -O0, -O1 and -O2 print what 1.93's builds print.
//
// 1.95 in GRIDE (2026-12-07): [expr.cond]/3 for two lvalue arms of which one binds directly to a reference to the other's
// type (the user's test of cppparse as GRIDE's compiler, then "Yes, fix it"). 1.94 did it for a scalar arm and
// const alone: a class arm of less cv went to the prvalue path, which copies, so `const S &r = c ? s : cs;` bound a
// temporary that the end of the full-expression destroyed - cppparse 6.1.13 built by cpp11 wrote its symbols from
// freed storage (`X86Function fn(*this, any ? folded : f, stats)`, f a const IrFunction &) - and `c ? derived : base`
// was refused. Now the arm of less cv, volatile as well as const, or of a derived class converts to an lvalue of
// the other's type, and /4 makes the ?: that lvalue. And /3.3.1: of two classes one of which is a base of the other,
// only the derived converts, to the base, where the base's cv is at least its own - `c ? b : cd` for a B and a
// const D is refused, where 1.94 copied cd into a B through B's copy constructor (cl: C2446).
//
// 1.96 in GRIDE (2026-12-07): what Spectrum Digital's board support library for the C6747 EVM asked of it (the user's "Yes,
// fix them"). The asm declaration, [dcl.asm] - `asm(" SWBP 0");`, and TI's `__asm` and `__asm__` - which 1.95
// called not supported: its meaning is the implementation's, and here it is cl6x's, the text a line of the assembly
// where it stands, in a function or at namespace scope, for the C6747 alone (another target refuses it). A function
// holding one is written as at -O0 and is not inlined: no pass reads the line. And an integer constant cast to a
// pointer as a static object's initialiser - `{ (UART_REGS *)0x01C42000 }`, a device's registers by their address -
// which 1.95 refused as "not an integer constant expression": not a constant expression to [expr.const], but its
// value is known here, so the object is initialised statically, as [basic.start.init]/3 allows and as every compiler
// for a device does. The memory map the driver writes for its own link names .c6xabi.exidx and .c6xabi.extab, which
// lnk6x 1.6 says of when a command file leaves them out. Conformance set p196.
//
// 1.97 (2026-12-09): GRIDE's 1.94 to 1.96 (b314097) - TI's __cregister, ?: over two lvalue arms of different cv or
// class, the asm declaration and a constant pointer as a static initialiser - merged three-way with this tree's
// 1.95, no line in conflict. The base, GRIDE's 1.93, was rebuilt from c7021698 and fb195dff and checked against
// b314097 file by file. Both lines' 1.94 and 1.95 are kept, each said to be whose.
//
// 1.98 (2026-12-10): -g writes a reference as DW_TAG_reference_type or DW_TAG_rvalue_reference_type, a pointer's size
// over its referent - it had been a base type the referent's size, and past 255 bytes a .byte clang's assembler refuses
// (GNU as only warns). run.sh asks it of a 600-byte referent's .s as well as its object.
//
// 1.97 in GRIDE (2026-12-10): a file's suffix in any case (the user's "any such small/CAPS alternation ... taken care
// of"). A Windows name is the same file in either case, so LIB.C is C and is turned away as .c is (unless -xc++), and
// MAIN.OBJ, START.O, RTS.LIB and X.A are link inputs as their lower-case spellings are - where 1.96 compiled LIB.C as
// C++ (gcc's convention on a file system that tells .C from .c) and took MAIN.OBJ for a source.
//
// 1.99 (2026-12-11): this tree's line from its build with g++ and clang - its 1.91 to 1.93 and 1.98 above, made on
// GRIDE's 1.96 (b314097) - brought into GRIDE's 1.97 (the user: "find an improvement done in the light of a linux
// compilation. Could it be included in the main GRIDE project revision", and "the linux compilation exercise was done
// on an earlier version of C++Optimize"). Only what that line changed of 1.96 was taken: eleven sources as it has them
// (GRIDE had not changed them since 1.96) and this history; Driver.cpp, which it did not change, keeps GRIDE's 1.97.
// So: -g's reference types (DW_TAG_reference_type, a pointer's size); an inheriting constructor template named as cl
// and clang name it; no Tn <template-param-decl>, as g++ 11 and Apple clang write; a parameter's top-level volatile
// dropped from its type; a static reference's temporary without the extra '?'; a lambda body may shadow a capture;
// decltype(nullptr) a parameter's type; `auto main() -> int`; and what g++ and clang's -Wextra asked (<algorithm>
// where std::find is used, unsigned(...) beside 0u, defaulted members). The user took the build's fixes and what changes
// Itanium and DWARF output only, and asked Fable 5.2 of the rest, which changes Windows output or what is accepted:
// all six taken (cl, clang and cl6x 8.2.2 compared; conformance unchanged). Of the same day: a macro of the library's
// headers - NULL, offsetof - may be defined again by the program, with a warning, as cl6x, gcc and cl let it (the
// user: "two define's in cstddef or stddef.h, like NULL and below it that are not being accepted in some tms6747
// projects, due redefinitions"); two definitions of the program's own stay refused, [cpp.replace]/2. NULL stays 0,
// the library's, where a board's header says ((void *)0): this is C++, where that converts to no other pointer.
//
// 2.0 (2026-12-14): after 1.99 comes 2.0, not 1.100 (the user, 2026-12-14). Fable 5.2's review of everything since
// Setup 1.10.23 found 1.99's redefinition warning naming a program's header as the library's (`#define EOF (-2)` in a
// header before <stdio.h>), and NULL's quoting '((void *)0)' for a program's `0L` or `nullptr` and dropping it: the
// warning now says which of the two is the library's, NULL is kept 0 only against a program's (void *) spelling and
// the program's own text is quoted. And the C6747's built-in link map places `vectors`, as toolchain.json's does.
//
// 2.1 (2026-12-14): __inline and __inline__ are inline (the user's U-Boot SPI flash driver, `static __inline struct
// winbond_spi_flash *to_winbond_spi_flash(...)`, stopped with "this declaration has no type"), as TI's cl6x, GCC and cl
// take them; c90 1.15 takes the three in C.
//
// 2.2 (2026-12-15): Fable 5.2's review of cpp11, c90 and shalimar over their last five versions (the user's scheduled
// "review all the three compilers"). A C-style or functional cast from a base pointer or reference to a derived one,
// `(D *)pb`, `(D &)*pb`, `DP(pb)`, is static_cast's downcast ([expr.cast]/4) and walks back by the base's offset - it
// had left the base subobject's address unchanged, wrong code wherever the base is not the first (and every .c of a
// C++ project is read as C++, where this is C's only cast). A constructor template inherited through two
// using-declarations (`struct E : DCT { using DCT::DCT; }`, DCT's from CT) is found. cl's name for a function template
// whose parameter is `volatile T` or `const T` at a pointer T keeps the qualifier, R, Q or S, as cl writes it. And
// `int asm;` says asm cannot be a name, no longer that it is "not supported yet".
//
// 2.3 (2026-12-16): a macro defined again, differently, is a warning and the later definition is taken, as TI's
// compilers do it - cl6x 8.2.2 (CCS 7.4), 8.3.13 and 8.5.0 LTS, all three on this machine, say "incompatible
// redefinition of macro" and go on, and so does c90 - where 2.2 refused it ([cpp.replace]/2 permits either), so a
// CCS source that builds with TI's compilers stopped here. The user: "Yes, as TI".
//
// 2.4 (2026-12-16, the full-scale audit's wrong code, the user: "Yes, fix the four"): at -O2 on the C6747 a pointer
// stepped between two accesses (`*p = x; p++; *p ^= 1`) no longer leaves its address in a register nothing wrote -
// forwardMoves took the step `*D++(4)` for the end of D's value and moved it onto the copy's source - and a remade
// address (`&ar0[4]` in two blocks) is no longer taken from a register an address step had moved on (numberValues).
// 31 of the audit's first 160 random programs had loaded or stored at address 0 or one word off; of its 58 kept ones 57
// now give cl's output, the one left being its bit-field refusal (finding 8).
// And a name that is also a register's - `extern "C" int B3(int)`, `int a4;` - is written ||B3||, TI's escape (cl6x
// writes every C name so), where asm6x had read the register: B3(41) gave 41.
//
// 2.5 (2026-12-16, the full-scale audit's refusals, mending plan WP2.3): `arr->m` decays the array first (C7). A
// '?:' or comma whose arm is a bit-field is read arm by arm and written to the arm it names - `c ? s.a : s.b`,
// `(s.d, s.a) = 11`, `(c ? s.a : s.b)++`, `(s.a = 3) = 9` - and its address, or a non-const reference to it, is
// refused at its line; a message the code generator still gives is followed by the statement's file:line (C8).
// `typedef int F(int); F f1, f2;` declares two functions, in a block too (C13). `#define NAME=5` is a warning, NAME
// being `=5`, as TI's cl6x take it (C15 A). <stdbool.h>, <iso646.h>, <complex.h>, <tgmath.h> and <stdalign.h> exist
// (C16). `restrict`, `__restrict` and `__restrict__` after a '*' are read and ignored (C17). A lambda's body naming
// an automatic it did not capture is told so, not that the name was not declared (C21). And a direct call of an
// interrupt function is refused: the hardware enters it, and a call returned nowhere (C23).
// Corrected after Fable 5.2's review of the package (docs/reviews/mending-2026-12/WP2.3-fable-review.md), still 2.5:
// `restrict` stays a name where C++ lets a name stand - `int *restrict(int *p)`, `int f(int *restrict)`, `int
// *restrict(&v);`, which the first 2.5 refused and 2.4 compiled - and is the qualifier before the name, `*`, a
// cv-qualifier or `(*`, and in a type-id; a nested `?:` with a bit-field arm is assignable, `++(++(c ? s.a :
// s.b))` goes on, and sizeof of such a `?:` is refused as the field's is; a call of an interrupt function is
// refused also when it stands before the word or the pragma, and by the function it resolved to, so that N::tick
// beside an interrupt ::tick is an ordinary function (it had been built as an interrupt routine too); and a local
// named in sizeof or decltype inside a lambda is not told to be captured.
// 2.6 (2026-12-16, the mending plan's WP2.4, item C4 of the full-scale audit): a C-linkage name that is a word ml64
// reserves - `extern "C" int option(int)`, `str`, `code`, `frame`, `repeat` - is written in the MASM spelling and
// assembles, with ml64 and with GRIDE's masm: the reserved words are ml64's own 2312 (src/backend/MasmReservedWords.inc,
// shared with c90), not the 337 listed before. A listed word the file does not itself write is given up with
// OPTION NOKEYWORD - a listed word only, since ml64 may give up another word for one it does not know, `<push_back>`
// giving up PUSH - all of them after the file's other OPTION lines and every spelling of `option` on one last
// line; `section`, GRIDE's masm's word, the same; a word the file does write (IMAGEREL, `test`, `lock` where an atomic is, `_bss`
// beside zeroed data) is renamed where defined, with a warning when the name is external, and refused where
// imported. What a file writes is collected from its text, where a fixed list was asked before, so a file with no
// atomics imports `lock` as 2.5 did. The list of reserved words is made once, in a static's initialiser: files are
// compiled on threads. EXTRN is written EXTERN. Of the registers' names only xmm0-xmm15 are
// refused by name (question Q3: refused at first were all but the general and segment registers', `k1`, `ymm2`, `cr0`
// as well; the user decided on 2026-12-17 that those build). Conformance set q206. (Corrected the same day after
// Fable 5.2's review, docs\reviews\mending-2026-12\WP2.4-fable-review.md.)
// 2.7 (2026-12-18, the mending plan's WP2.5, items D6, D7 and D21 a of the full-scale audit), CodeView only: a
// procedure's DbgStart is after its parameters are stored, so a stop at a one-line function's line reads them; at
// -O1/-O2 a local the allocator keeps in a register is an S_LOCAL with an S_DEFRANGE_REGISTER for each stretch where
// the register holds it alone (the optimizer's placeRegisters), and no S_REGREL32 that read the slot it was never
// in; one the register does not hold alone, one in a funclet, and one whose frame store a pass took away is an
// S_LOCAL with no range - optimised away to a debugger; a function walked in place of a call in its file carries a
// compiler-generated S_LOCAL `$inlined`, for gride-dbg's breakpoint note; the catch variable is listed only in its
// handler's block inside the catch funclet. S_REGREL32 off rbx (a realigned frame) names rbx, 329 (331, rdx, before).
// -g still changes no instruction.
// 2.8 (2026-12-18, the mending plan's WP2.6, items D10 and D11 of the full-scale audit), the C6747's -g only: a
// loop's branch back has a .dwpsn of its own - the body's closing brace (a compound statement now knows where its
// `}` is), or the loop's line when the body is one statement - and so has a function's closing brace, as cl6x
// writes it, so a step over an `if` that was not taken no longer shows the `if` body's last line (D10); every object
// defined at namespace scope and every static data member is a DW_TAG_variable at its symbol, named as written
// (geo::depth), outside any subprogram, so sim6747 and vm6747 print and watch it (D11).
// 2.9 (2026-12-21): the speed round of C++Optimize b867b872 (2026-12-20), merged onto 2.8 from GRIDE1's source
// 4ba67ec, which stood on GRIDE's 2.8 as Setup 1.10.39 had it. x86-64: calls walked in place six deep, -O1 walking a
// tiny callee in place, fabs, sqrt, abs and labs as instructions, a small leaf reached through a table kept in one
// 64-byte line, temporaries in frame slots in functions with funclets. C6747: ABS, a noexcept callee that cannot throw
// walked in place, a load kept off the slot after a store, the first turns of a compare loop run before its window.
// The library: a string compared with a C string in one pass, vectors of plain bytes moved as bytes, a map's and a
// set's nodes taken in blocks. Mended with it: an ordinary function hides a namespace's template that is not
// reachable (`negate` beside std::negate); no program names std::nothrow, which TI's rts6740 does not define; a cpp11
// run from its tree finds the C and Windows headers.
// And found by the merge: with GRIDE's masm the code generator did not know it was inside a handler or a cleanup, so a
// call of five or more arguments there wrote the fifth over the frame pointer the handler had saved, and the program
// stopped (Masm.cpp, beginFunclet; conformance m29). And an element in braces inside a braced list - `vector<vector<int> >
// v = {{1, 2}, {3}}` - had its initializer_list constructor called without that constructor's default arguments, which
// were then whatever the registers held, and was never destroyed (ParserClass.cpp, buildInitializerList). A C library
// function called undeclared has its header named: memcpy <string.h>, std::memcpy <cstring> (CLibraryHeader.h).
// 2.10 (2026-12-22, the user: selected functions placed at an address of their own): TI's #pragma CODE_SECTION is
// honoured on the C6747, its C++ form CODE_SECTION("sect") before the function and its C form CODE_SECTION(f, "sect"):
// the function's code goes into that section, as TI's cl6x puts it, and its unwind entry into .c6xabi.exidx:<sect>,
// where it was ignored with a warning. A linker command file then places it: `.text:fast > 0xC1000000`. DATA_SECTION is
// still ignored and said; so is CODE_SECTION on Windows.
// 2.11 (2026-12-22, Fable 5.2, with c90 1.31): the C6747 scheduler and pipeliner (C6xSched.cpp, C6xPipe.cpp), which c90
// shares. A switch's short arms are predicated in place of its branches and the tests left go one a cycle; an `if`
// with no else is its statement under the test; a first block that ends in a branch to the epilogue returns before
// the frame is made; a call whose arguments take cycles is a branch with them in its delay slots; in a pipelined loop
// `*+base[i]` is a stepped pointer and a register that holds a symbol stands for it. And four faults the wider checks
// found on the way: a branch written as a packet named no label, so blocks were joined across a switch's labels; the
// pipeliner gave a predicate a register that cannot be one; forwardPairMoves could swap the halves of a register pair
// (in 2.10 as well); and a predicated write was taken for the end of a value (RTS6x's fma). And one the gate found once
// the two lanes of c90 1.31 were together: the pipeliner counted a register's copies from its writers' latencies, and
// a double's low word lands a cycle before that - a float stored from A4 as the next turn's sum reached A5:A4 was that
// sum's low word (C6xPipe.cpp; in 2.10 as well, where no schedule had met it). And a pair taken from the pipeliner's
// free list had its high half erased first and its low half by the place it had had: with the high half ahead of it
// the name after the low half went in its stead, and at the list's end cpp11 stopped (erasePair; in 2.10 as well).
// conformance m211/pipe/pp01, on Windows and the C6747.
// 2.12 (2026-12-23, from GRIDE1 at its c26dc5d, where they were made on 2.10; merged over 2.11 by Fable 5.2): #pragma
// CODE_SECTION("sect") is the function the next declaration names, as TI's cl6x reads it - a prototype's wherever its
// body is, a member's declared in its class, every specialization of a template - and never a lambda or a local class
// inside it; it was the next function defined, and inside a class an error. A function's first section stands and a
// second is said; a pragma inside a function, or before what declares no function, is said and places nothing (cl6x
// refuses the first in C++, and the C form CODE_SECTION(f, "sect") there, which cpp11 still takes). A diagnostic shows
// the pragma as it was written. tests\code-section, a check of the gate; its placements are cl6x 8.2.2's, 8.3.13's and
// 8.5.0's, which add the function's own name to the section of a template's or an inline member's code. On the C6747
// at -O1 and above the register save area is sized again once the body is written: a push kept in a callee-saved
// register the plan had not counted put one more pair than the frame had room for over the end of the locals
// (m210/codegen/cg02; in 2.11 as well). A member template's specialization is a candidate for the call that deduced it
// and no other ([temp.over]/1): string(3u, 4u) made string(1 + k % 5, 'k') ambiguous, and a call slot built from an
// rvalue took the constructor an earlier call had deduced for an lvalue, and copied (m210/overload/an01; in 2.11 as
// well). And the scheduler does not give a value's first register another name past a branch whose target reads it:
// `a && b && a` returned the first test's result from its first exit (m210/codegen/cg01 and c90's audit\tested_again.c;
// wrong in 2.10 and c90 1.30, not met by 2.11's schedules, where the guard costs basic_streambuf's xsgetn and xsputn
// one instruction each). kernels.c and library.cpp are compiled to the code 2.11 wrote, on both targets.
// 2.13 (2026-12-23): two compile-time losses, the code written the same (3,880 conformance, kernel and c90 pairs and
// 2,464 at -O1 compared byte for byte, none different). The C6747 scheduler found the stretch between two labels, and
// read it for its free registers, once for every straight run in it: a switch of 16,384 labels, one stretch of 49,000
// lines, was 98 % of a 195-second compile at -O2, now 4.4 seconds (C6xSched.cpp, renameTemporaries; c90 shares it).
// And folding offsets asked again for the effects of all the rest of a block after every fold: a constructor of 6,144
// member initialisers was 6.9 seconds on Windows at -O2, now 0.7 (OptMemory.cpp, foldOffsets). Held by the gate's
// compile-time check since this version.
// 2.14 (2026-12-25, in GRIDE1): refusals and wrong answers of the front end, each with its cases in conformance
// m214, clang's answers. An enumeration with no name is a type of its own ([dcl.enum]/1): it was int, which an int
// passed for, and functions over a typedef's have new names - _Z1f6Colour, ?f@@YAHW4Colour@@@Z - so code that shares
// them is compiled again. A conversion function template that does not substitute is left out and the others tried.
// Braced lists are read in a function template's signature. A program's own move, hash or swap is called, not std's
// template of the name, and a namespace's own function before an outer template; one defined after another namespace's
// specialization was used is a function of its own; and a class made in a trailing return type leaves the function's
// default arguments alone, where a std::vector and more parameters were refused. The code of the other cases and of
// the examples is as 2.13 wrote it, but for unnamed enumerations in five cases and three example files.
#define CXX1_VERSION      "2.14"
#define CXX1_SEAL_DATE    "22-12-2026"
#define CXX1_SEAL_FILE    "cxx1-2.9.dat"

// The line every run prints first; what it claims is docs/EXCLUSIONS.md's to measure (review of 2026-10-08).
#define CXX1_BANNER "©2026 G. R. Akhtar - C++03 with C++11 extensions"

// What --version answers, in the one shape every program of the toolchain uses (2026-11-12), so that an IDE's About
// reads them all alike: `name x.y - what it is`, then the copyright on a line of its own. cpp11's seal and build
// time follow on theirs.
#define CXX1_WHAT  "C++03 with C++11 extensions"
#define CXX1_OWNER "\xC2\xA9" "2026 G. R. Akhtar"

#endif
