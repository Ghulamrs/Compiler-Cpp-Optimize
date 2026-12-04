// [temp.type]/1: two template-ids are the same only if their type arguments are the same type, and an enumeration
// is a type of its own ([basic.fundamental], [dcl.enum]/5) - inside a function type too. Until 1.81 an enumeration
// in a function type, as a parameter or as the return type, was taken for its underlying type: a specialization
// for `void(Color)` was chosen for `void(int)`, and `Signal<void(State, Event)>` was `Signal<void(State, State)>`.
#include <cstdio>

enum Color { Red, Green };
enum State { Idle, Busy };
enum Event { Start, Stop };
enum class Small : short { A };

template <typename Sig> struct Name { static const char *get() { return "other"; } };
template <> struct Name<void(Color)> { static const char *get() { return "void(Color)"; } };
template <> struct Name<Color(int)> { static const char *get() { return "Color(int)"; } };
template <> struct Name<void (*)(Color)> { static const char *get() { return "void(*)(Color)"; } };
template <> struct Name<void(Small)> { static const char *get() { return "void(Small)"; } };
template <> struct Name<Color[2]> { static const char *get() { return "Color[2]"; } };

template <typename Sig> struct Signal;
template <typename A, typename B> struct Signal<void(A, B)> {
    static int &count() { static int n = 0; return n; }
    static int bump() { return ++count(); }
};

int main() {
    std::printf("%s %s\n", Name<void(int)>::get(), Name<void(Color)>::get());
    std::printf("%s %s\n", Name<int(int)>::get(), Name<Color(int)>::get());
    std::printf("%s %s\n", Name<void (*)(int)>::get(), Name<void (*)(Color)>::get());
    std::printf("%s %s\n", Name<void(short)>::get(), Name<void(Small)>::get());
    std::printf("%s %s\n", Name<int[2]>::get(), Name<Color[2]>::get());
    Signal<void(State, Event)>::bump();
    Signal<void(State, Event)>::bump();
    Signal<void(State, State)>::bump();
    Signal<void(int, int)>::bump();
    std::printf("%d %d %d\n", Signal<void(State, Event)>::count(), Signal<void(State, State)>::count(),
                Signal<void(int, int)>::count());
    return Signal<void(State, Event)>::count() == 2 ? 0 : 1;
}
