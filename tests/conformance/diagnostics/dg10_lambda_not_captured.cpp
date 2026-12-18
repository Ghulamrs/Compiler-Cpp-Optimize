// The full-scale audit of 2026-12-16, C21 (w3\dg.cpp): x is declared - an automatic of the enclosing function that the
// lambda did not capture. cpp11 2.3 says "'x' was not declared"; dg10.words asks for the words WP2.3 (cpp11 2.5) gives.
int main()
{
    int x = 1;
    auto f = [](int a) { return a + x; };
    return f(1);
}
