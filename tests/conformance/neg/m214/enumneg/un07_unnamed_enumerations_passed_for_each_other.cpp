// [over.match.viable]/3: an enumerator of one enumeration with no name is no argument for a parameter of another,
// in a namespace, a class and extern "C" alike.
namespace lib { typedef enum { On, Off } Switch; }
extern "C" { typedef enum { C_A, C_B } CKind; int take(CKind k); }
struct S { typedef enum { SA, SB } Kind; };
int take(S::Kind k);
int main() { return take(lib::On); }
