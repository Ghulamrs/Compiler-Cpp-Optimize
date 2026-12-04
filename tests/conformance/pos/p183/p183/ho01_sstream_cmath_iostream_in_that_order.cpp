// [headers]/6: in C++ what the C library declares as a function is a function, not a macro. Until 1.83 the
// C6747's math header made `trunc` and `round` macros for RTS6x's __c6xabi_trunc and __c6xabi_nround, and
// <sstream>, <cmath> and <iostream> included in that order failed in <fstream>, where `ios_base::trunc` became
// `ios_base::__c6xabi_trunc`. The functions are called by their names, through std and through a pointer.
#include <sstream>
#include <cmath>
#include <iostream>
#include <fstream>

int main() {
    std::ostringstream os;
    os << std::trunc(2.5) << ' ' << std::round(2.5) << ' ' << trunc(-1.75) << ' ' << round(-1.5);
    double (*t)(double) = std::trunc;
    os << ' ' << t(7.9);
    std::ios_base::openmode m = std::ios_base::out | std::ios_base::trunc;
    std::cout << os.str() << ' ' << (m == (std::ios_base::trunc | std::ios_base::out) ? 1 : 0) << "\n";
    return os.str() == "2 3 -1 -2 7" ? 0 : 1;
}
