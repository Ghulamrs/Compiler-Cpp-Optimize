// [class.copy]/7: a class that declares a move assignment has its implicit copy constructor defined as
// deleted - copying one is ill-formed.
struct Q { Q(); Q &operator=(Q &&); };
int main() { Q a; Q b(a); return 0; }
