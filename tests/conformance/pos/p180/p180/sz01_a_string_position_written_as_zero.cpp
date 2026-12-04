// [string.modifiers]: `s.erase(0)`, `s.erase(0, 0)`, `s.replace(0, 0, t)` and `s.insert(0, 0, c)` name
// positions. The literal 0 is a null pointer constant too, and a library whose iterators are pointers must
// not let that make the calls ambiguous; the iterator forms are called with iterators as before.
#include <cstdio>
#include <string>

int main() {
    std::string s("abcdef"), t("XY");
    s.erase(0, 0); s.replace(0, 0, "<"); s.replace(0, 0, t); s.insert(0, 0, 'q'); s.replace(0, 0, 2, '-');
    s.replace(0, 0, t, 0, 1); s.replace(0, 0, "zz", 1);
    std::printf("%s\n", s.c_str());
    s.erase(s.begin()); s.erase(s.begin(), s.begin() + 2); s.insert(s.begin(), 2, '+');
    s.replace(s.begin(), s.begin() + 1, "R"); s.replace(s.end() - 1, s.end(), t);
    s.replace(s.begin() + 2, s.begin() + 3, 3, '.'); s.replace(s.begin(), s.begin(), t.begin(), t.end());
    s.replace(s.begin(), s.begin(), { 'i', 'l' }); s.replace(s.begin(), s.begin() + 1, "abc", 2);
    std::string::iterator it = s.insert(s.begin() + 1, '!');
    std::string::const_iterator ci = s.begin();
    s.erase(ci);
    std::printf("%s %c\n", s.c_str(), *it);
    s.erase(1); std::printf("%s\n", s.c_str());
    s.erase(0); std::printf("[%s] %d\n", s.c_str(), (int)s.size());
    std::wstring w(L"abc");
    w.erase(0, 0); w.replace(0, 0, L"x"); w.erase(w.begin());
    std::printf("%d\n", (int)w.size());
    return 0;
}
