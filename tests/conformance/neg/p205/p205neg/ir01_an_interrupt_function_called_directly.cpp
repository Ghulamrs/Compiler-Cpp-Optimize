// TI's interrupt: the routine is entered by the hardware and returns with B IRP - a call to it returns nowhere.
int ticks;
interrupt void tick(void) { ticks++; }
int main() { tick(); return ticks; }
