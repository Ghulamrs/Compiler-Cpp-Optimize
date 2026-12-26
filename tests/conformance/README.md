# cpp11's conformance suite

The measuring instrument for the road to strict ISO/IEC 14882:2011 (Phase 0 of the plan in
`cpp11-1.30-verification.md`, Fable 5.1, 2026-10-28). Every case was judged valid or ill-formed by
clang++ 22.1 `-std=c++11 -pedantic-errors` on cpp11's own headers; every valid case was built and run by cl
14.52 (`/EHsc /O2 /MT /permissive-`), and its output is the expectation.

| Folder | Cases | What |
|---|---|---|
| `pos\r125`, `neg\r125` | 231 + 79 | the 1.25 review's programs (Fable 5.1, 2026-10-21), by area |
| `pos\p130`, `neg\p130` | 68 + 2 | one probe per rule the 1.30 status still listed open (Opus 5.5, 2026-10-28) |
| `pos\f130`, `neg\f130` | 328 + 504 | the 1.30 verification, clause by clause, and its isolating reproducers (Fable 5.1, 2026-10-28) |
| `pos\p131`, `neg\p131` | 24 + 13 | the shapes the 1.31 and 1.32 fixes met beside the reproducers, W13 among them (Opus 5.5, 2026-10-28) |
| `pos\p133`, `neg\p133` | 4 + 21 | 1.33's: template parameters of pointer, reference and member type, pointers to const member functions (Opus 5.5, 2026-10-29) |
| `pos\v134`, `neg\v134` | 7 + 14 | 1.34's: `volatile` in the type system, reference members and references to arrays, default arguments over declarations, using-declarations' overload sets, the surrogate call (Opus 5.5, 2026-10-29) |
| `pos\w6`, `neg\w6` | 47 + 6 | Phase 6 on x86_64-windows: `eh`, the exception shapes - handlers inside handlers and their exits, rethrow, function-try-blocks, a pointer caught by reference, `dynamic_cast<T&>`; `mi`, two or more polymorphic bases - tables, adjustors, RTTI; `vb`, virtual bases with virtual functions; `vd`, the same with the vtordisp cl puts in front of them; `tl`, `thread_local`; `nx`, a `noexcept` violation; `ux`, `throw(T...)` lists, which cl ignores; `vo`, arrays of volatile in a signature (Opus 5.5, 2026-10-29) |
| `pos\p3pp`, `neg\p3pp` | 13 + 30 | Phase 3's: the preprocessor as translation phases 1-4 - pp-tokens, hide sets, `#if` on intmax_t, the directives' own rules (Opus 5.5, 2026-10-29) |
| `pos\l7a` | 49 | Phase 7a's library behaviour: `abs` in its argument's type, `substr` past the end, the manipulators on either stream, an overflowing `>>`, the streams' state and sentry, unformatted input and positions, <string>'s C++11 members; <algorithm>, <numeric> and <limits>; <memory>, <utility> and <exception>; `get<I>`, `result_of` and pair's converting assignments (Opus 5.5, 2026-10-29 and 30) |
| `pos\k134`, `neg\k134` | 2 + 2 | 1.34's language linkage: C++ overloads beside a function with C linkage, C's `abs(int)` beside its overloads; a second C one, C++ linkage changed to C (Opus 5.5, 2026-10-29) |
| `pos\p135`, `neg\p135` | 7 + 6 | 1.35's: constexpr function templates in constants, `noexcept(e)` on a template, `new T[n]{...}` and an element that throws, `new auto(e)`, `new T[n][m]`, conversion function templates, `extern "C++"` inside `extern "C"` (Opus 5.5, 2026-10-29) |
| `pos\p136`, `neg\p136` | 5 + 6 | 1.36's: explicit specializations of a class template's member function and static data member, of a deleted function template; friend templates, member alias templates; the placement `operator delete` a throwing constructor reaches, `::new` and `::delete` (Opus 5.5, 2026-10-29) |
| `pos\p137`, `neg\p137` | 1 + 3 | 1.37's: a braced argument among overloads that take different types - an initializer_list first, then the elements' conversions; an ambiguous one, a narrowing one, one no overload takes (Opus 5.5, 2026-10-29) |
| `pos\p138`, `neg\p138` | 5 + 4 | 1.38's: C functions declared in namespaces, names qualified by the global namespace, constexpr conversion functions in constant expressions and in either order with `explicit`, overloaded names in braces (Opus 5.5, 2026-10-29) |
| `pos\p139`, `neg\p139` | 3 + 1 | 1.39's: an initializer_list of class objects made inside an expression - its elements built in place and destroyed at the end of the full expression, one that throws, std::string elements; an explicit constructor (Opus 5.5, 2026-10-29) |
| `pos\p140` | 1 | 1.40's: a file that writes `volatile` compiled at -O2, its volatile accesses kept and the rest optimised (Opus 5.5, 2026-10-29) |
| `pos\p141`, `neg\p141` | 1 + 1 | 1.41's: explicit specializations of a member template for one specialization of its class, and the member template defined anew; one that matches none (Opus 5.5, 2026-10-29) |
| `pos\p142`, `neg\p142` | 1 + 2 | 1.42's: deduction from a braced list - initializer_list<T> from its elements, `T (&&)[N]` and `const T (&)[N]` (CWG 1591); a plain parameter, elements of two types (Opus 5.5, 2026-10-29) |
| `pos\p143`, `neg\p143` | 5 + 6 | 1.43's: the type-trait built-ins - the kinds of class, layout and triviality, constructible, assignable, convertible and destructible, in class templates and with packs, `__underlying_type`; an incomplete operand, a non-enumeration, the wrong number of types (Opus 5.5, 2026-10-30) |
| `pos\p144`, `neg\p144` | 2 + 4 | 1.43's: names bound where a template is written ([temp.res]/10) and a base that depends on a parameter left out of unqualified lookup ([temp.dep]/3); a member of such a base named bare, a name declared after the template, a dependent call ADL cannot reach. clang judged them with `-fno-delayed-template-parsing -fno-ms-compatibility` (Opus 5.5, 2026-10-30) |
| `pos\p145`, `neg\p145` | 4 + 3 | 1.44's: expressions over the parameters in a function template's signature - a `sizeof(T)` bound, a qualified call, `std::declval<T>()` - partly explicit template arguments, explicit instantiation, a string literal bound to a reference to an array; an explicit instantiation of no template and of no declaration, a written argument the call contradicts (Opus 5.5, 2026-10-30) |
| `pos\p146`, `neg\p146` | 2 + 1 | 1.45's: member templates defined outside their class, of a class and of a class template, and the sizeof idiom's declared-only ones; partial specializations on an array's bound, a function type, a pack of parameters, a member pointer, and a std::function-shaped `Fn<R(A...)>`; an out-of-line member template the class does not declare (Opus 5.5, 2026-10-30) |
| `pos\p147`, `neg\p147` | 9 + 8 | 1.46's: member class templates - allocator::rebind, of a class, of a class in a namespace and of a class template, named bare, qualified, after 'template' and through a base - and member alias templates of a class template; member classes of a specialization declared and defined only where needed, one replaced by an explicit specialization; access, [temp.names]/4, [temp.mem]/2 and [temp.expl.spec] refused (Opus 5.5, 2026-10-30) |
| `pos\p148`, `neg\p148` | 10 + 8 | 1.47's: packs expanded in base lists and mem-initializer lists, lambda captures, alignas, a call in a trailing return type and a template's fixed parameters; a function type's trailing pack deduced; `Tup<H, T...>` and two packs in a partial specialization; member templates of a variadic class template; function templates named without a call; static auto members; unexpanded packs, capture and alignas misuse refused (Opus 5.5, 2026-11-02) |
| `pos\p149`, `neg\p149` | 12 + 7 | 1.48's: the library's wrong code - placement new that throws, assignment through an empty base, string literals through forwarding references, a template in another namespace against the named non-template - with ADL through bases and template arguments, nothrow traits of implicit members, failed deduction in a namespace, explicit specialization through an inline namespace, cv in partial specialization matching, enable_if as a non-type parameter, unnamed classes as template arguments, aggregate members from objects (Opus 5.5, 2026-11-02) |
| `pos\p150`, `neg\p150` | 11 + 15 | 1.49's: templates never instantiated - their own errors said, their dependent ones not - in function templates, member templates and class templates; the library's compiler items: partly written arguments, explicit and converting constructor templates, unchosen candidates' bodies, ::operator new by name, operator templates only where lookup reaches them, initializer-list constructors with defaults, braced assignments, emplace and make_shared (Opus 5.5, 2026-11-02) |
| `pos\p151`, `neg\p151` | 15 + 7 | 1.50's: <functional>, <tuple>, <iterator> and <string>'s iterator ranges; deduction from pointers to member functions, assignment to class prvalues and through a const operator=, specializations only where their use deduced them, copy-initialisation's converting constructors, bindings kept across a failed candidate, parameter pack names, a partial specialization's parameter written twice, pointers to members through template-ids, member templates ranked and probed, member types in member template signatures; class-to-scalar casts with no conversion function refused (Opus 5.5, 2026-11-02) |
| `pos\p152`, `neg\p152` | 38 + 3 | 1.51's: Phase 7b's containers - deque, list, forward_list, stack, queue, unordered_map/set, bitset, vector<bool> - allocator-aware vector and basic_string<charT, traits, Allocator>, tuple's uses-allocator constructors, pair's piecewise constructor; and the compiler items they met: packs in scalar new, non-deduced parameters converting, member templates recursing, base rvalue references, member templates' namespaces and partial ordering, ADL through specializations, void(), reference returns past temporaries, trait trials leaving no state (Opus 5.5, 2026-11-03) |
| `pos\p153`, `neg\p153` | 7 + 1 | 1.52's: Phase 7b's node containers taking their storage from the allocator (list, forward_list, deque, the unordered containers), map and set emplacing in place, map::operator[] building its element piecewise, make_pair unwrapping reference_wrapper; and the compiler items they met: template template parameters passed on and matched with packs, a template's own parameters hiding a template of their name, member defaults read in their class, trait trials leaving functions used, packs lost across a nested inline body (Opus 5.5, 2026-11-03) |
| `pos\p154`, `neg\p154` | 17 + 6 | 1.53's: Phase 7c part 1 - <ratio>, <chrono>, <system_error> and ios_base::failure, <cerrno>, <typeindex>, <cmath>'s overloads, <complex>, <valarray>, <random> (the standard's engine values); and the compiler items they met: member value-initialisation with default arguments (wrong code), block-scoped typedefs, short-circuit constants, constexpr bodies with typedefs, defaults with `<` and a split `>>`, decltype as a nested name, bound parameters in member template signatures (Opus 5.5, 2026-11-03) |
| `pos\p155`, `neg\p155` | 4 + 4 | 1.54's: Phase 7e - <atomic>, <mutex>, <condition_variable>, <thread>, <future> - and Phase 7d's freestanding tms6747; the implicit object parameter ranked by its qualifiers (Opus 5.5, 2026-11-03) |
| `pos\p156`, `neg\p156` | 15 + 5 | 1.55's: the iostreams as templates over basic_streambuf, wide streams, manipulator templates; typedefs of specializations declared early, defaults from earlier declarations, written template arguments matched exactly, a base of a virtual base from a derived class (Opus 5.5, 2026-11-03) |
| `pos\p157`, `neg\p157` | 3 + 1 | 1.56's: <strstream>; a body made in the middle of another function keeps its entry flags in its own frame - wrong code with a std::function made in a variadic template (Opus 5.5, 2026-11-03) |
| `pos\p158`, `neg\p158` | 8 + 3 | 1.57's: <locale> and <codecvt> - facets, numbers through num_put and num_get, conversions; operator member templates outside their class, protected base destructors, defaults in their namespace, same-typed conditionals, wide-literal escapes (Opus 5.5, 2026-11-03) |
| `pos\p159`, `neg\p159` | 6 + 2 | 1.58's: <regex> in its six grammars, replace, iterators, errors and traits; qualified names and function-template defaults kept to their namespaces (Opus 5.5, 2026-11-04) |
| `pos\p160`, `neg\p160` | 16 + 6 | 1.59's: destructors that throw and the implicit specification, terminate in noexcept, noexcept of a pointer, throw of a prvalue; member pointers to bool and the boolean conversion's rank, friend T, function-type parameters, decltype of a function, temporaries as statements, lists of lists, overloaded function arguments, packs of template templates, inherited constructor templates (Opus 5.5, 2026-11-04) |
| `pos\p161`, `neg\p161` | 15 + 5 | 1.60's: what a throwing destructor leaves, return in a destructor, initialisers under a throw, noexcept on friends, members and parameters, friends of a namespace's templates, member typedefs and private bases as qualifiers, traits and tag dispatch asking for no bodies, closures through templates, <scoped_allocator> (Opus 5.5, 2026-11-04) |
| `pos\p162`, `neg\p162` | 6 + 5 | 1.61's: templates of one name in several namespaces, a program's template beside the library's, using-declarations of class templates, function templates of one name, template names out of reach, ambiguous or qualified through the wrong namespace (Opus 5.5, 2026-11-04) |
| `pos\p163`, `neg\p163` | 3 + 1 | 1.62's: a class abstract through a later base, the bitmasks of ios_base through every stream, a null pointer under typeid and what noexcept says of it (Opus 5.5, 2026-11-05) |
| `pos\p164` | 3 + 0 | 1.62's: the three C6000 -O2 miscompiles - a constant condition left by a break, a value made on the way out of a byte loop, an address past a load into its base (Opus 5.5, 2026-11-05) |
| `pos\p165` | 5 + 0 | 1.62's: atomic_flag set, cleared and a spin lock, typeid of a pointer to member, delegation under virtual bases, empty declarations (Opus 5.5, 2026-11-05) |
| `pos\p166` | 3 + 0 | 1.62's: a pointer handler catching a thrown nullptr, every kind of pointer thrown, classes through `...` and va_arg (Opus 5.5, 2026-11-05) |
| `pos\p167` | 2 + 0 | 1.65's: a function declared with a default argument and defined without one, after a function that used std::string (cppparse's PathUtil.cpp, refused by 1.63 and 1.64); the examples' cpp-table in one file, whose C6000 -O2 schedule landed a load and a double's low word in one register in one cycle - run on the C6747 too, by RTS6x's `tests\c6747.ps1` (Fable 5.2, 2026-11-11) |
| `pos\p168`, `neg\p168` | 1 + 3 | 1.67's: `const` and `volatile` after a type's name - a class, a typedef, a qualified name, a template parameter - in every place a declaration may write them (refused by 1.66 and every release before); `const` or `volatile` written twice among one declaration's specifiers, refused (Opus 5.5, 2026-11-13) |
| `pos\p169` | 3 + 0 | 1.68's, from the suite's first whole run on the C6747: the difference of two pointers is `std::ptrdiff_t` to `decltype`, overload resolution and deduction; the `type_info` of a class that only a `throw(T...)` list names; `__STDCPP_THREADS__` defined as 1 where threads run and not where one does (Fable 5.2, 2026-11-13) |
| `pos\p170` | 2 + 0 | 1.69's: the locals of a handler an exception leaves - in blocks three deep, in a `try` of the handler whose own handler throws or that catches nothing, in a loop - destroyed innermost first (the Itanium targets and the C6000 left some standing); a handler's by-value parameter left by the handler's end, a return, a throw and `throw;` (x86_64-windows left it standing on the last two) (Fable 5.2, 2026-11-18) |
| `pos\p171` | 1 + 0 | RTS6x 1.6's, no change of the compiler: an `exception_ptr` keeps its exception in being past the handler and until the last pointer goes, also when that is inside a handler of it; `rethrow_exception` three times from one pointer, and two and three deep while the exception is being handled; `throw;` of an exception thrown from its pointer; pointers copied, swapped and assigned to themselves; `uncaught_exception` on the way and in the handler; the dynamic type kept; a second exception handled meanwhile. Written so that a runtime that copies the exception (Microsoft's) and one that does not (RTS6x) print the same (Fable 5.2, 2026-11-18) |
| `pos\cls5`, `neg\cls5` | by batch | Phase 5's: classes, initialisation and statements - `b1` statement attributes, block-scope using-declarations and namespace aliases, postfix `++` on bit-fields, `[=, &b]`, braced default arguments, `: m{...}` and member initialisers for arrays and classes; `b2` using-declarations in a class, deleted destructors and virtuals, `= default` outside the class, `operator&&`/`\|\|`/`,`/`->*`; `b3` union member functions and members with special members of their own, static member arrays of classes, friend member functions of another class, loop conditions declaring an object, a braced list bound to a reference; `b4` the diagnostics: `main`, `sizeof`/`typeid`/arrays/references, `throw`/`catch` operands, overriders' exception specifications, operator and conversion declarations, default arguments, bases, `alignas`, linkage and redeclaration; `b5` access - the protected rule, destructors, `operator delete`, an elided copy - and constant expressions - overflow, shifts, constexpr references and constructors, a narrowing member initialiser; `b6` template declarations - parameter lists over redeclarations, defaults, partial specializations, names; `b7` a range-for over a member of a temporary; `b8` access to a class's typedefs and aliases; `b9` to its enumerators; `b10` functions only a friend declaration declares; `b11` literal types in constexpr signatures; `b12` a constructor against a conversion function; `b13` constant expressions over arrays, string literals, addresses and pointer members; `b14` static initializer_lists and class temporaries bound to static references; `b15` delegating constructors with a virtual base (Opus 5.5, 2026-11-02) |
| `pos\q200` | 39 | Phase 8's Annex B: one program at each of its quantities - 256 nested blocks, statements, parentheses, declarators, conditional inclusions and includes, 1024-character identifiers, 256 parameters and arguments of a function and of a macro, a 65,536-character line and string, a 262,144-byte object, 16,384 case labels, data members and overriders, 4,096 enumerators, members, friends and access declarations, 1,024 direct bases, virtual bases, static members and template arguments, 6,144 member initialisers, 256 nested classes and scope qualifications, 1,024 nested linkage specifications, 512 recursive constexpr calls, 1,048,576 constant full-expressions, 1,024 nested instantiations, 256 handlers and 256 types in a throw list, 10 placeholders, 32 atexit and at_quick_exit functions, 65,536 external names and macros. Six that cl's own limits refuse are `own`; clang judged with its depth switches raised, and could not finish two (Fable 5.1, 2026-11-04) |
| `pos\a1216`, `neg\a1216` | 9 + 3 | the full-scale audit of 2026-12-16 (Fable 5.2): its reproducers for cpp11 - C1's pointer stepped between two accesses (`H.c`, the C6747 at -O2), C2's 64-bit subscript (c90's fault; cpp11's guard), C3's register names with C linkage - which pass since cpp11 2.4 and asm6x 1.9; and, **known failing** until the package named in their note, C4's assembler words with C linkage (x86_64-windows only, WP2.4), C7 `arr->member`, C8 bit-field arms of `?:` and `,`, C13 `F f1, f2;`, C16's C headers, C17 `__restrict`, C15 fault A `#define NAME=5` (to be warned, check `warn`) and C23 a call of an `interrupt` function (all WP2.3). C21's lambda is refused as it should be; its words are `diagnostics\dg10`'s, known failing there too. Their baseline verdicts are today's, so the package that mends one sees it as fixed and freezes it (Fable 5.2 and Opus 5.5, 2026-12-16) |
| `pos\q206`, `neg\q206` | 3 + 2 | cpp11 2.6's (the mending plan's WP2.4, item C4): C-linkage functions and objects named by words the assembler reserves - `option`, `str`, `code`, `frame`, `imagerel` - built with GRIDE's masm; after the review of WP2.4, words the first list of them had missed (`jnz`, `setz`, `fwait`), `_bss`, `section`, `option` in two spellings, and `lock` in a file with no atomics (an02); and the names `xmm0`-`xmm15` refused, on Windows only: the C6747's assembler takes them, so `baseline-c6747.tsv` has the neg cases "accepted" (an01 with `xmm0` first, an02 with `xmm15` alone, the upper edge); every other register's name (`k1`, `ymm2`, `cr0`) builds (an03, after the user's answer to question Q3). What needs several files - the threads of one run, a name defined in one file and called from another - is `tests\masm-words\run-files.ps1` |
| `pos\m29` | 3 + 0 | cpp11 2.9's, found by the merge of GRIDE1's speed round: calls of five and more arguments in a handler and in a cleanup, on Windows (the shipped 2.8 stopped on them); an ordinary function beside a library template of its name; an element in braces inside a braced list, built with its constructor's default arguments and destroyed with the list (the shipped 2.8 passed none) (Opus 5.5, 2026-12-21) |
| `pos\m214`, `neg\m214` | 10 + 11 | after cpp11 2.13, its expectations clang's (`clang++ -std=c++11 -pedantic-errors`): `enum`, enumerations with no name - each a type of its own ([dcl.enum]/1), named for linkage by a typedef ([dcl.typedef]/9), told apart by overloads and templates, with their constants, promotions and conversions as before; an integer or another enumeration given for one, refused. Up to 2.13 each was int; `traits`, what <type_traits> says of every kind of enumeration, by every route; `convtmpl`, conversion function templates whose default template argument or parameter type does not substitute - dropped, the others tried ([temp.deduct]/8), in a condition too; none left, and two left, refused; `sigbrace`, braced lists and `T{...}` in an expression over a template's parameters in a signature, named as clang names them (`il...E`, `tl...E`); a list that fits nothing, refused; `hiding`, a call of the program's own function, or a namespace's, where another namespace or an outer one has a template of the name ([basic.lookup.unqual]); `trailing`, a trailing return type that makes a class template's specialization; `loops`, an object as a for's condition (Fable 5.2, 2026-12-25) |
| `library` | 1781 names | the census: one translation unit per name of the C++11 synopsis of each header cpp11 ships |

`cases.tsv` lists every case: `kind` pos or neg; `check` is `output` (the output and exit code must be cl's),
`run` (the exit code only - the output is unspecified, `note` says why) or `own` (cl is the one that is wrong,
`note` says how; cpp11's conforming output is the expectation). A program the oracles found unspecified, or one
whose probe was wrong, is not in the suite at all; neither is an ill-formed program that needs no diagnostic.

`baseline.tsv` is the verdict of every case at `-O0` and `-O2` for the release it was frozen at; it is 1.63's
for the 1,982 cases the suite held then, which 1.64 and 1.65 pass the same, with p167's two frozen at 1.65
(2026-11-11: 1,095 of 1,095 valid programs pass at -O0 and at -O2, 889 of 889 ill-formed ones are refused)
and p168's four at 1.67 (2026-11-13: 1,096 of 1,096 valid programs pass at -O0 and at -O2, 892 of 892
ill-formed ones are refused, none regressed; the library census, which needs Python, was not run)
and p169's three at 1.68 (2026-11-13: 1,099 of 1,099 and 892 of 892, none regressed)
and p170's two at 1.69 (2026-11-18: 1,101 of 1,101 and 892 of 892, none regressed)
and p171's one at 1.71 (2026-11-18, with RTS6x 1.6: it passes at both levels, on Microsoft's CRT and on GRIDE's
runtime; 1,102 valid programs now, the other 1,101 not run again - the compiler is 1.71's). The whole suite at
1.72, which changes the C6000's code alone (2026-11-18): 1,102 of 1,102 and 892 of 892, none regressed.
And p173's one at 1.73, whose change is `<tuple>`'s alone (2026-11-19: a map keyed by a pair, indexed with an
rvalue key, which the cppparse example at cpp's 5f463e2 does and 1.72 refused): 1,103 of 1,103 and 892 of 892,
none regressed.
And p174's two at 1.74 (2026-11-19: a member value-initialised after a member whose constructor template is
first instantiated there, and an explicit destructor call that names its class with template arguments):
1,105 of 1,105 and 892 of 892, none regressed.
And p175's seven at 1.75 (2026-11-19: <atomic> lock-free, and what three sweeps beside cl found - each trait of
<type_traits> asked of forty-eight kinds of type, the relations and transformations, tuples, pairs and function
objects in use; the cases are those programs): 1,112 of 1,112 and 892 of 892, none regressed.
And p176's ten at 1.76 (2026-11-19: a second round of sweeps beside cl - the sequence containers, the associative
and unordered ones, the algorithms, strings and streams, smart pointers with <chrono>, <random> and <regex>,
threads and futures; a move-only element sorted; a member template that hides a global; the wide streams, made
where they are named; a handler late in a function of 64 KB): 1,122 of 1,122 and 892 of 892, none regressed.
And p177's nine at 1.77 (2026-11-20: the gaps 1.76 left and what a probe of `noexcept` beside cl showed - a call
through a static data member that is a pointer to function; `delete` of a cast and `dynamic_cast` to the own class;
what the `noexcept` operator counts; the two assignments written `= default`; a cast to the own class, which is a
copy; argument-dependent lookup past a nearer name and to a function declared after the template; an
exception-specification that names the parameters, and a member template's; what the library says is noexcept):
1,131 of 1,131 and 892 of 892, none regressed.
And p178's three at 1.78 (2026-11-20: the copies [class.copy]/31 lets an implementation leave out - a temporary
is the object it initialises, with the constructors, copies, moves and destructors counted; the same outside the
frame: at namespace scope, a static local, an element, a member, a new-expression; and an object built from a
temporary at namespace scope, which was read as a function's declaration): 1,134 of 1,134 at `-O0` and 892 of 892;
at `-O2` 1,133 ran and passed, and one - q200's `b34_placeholders_10`, `std::bind` with ten placeholders, whose
code is 15 % shorter for the copies left out - was not started: on the machine the gate ran on, its security
software took the program away as it was linked with Microsoft's CRT. The same program passes at `-O2` linked
with GRIDE's runtime and on the C6747, and at `-O0` and `-O1` with Microsoft's. Its baseline stays "pass".
And p179's five and three at 1.79 (2026-11-20: three sweeps of the language beside cl - lambdas, classes, templates
with the rest of C++11 - and three gaps 1.77 had listed: a reference initialised in parentheses; a reference to a
pointer bound to an array, `std::tuple<int, const char *> t(1, "s")`; `noexcept` on variadic templates and on
lambdas; member pointers and functions returning them, declared inside their class; a template template
parameter deduced from a template that lists its parameters; and, ill-formed, three copies of a class whose
written move assignment deletes its copy constructor): 1,139 of 1,139 at `-O0` and 895 of 895; at `-O2` 1,138 ran and passed and the same one as at 1.78, q200's `b34_placeholders_10`, was again not started - the machine's security software takes the program away as linked with Microsoft's CRT.
And p180's twelve and six at 1.80 (2026-11-20: four sweeps beside cl and clang - expressions, conversions and
overload resolution; declarations and initialisation; exceptions and lifetimes; the library - and the three gaps
1.79 had listed: an operator in parentheses inside a template-argument list; an assignment assigned to again;
the built-in operators on a class that converts; a function through its pointer and the types that name one;
an enumeration whose underlying type is fixed; a cast from another class; a reference from a braced list; nested
lists choosing their constructors; a string position written as 0; a new-array's listed elements; a member's
`noexcept` read with its class complete; the built-in operator beside a class's own; and, ill-formed, the
ambiguities of `c + 3` and of a constructor beside a conversion function, and C++11's two attributes on a
class and an enumeration): 1,151 of 1,151 at `-O0` and 901 of 901; at `-O2` 1,150 ran and passed and the same one as at 1.78 and 1.79, q200's `b34_placeholders_10`, was again not started - the machine's security software takes the program away as linked with Microsoft's CRT.
And p181's ten at 1.81 (2026-11-24: the wrong code the user trial of Setup 1.10.5 found - a class returned by
value built in the callee's frame and moved by its bytes, and the named return value built in the caller's object;
a virtual call's class result; a member of a returned temporary; a temporary in an arm of `?:`; the temporaries of a
member's default construction left to the next function; deduction from a pointer variable to a base; an
enumeration inside a function type; and two that left code out, an explicit instantiation and a constexpr function
in two units, cases of two units whose second is `<case>.part.cpp`): 1,161 of 1,161 at `-O0` and 901 of 901; at `-O2` 1,160 ran and passed and the same one as at 1.78 to 1.80, q200's `b34_placeholders_10`, was again not started - the machine's security software takes the program away as linked with Microsoft's CRT.
And p182's seven at 1.82 (2026-11-25: the 29 shapes of valid C++11 the user trial of Setup 1.10.5 found refused,
and its crash - a friend's body in its class, a friend function template defined there, `std::swap` of an unnamed
union, lambdas over const captures, member templates and packs, member templates found before a namespace's,
lookup across namespaces, templates named and deduced, constexpr, and a defaulted copy assignment beside a
written move): 1,168 of 1,168 at `-O0` and 901 of 901; at `-O2` 1,167 ran and passed and the same one as at 1.78 to 1.81, q200's `b34_placeholders_10`, was again not started - the machine's security software takes the program away as linked with Microsoft's CRT.
And p183's four at 1.83 (2026-11-25: the faults of the library the user trial of Setup 1.10.5 found - std's
traits named bare, the C6747's `trunc` macro in front of `ios_base::trunc`, the C6747's subnormals - and the
float classification its case found, one of them ill-formed): 1,171 of 1,171 at `-O0` and 902 of 902; at `-O2` 1,170 ran and passed and the same one as at 1.78 to 1.82, q200's `b34_placeholders_10`, was again not started - the machine's security software takes the program away as linked with Microsoft's CRT.
And p184's five at 1.84 (2026-11-30: the wrong code the electrical engineer's trial of 1.83 found on the C6747 at
`-O2` - a store and a load of the same array two to four turns apart, pipelined out of order - and the three
shapes the user trial of Setup 1.10.5 had left: a `?:` of class values in a constant expression, a using-directive
naming a nested namespace, a member typedef over a class still incomplete; one of them ill-formed): 1,175 of 1,175
at `-O0` and 903 of 903; at `-O2` 1,174 passed and q200's `b34_placeholders_10` did not, the one case the machine's
security software takes away at 1.78 to 1.83 too. On the C6747, 1,119 of 1,175 pass at both levels and 902 of 903
are refused, nothing regressed; pr01 differs at `-O2` with cpp11 1.83.
And p185's two at 1.85 (2026-11-30: TI's macros defined where the C6747's own are, and a quotient below the least
normal value as the target's arithmetic has it - RTS6x 1.8's division flushes on the C6747 as its multiplication
does): 1,177 of 1,177 at `-O0` and 903 of 903; at `-O2` 1,176 passed and q200's `b34_placeholders_10` did not, as at
1.78 to 1.84. On the C6747, 1,121 of 1,177 pass at both levels and 902 of 903 are refused, nothing regressed; RTS6x's
own `tests\c6747.ps1`, 32 of 32.
And p186's five at 1.85, no change of the compiler (2026-11-30: the loops a C6000 pipeliner overlaps, as the
electrical engineer's trial of 1.83 asked - "the suite did not catch a fault that eight lines of loop show"): lp00 is
the trial's own sweep, 100 recurrences at 15 trip counts; lp01 to lp04 run every loop at each length from 0 to 40,
taken from a volatile - recurrences through one pointer at constant distances 1 to 8 over nine types, in-place
filters over 1 to 4 interleaved channels checked against the same filter written a sample at a time, reductions,
strides, a prefix sum and nested loops, and two pointers into one array at offsets from -4 to 4. cl's /O2 and /Od
print the same, and the sweep's output is the trial's clang output. With cpp11 1.83 lp00, lp01 and lp02 differ at
`-O2` on the C6747 and pass at `-O0` and `-O1`; with 1.85 the five pass on Windows at `-O0` and `-O2` and on the
C6747 at all three levels. The C6747's gate takes `-O1` from here on: the whole suite at `-O1` gives every case the
verdict it has at `-O0` - 1,126 of 1,182 valid programs pass, 902 of 903 ill-formed ones are refused.
And p187's two at 1.87 (2026-12-01: recommendation 4 of the electrical engineer's trial, the C6000's code for DSP
loops): two faults the new -O2 passes met that the suite did not catch and the trial's own programs did, each case
checked to fail with its fault put back. sp01 runs a FIR whose input pointer is stepped by an ADD once a turn through a
pipelined loop at every tap count from 1 to 33 and length from 0 to 9 - the pipeliner left the carried pointer in a
copy, and the remainder loop read the elements again from the start; pv01 stores a local that lives in the frame
inside an expression that reads a volatile and reads it back after a store through a pointer - the reload moved above
the store. Both pass on Windows at `-O0` and `-O2` and on the C6747 at all three levels: 1,128 of 1,184 valid programs.
And p187's three at 1.88 (2026-12-02: the next round on recommendation 4). -O2 makes a `?:` of plain values a select,
the else value in the result register and the then value moved over it under the condition; two passes took that
predicated move for the end of the else value, and the suite caught both. se01 makes `c ? 1 : 0` twice - value
numbering renamed the first 0 past the move, and `0 1` printed where the flags held `1 1` (as p165's fl01 and seven
others did); se02 has `a == b ? 1 : 0` in a loop - hoistInvariants moved the 0 out of it, and inner_product summed
the second range instead of counting matches (l7a's numeric_operations). Each fails with its fault put back. ob01 takes
three local arrays through the 4x4 product, whose loop -O2 now tells apart by the arrays they lie in (a local object's
address carries its bytes), with a value carried through one array and a constant subscript against a computed one.
The three pass on Windows at `-O0` and `-O2` and on the C6747 at all three levels: 1,131 of 1,187 valid programs.
And p187's four at 1.89 (2026-12-02: the biquad and the FFT of recommendation 4). hp01 runs a cascade of second-order
sections through one pointer the pipeliner now keeps under its own name, at every stage count from 0 to 12; sb01 an
integer butterfly whose table addresses are pointers stepped by a register shifted, its two arrays apart and the same.
ap01 is the test before the kernel that two pointers' ranges do not meet: four loops, their buffers apart, the same and
overlapping by every distance from 40 elements behind to 40 ahead - it fails, and sb01 with it, where the guard's
branch is taken out. pb01 is a fault of 1.87 and 1.88 that no program showed until 1.89 overlapped loops that deeply:
the loop's bound, read by the compare alone, went back to the pipeliner's pool of names and became a copy; it fails
with the fault put back. The four pass on Windows at `-O0` and `-O2` and on the C6747 at all three levels: 1,135 of
1,191 valid programs.
And p195's three at 1.95 (2026-12-07: the user's test of cppparse 6.1.13 as GRIDE's compiler, where cppparse built by
cpp11 1.94 wrote its symbols from freed storage). cl01 takes `?:` over two lvalues of which one binds directly to a
reference to the other's type - a class and the same class const, an int and a const int or a volatile int, a
derived class and its base - and prints which object the result refers to: 1.94 copied the class of less cv into a
temporary ("ANOTHER" where cl says "first" or "second") and refused the derived class against its base. cl02, a B
against a const D, and cl03, an A against a D that holds two As, are ill-formed by [expr.cond]/3 (cl: C2446, C2594);
1.94 copied the first and accepted the second. The three pass on Windows at `-O0` and `-O2` and on the C6747 at all
three levels; the whole suite on Windows: 1,192 valid programs pass at `-O0` and 1,191 at `-O2`, all 905 ill-formed
ones refused. The one at `-O2` is q200's b34_placeholders_10, which 1.94 fails the same way: its program, the same
bytes from both compilers, is held by the machine's antivirus, which refuses even to read the file back.
And p196's one at 1.96 (2026-12-07: the user's trial of Spectrum Digital's board support library for the EVM-C6747,
then "Yes, fix them"). ip01 initialises static pointers and a static table of them with integers cast to pointers -
a device's registers by their address, as the BSL keeps its UARTs - which 1.95 refused as not constant. It passes on
Windows at `-O0` and `-O2` and on the C6747 at all three levels; the whole suite on Windows: 1,193 valid programs pass
at `-O0` and 1,192 at `-O2`, all 905 ill-formed ones refused, and q200's b34_placeholders_10 at `-O2` as at 1.95; on
the C6747 1,137 pass at each level and nothing regressed.
Beside it, -O0 of the releases before (each counted on the cases the suite held then, so the columns are
not over one set):

| | 1.30 | 1.31 | 1.32 | 1.33 -O0 | 1.33 -O2 | 1.34 -O0 | 1.34 -O2 | 1.35 -O0 | 1.35 -O2 | 1.36 -O0 | 1.36 -O2 | 1.37 -O0 | 1.37 -O2 | 1.38 -O0 | 1.38 -O2 | 1.39 -O0 | 1.39 -O2 | 1.40 -O0 | 1.40 -O2 | 1.41 -O0 | 1.41 -O2 | 1.42 -O0 | 1.42 -O2 | 1.43 -O0 | 1.43 -O2 | 1.44 -O0 | 1.44 -O2 | 1.45 -O0 | 1.45 -O2 | 1.46 -O0 | 1.46 -O2 | 1.47 -O0 | 1.47 -O2 | 1.48 -O0 | 1.48 -O2 | 1.49 -O0 | 1.49 -O2 | 1.50 -O0 | 1.50 -O2 | 1.51 -O0 | 1.51 -O2 | 1.52 -O0 | 1.52 -O2 | 1.53 -O0 | 1.53 -O2 | 1.54 -O0 | 1.54 -O2 | 1.55 -O0 | 1.55 -O2 | 1.56 -O0 | 1.56 -O2 | 1.57 -O0 | 1.57 -O2 | 1.58 -O0 | 1.58 -O2 | 1.59 -O0 | 1.59 -O2 | 1.60 -O0 | 1.60 -O2 | 1.61 -O0 | 1.61 -O2 | 1.62 -O0 | 1.62 -O2 | 1.63 -O0 | 1.63 -O2 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|--|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| valid programs: pass | 366 | 386 | 419 | 434 | 434 | 548 | 548 | 593 | 593 | 623 | 623 | 628 | 628 | 636 | 636 | 641 | 641 | 642 | 642 | 643 | 643 | 646 | 646 | 664 | 664 | 742 | 742 | 760 | 760 | 782 | 782 | 812 | 812 | 863 | 863 | 877 | 877 | 892 | 892 | 931 | 931 | 938 | 938 | 955 | 955 | 959 | 959 | 974 | 974 | 977 | 977 | 985 | 985 | 991 | 991 | 1019 | 1019 | 1034 | 1034 | 1040 | 1040 | 1093 | 1093 | 1093 | 1093 |
| refused | 242 | 237 | 217 | 206 | 206 | 164 | 164 | 148 | 148 | 136 | 136 | 132 | 132 | 129 | 129 | 127 | 127 | 127 | 127 | 127 | 127 | 125 | 125 | 125 | 125 | 77 | 77 | 67 | 67 | 59 | 59 | 39 | 39 | 13 | 13 | 10 | 10 | 10 | 10 | 9 | 9 | 9 | 9 | 9 | 9 | 9 | 9 | 9 | 9 | 9 | 9 | 9 | 9 | 9 | 9 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| differ from cl (wrong output) | 26 | 15 | 15 | 15 | 15 | 8 | 8 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 3 | 3 | 4 | 4 | 4 | 4 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 3 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| compiler crash | 4 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| timeout (-O2) | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| ill-formed programs: refused | 491 | 499 | 506 | 529 | 529 | 585 | 585 | 594 | 594 | 601 | 601 | 604 | 604 | 608 | 608 | 609 | 609 | 609 | 609 | 610 | 610 | 612 | 612 | 623 | 623 | 732 | 732 | 771 | 771 | 779 | 779 | 787 | 787 | 825 | 825 | 840 | 840 | 847 | 847 | 850 | 850 | 851 | 851 | 857 | 857 | 861 | 861 | 866 | 866 | 867 | 867 | 870 | 870 | 872 | 872 | 878 | 878 | 883 | 883 | 888 | 888 | 889 | 889 | 889 | 889 |
| accepted (a diagnostic is missing) | 100 | 92 | 92 | 90 | 90 | 86 | 86 | 83 | 83 | 82 | 82 | 82 | 82 | 82 | 82 | 82 | 82 | 82 | 82 | 82 | 82 | 82 | 82 | 81 | 81 | 26 | 26 | 6 | 6 | 6 | 6 | 6 | 6 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| library names present / missing | 432 / 487 | 432 / 487 | 432 / 487 | 432 / 487 | | 545 / 374 | | 603 / 316 | | 603 / 316 | | 603 / 316 | | 603 / 316 | | 603 / 316 | | 603 / 316 | | 603 / 316 | | 603 / 316 | | 696 / 223 | | 741 / 178 | | 848 / 71 | | 851 / 68 | | 851 / 68 | | 851 / 68 | | 855 / 64 | | 932 / 47 | | 1114 / 39 | | 1114 / 39 | | 1480 / 37 | | 1596 / 30 | | 1620 / 6 | | 1632 / 6 | | 1712 / 3 | | 1766 / 3 | | 1766 / 3 | | 1781 / 0 | | 1781 / 0 | | 1781 / 0 | | 1781 / 0 | |

## Running it

    powershell -File run-conformance.ps1 [-Cpp11 <cpp11.exe>] [-Filter <regex on set/group/case>] [-Levels -O0,-O2] [-Out <dir>]
    python -I library\census.py [--cpp11 <cpp11.exe>] [--out <dir>]

The default compiler is `GRIDEd\x64\Release\cpp11.exe` of this tree; `masm.exe` and `link.exe` are taken from
beside it, and Microsoft's CRT through vswhere (so Visual Studio must be installed to link). cl and clang are not
needed: their verdicts are recorded. Both scripts print what was fixed (gained) and what regressed (lost) against
the baseline, and exit 1 on a regression. A case that times out is run again alone before its verdict
counts: a program that ends by `std::terminate` can stall in Windows Error Reporting on a busy machine.
Once a release's gate is green, `-Freeze` (and `census.py --freeze`) writes its verdicts as the new baseline.
Nothing goes through cmd.exe.

## On the C6747

    powershell -File run-conformance-c6747.ps1 [-Cpp11 <cpp11.exe>] [-Filter <regex>] [-Levels -O0,-O1,-O2] [-Out <dir>] [-Freeze]

The same cases with `-arch tms6747`: each valid program is assembled by `asm6x`, linked by `lnk6x` against
`rts6x.lib` with the flat memory map GRIDE's own builds write, and run on `sim6747`; its output is compared with
the recorded one, line ends aside. The verdicts are kept in `baseline-c6747.tsv`, at `-O0`, `-O1` and `-O2` since
p186 (the electrical engineer's trial of cpp11 1.83 found `-O2` wrong where `-O1` was right, and `-O1` is the level
its report gave engineers to fall back on), and a later run exits 1 when a case that passed no longer does. **The expected output is Windows'**, so a verdict of `differs` is a difference to
read, not at once a defect.

Measured at cpp11 1.83 with RTS6x 1.6 (2026-11-25), the same at `-O0` and `-O2`: **1,115 of 1,171 valid programs
pass** (1,112 of 1,168 at 1.82; 1,105 of 1,161 at 1.81; 1,095 of 1,151 at 1.80; 1,078 of 1,134 at 1.78; 1,075 of 1,131 at 1.77; 1,066 of 1,122 at 1.76; 1,057 of 1,112 at 1.75; 1,051 of 1,105 at 1.74; 1,048 of 1,103 at 1.73; 1,047 of 1,102 at 1.71 and 1.72; 1,044 of 1,101 with RTS6x 1.5; 1,008 of 1,096 at 1.67, the first whole run; 996 of 1,090 at 1.62) and
901 of 902 ill-formed ones are refused. The 56 that do not pass, and the one accepted:

| | cases | what |
|---|---|---|
| the expectation is Windows' | 42 differ | the size of a pointer, `size_t`, `fpos_t` and the fast integer types, `%p`'s spelling, a hash of a 32-bit `size_t` and the bucket order it gives (29); Microsoft's vtordisp layout; `%a`'s digits; `numeric_limits<int>::traps`; `__STDC_HOSTED__` 0; a stack overflow Windows ends and the C6747's larger stack does not; `terminate`'s exit status; `1 << 62` as a `size_t` (2); `argc`, which is 0 on the simulator (3); `set_terminate`'s first answer, a null pointer for the default handler where Microsoft's runtime answers a function ([get.terminate]'s note allows either); the words of `bad_typeid::what()`, Microsoft's "Attempted a typeid of nullptr pointer!" where RTS6x says `std::bad_typeid` (l7a bad_typeid_and_bad_cast, which until 1.74 read address 0 instead of throwing) |
| a last digit | 1 differs | `acosh(2.0)` one unit in the last place from Microsoft's (l7a cmath_c99_names) |
| documented in `docs\EXCLUSIONS.md` | 1 differs, 1 accepted | a pointer caught by reference. Accepted: r1n10, `thread_local`'s address as a template argument |
| documented in `docs\IMPLEMENTATION-DEFINED.md` | 6 differ, 3 refused | threads, which the C6747 cannot start - `std::thread`'s constructor throws (ns05, fl02, p176's th01, p155's lt01 and lt02, which did not link before RTS6x 1.6, and p175's at02, which also asks that an atomic int be lock-free, as it is not there); `alignas(16)` on a local, `#pragma pack(1)` and `<fenv.h>` |
| tests of Windows itself | 3 do not link | `CreateThread` (w6\tl) |

**What the runs on the C6747 found, and what became of it.** At 1.67, the first whole run: `q - p` of two pointers
not of type `std::ptrdiff_t` (f130 ex24) and the `type_info` of a class named only in an exception specification
not emitted (q200 b33) - mended in cpp11 1.68, set p169. A failed `dynamic_cast<T &>` did not link - RTS6x 1.3 has
`__cxa_bad_cast`. Twenty-three functions of C90's and C99's library were missing behind eighteen programs that did
not link - RTS6x 1.4 has them (IMPLEMENTATION-DEFINED.md names them, and the wide-character library that is
still not there). The locals of a handler an exception leaves stood (w6 eh05, eh09; an exclusion until then) -
mended in cpp11 1.69, set p170, whose first program then showed x86_64-windows leaving a handler's by-value
parameter standing, mended with it. A violated `noexcept` or `throw(T...)` list never reached the program's handlers (w6 nx01, ux01-05, p160 eh02; an exclusion) - cpp11 1.71 calls `std::terminate` where its pad called `abort`, and RTS6x 1.5's unwinder takes a list with types for the barrier it is and enters `__cxa_call_unexpected` from the function's caller. `exception_ptr`, `current_exception` and
`rethrow_exception` did not link (l7a exception_ptr_and_nesting, p155 lt01-03; an exclusion) - RTS6x 1.6 counts
who holds an exception object and has them, set p171; two of the four pass, and the two that start a thread end
where `std::thread`'s constructor throws. `typeid(*p)` of a null pointer read address 0 (p163 ty01, l7a
bad_typeid_and_bad_cast; an exclusion) - cpp11 1.74 tests the pointer and calls `__cxa_bad_typeid`, which RTS6x
had since 1.3; ty01 passes, and the other differs now only in the words of `what()`.

Two cases need minutes on the simulator (r125 op12 at `-O0`, p154 lr02), hence the script's long limits.

The 706 cases of cpp11's own `tests\cases` are not here: the tool repository they belonged to is no longer on
this machine.

## Verdicts changed by a decision, not by a fault

cpp11 2.3 (2026-12-16, the user: "Yes, as TI"): a macro defined again differently is a warning, and the later
definition is taken - as TI's cl6x 8.2.2, 8.3.13 and 8.5.0 LTS do, and cl. A warning is a diagnostic
([intro.compliance]/2), so the program is still diagnosed as the standard asks; but it compiles, and this suite
counts a neg case that compiles as accepted. p3pp's pq01, pq02, pq03 and pq31 were therefore "accepted" in `baseline.tsv`
 and `baseline-c6747.tsv` at every level, and their note in `cases.tsv` says why.

The full-scale audit of 2026-12-16 (C24) found the README's "every ill-formed program refused" no longer true, and
asked for the four to be judged in a class of their own. Since then their `check` is `warn`: an ill-formed program
cpp11 takes on purpose, with a warning, as TI's compilers do. Such a case passes as "warned" - compiled, and a
warning said - and the runners count it apart, on a line of its own (`neg-warn`); the baselines say "warned".
a1216's c15a, `#define NAME=5`, is the fifth of the class, refused today and known failing until cpp11 2.5.

The whole suite on x86_64-windows with cpp11 2.4 (2026-12-16, the audit's regression package): **1,204 of 1,210
valid programs pass at `-O0`, and 1,203 at `-O2`**; the six that do not are a1216's known failing ones - five
refused, and c4, which does not assemble on x86_64-windows (WP2.4; it passes on the C6747). At
`-O2` q200's b34_placeholders_10 came out "blocked" - its program could not be started, held by the machine's
antivirus as at every release since 1.78 - where the runner said "differs" before. **903 of 904 ill-formed programs
are refused**: the one accepted is a1216's c23 (known failing). Of the five `warn` cases, pq01, pq02, pq03 and pq31
are warned and c15a refused. (The run of the package's approval review, the whole suite, c4 in it.)

## The runners' guards (the full-scale audit of 2026-12-16)

- **Blocked, not differs (C27).** An executable the machine's antivirus holds or takes away showed as a wrong output.
  `run-conformance.ps1` now links a program again when it has gone between the link and the run, and starts it once
  more when it could not be started ("Access is denied", "being used by another process"); if the second try fails
  the same way the verdict is `blocked`. `run-conformance.ps1 -SelfTest` locks one case's program against
  execution (a deny entry for the user) and must report it blocked. c90's `run-c90.ps1` and the block's
  `run-examples.ps1` do the same, each with its own `-SelfTest`.
- **Long cases on the C6747 (C25).** p154's lr02 took about 500 s on sim6747 against the 600 s every case had.
  `run-conformance-c6747.ps1` keeps a table, `$LongRuns`, of the cases known to run long and gives each its own
  limit: 1,200 s for p154 lr02 and r125 op12. The whole C6747 suite is run before every Setup.

cpp11 2.5 (2026-12-16, the full-scale audit's C15 A, as TI): `#define X+1` - no white space after the macro's name -
is a warning, the macro standing for what follows the name, as cl6x 8.2.2, 8.3.13 and 8.5.0 LTS take it (cl refuses it,
C2008). p3pp's pq04 is therefore the sixth `warn` case, "warned" in both baselines, and p205's pp01 gives cl6x's output.

cpp11 2.6 (2026-12-16, the full-scale audit's C4): set q206 is Windows', and outside the C6747 subset the lanes run
(`^(p16|p17|p18|p19|p2|w6)`); its neg cases are "accepted" in `baseline-c6747.tsv`, xmm0-xmm15 being refused only
where MASM is written. Its second pos case, an02, came with the correction after Fable 5.2's review of WP2.4
(`docs\reviews\mending-2026-12\WP2.4-fable-review.md`); its third, an03, when the user decided question Q3 on
2026-12-17: only xmm0-xmm15 are refused, and the names of every other register build. Its second neg case, an02 -
xmm15 alone, the upper edge of the refusal - came after Fable 5.2's review of that commit
(`docs\reviews\mending-2026-12\WP2.4-Q3-fable-review.md`): an01 stops at xmm0.
