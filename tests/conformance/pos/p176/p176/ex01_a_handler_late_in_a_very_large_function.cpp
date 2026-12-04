// [except.handle]: a handler is found wherever in a function its try block stands - also in a function so large
// that the C6747's exception table for it is written in the 32-bit form (its code past 61 KB; main here is
// made that large unoptimized by the 256 statements MANY writes). Until 1.76 the second handler below was not
// found there and the program ended in std::terminate: a try block is split around the regions inside it - here
// the temporary std::string of the call - and, `kept` being alive, each piece is a cleanup's scope too; the first
// piece of the first try has no instruction in it, and a length of 0, in that form, was read as the end of the
// table.
#include <cstdio>
#include <stdexcept>
#include <string>

static int total = 0;
static void take(const std::string &s) { total += (int)s.size(); }

#define FOUR(x) x x x x
#define MANY(x) FOUR(FOUR(FOUR(FOUR(x))))

int main() {
    MANY(take(std::string("abc") + "def");)
    std::string kept = "kept";
    try { std::stoi("abc"); } catch (const std::invalid_argument &) { std::printf("invalid_argument\n"); }
    try { std::stoi("99999999999"); } catch (const std::out_of_range &) { std::printf("out_of_range\n"); }
    try { take(std::string(3, 'x').substr(7)); } catch (const std::out_of_range &) { std::printf("out_of_range again\n"); }
    std::printf("%d %s\n", total, kept.c_str());
    return 0;
}
