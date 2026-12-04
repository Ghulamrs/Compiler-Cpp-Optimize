// [class.copy]/7 with /9: a class that declares a move assignment has no implicit move constructor, and its
// implicit copy constructor is deleted - so it cannot be built from an rvalue of itself either.
struct Q { Q(); Q &operator=(Q &&); };
int main() { Q a; Q b(static_cast<Q &&>(a)); return 0; }
