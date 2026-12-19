// A string against a C string, compared in one pass: what comparing with traits::length(s)
// units answers - equal, either side a prefix of the other, empty, a NUL inside the string,
// and units past 127, which char_traits<char> orders as unsigned char.
#include <string>
#include <cstdio>

static int sign(int v) { return v < 0 ? -1 : v > 0 ? 1 : 0; }

static void row(const std::string &s, const char *c) {
    std::printf("%d %d %d %d %d\n", sign(s.compare(c)), s == c, s != c, s < c, c < s);
}

int main() {
    row("abc", "abc");
    row("abc", "abd");
    row("abd", "abc");
    row("ab", "abc");
    row("abc", "ab");
    row("", "");
    row("", "a");
    row("a", "");
    row(std::string("ab\0c", 4), "ab");
    row(std::string("ab\0c", 4), "abc");
    row("\xe9t\xe9", "et\xe9");
    row("et\xe9", "\xe9t\xe9");
    row("x\x80", "x\x7f");
    return 0;
}
