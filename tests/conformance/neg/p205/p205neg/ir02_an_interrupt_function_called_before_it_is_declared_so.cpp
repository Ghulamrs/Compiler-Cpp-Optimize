// TI's interrupt: the call is written before the word - a prototype without it, the word on the definition.
int ticks;
void tick(void);
int main() { tick(); return ticks; }
interrupt void tick(void) { ticks++; }
