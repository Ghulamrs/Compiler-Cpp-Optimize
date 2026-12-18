// The full-scale audit of 2026-12-16, C15 fault A (w3\prev\pA.c): `#define NAME=5`. [cpp.replace]/3 asks for white
// space after an object-like macro's name, so a diagnostic is owed; TI's cl6x and c90 take it with a warning, NAME
// being `=5`. The plan: cpp11 does the same - a warning, as the four pq cases are judged ("warn").
// Known failing until WP2.3 (cpp11 2.5): today an error.
#define NAME=5
int main() { int x NAME; return x - 5; }
