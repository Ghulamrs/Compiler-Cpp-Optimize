// [temp.inst]/1: a typedef names a specialization without needing it complete. Inside Node's body Node is still
// incomplete, and `typedef std::pair<int, Node> Entry;` must not make pair<int, Node> until a use needs it. Until
// 1.84 a member typedef made it at once ("'second' has an incomplete type"); one at namespace or block scope waited
// since 1.82 (the user trial of Setup 1.10.5).
#include <cstdio>
#include <utility>
#include <vector>

struct Node {
    typedef std::pair<int, Node> Entry;
    typedef std::vector<Node> Children;
    int v;
};

int main() {
    Node::Entry e;
    e.first = 1;
    e.second.v = 2;
    Node::Children c(3);
    c[1].v = 5;
    std::printf("%d %d %d %d\n", e.first, e.second.v, static_cast<int>(c.size()), c[1].v);
    return 0;
}
