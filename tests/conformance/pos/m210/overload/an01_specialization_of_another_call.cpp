// [temp.over]/1: a constructor template's specialization is a candidate only for the call that deduced it;
// one made for an earlier call must not stand beside the ordinary constructors of a later one.
#include <cstdio>
#include <string>
struct W {
    int how;
    W(unsigned long, char) : how(1) {}
    template <class T> W(T, T) : how(2) {}
    template <class T> W(T) : how(3) {}
    W(double) : how(4) {}
};
int take(W w) { return w.how; }
int main() {
    unsigned k = 7;
    std::string a(3u, 4u);
    std::string b(1 + k % 5, 'k');
    std::string c(2u, 'x');
    std::printf("%u %s %s\n", (unsigned)a.size(), b.c_str(), c.c_str());
    W p(3u, 4u), q(1 + k % 5, 'k'), r(5u);
    W s = 2.5;
    std::printf("%d %d %d %d %d %d\n", p.how, q.how, r.how, s.how, take(2.5), take('c'));
    return 0;
}
