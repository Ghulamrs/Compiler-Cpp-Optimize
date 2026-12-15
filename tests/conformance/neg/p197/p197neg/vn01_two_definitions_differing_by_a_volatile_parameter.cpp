// cpp11 2.0: void g(int) and void g(volatile int) are one function ([dcl.fct]/5), so two bodies are a redefinition -
// cl's C2084. 1.97 took the two as overloads.
void g(int) {}
void g(volatile int) {}

int main() { g(1); return 0; }
