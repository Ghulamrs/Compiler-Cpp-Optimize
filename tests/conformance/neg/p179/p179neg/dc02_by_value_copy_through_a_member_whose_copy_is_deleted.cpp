// [class.copy]/7 and /11: the deleted copy constructor of a member deletes the class's own; passing such a
// class by value copies it.
struct Q { Q(); Q &operator=(Q &&); };
struct R { Q q; };
void take(R);
int main() { R a; take(a); return 0; }
