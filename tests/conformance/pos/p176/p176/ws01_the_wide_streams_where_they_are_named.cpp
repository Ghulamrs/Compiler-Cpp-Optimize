// [iostream.objects]: wcin, wcout, wcerr and wclog. From 1.76 this library makes the four only in a program
// that names one of them (<iostream> says how), so what [iostream.objects] promises of them is asked here of a
// program that does: they are there before the first constructor of a static object in a unit that includes
// <iostream> runs, wcin and wcerr are tied to wcout, wcerr is unitbuf, a wide stream is an lvalue like any
// other, and what is left unflushed in wcout is written when the program ends.
#include <cstdio>
#include <iostream>

struct Early {
    Early() { std::wcout << L"early " << 7 << L'\n'; }
};
static Early early;

static void through(std::wostream &w) { w << L"through a reference " << 2.5 << L'\n'; }

int main() {
    std::cout << "narrow " << 1.5 << '\n';
    std::cout.flush();
    std::wcout << L"wide " << 42 << L' ' << L'x' << std::endl;
    through(std::wcout);
    std::wostream *named = &std::wclog;
    std::wcout << (std::wcin.tie() == &std::wcout) << L' ' << (std::wcerr.tie() == &std::wcout) << L' '
               << ((std::wcerr.flags() & std::ios_base::unitbuf) != 0) << L' '
               << ((std::wclog.flags() & std::ios_base::unitbuf) != 0) << L' ' << (named != &std::wcerr) << L' '
               << std::wcout.good() << L'\n';
    std::wcout << L"unflushed when main returns\n";
    return 0;
}
