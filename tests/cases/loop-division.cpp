// A division in a loop at -O2: `xor %edx, %edx` in front of it clears the dividend's upper half and reads nothing, so a
// value the loop keeps in a register must not be put in its place. Both were wrong in cpp11 2.14: the first died of an
// arithmetic fault, the second printed another number. Found by Fable 5.2 with random programs, 2026-12-28.
extern "C" int printf(const char *, ...);
static unsigned long long acc = 1469598103934665603ull;
static void chk(unsigned long long v) { acc = (acc ^ v) * 1099511628211ull; acc ^= acc >> 29; }
static int D2I(double d) { return d > -1e9 && d < 1e9 ? (int)d : 0; }
static int ga[16]; static unsigned char gb[16]; static short gs[16]; static double gd[8];
struct S { char c; bool b; short s; int i; unsigned char uc; float f; double d; long long l; }; static S gS;
union U { char c; short s; int i; }; static U gU;
static bool divided() {
  bool v0 = (bool)gs[2];
  double v1 = (double)(unsigned long long)((unsigned long long)gS.b + (unsigned long long)(v0 != v0));
  char v2 = (char)D2I(v1);
  double v4 = (double)v0;
  try { if (((float)(gS.i <= v2) * (float)((float)(ga[8] < v2) - (float)((gd[2] > 0.5) ? (float)256 : (float)v4))) > 0.5) throw 7;
  v2 = (char)((unsigned)((unsigned)ga[11] << 3) << 1);
  } catch (int ex) { v0 = (bool)ex; }
  for (long long i0 = 1; i0 > 0; i0--) {
  ga[i0 & 15] = (int)(unsigned)((unsigned)(unsigned)((unsigned)ga[14] - (unsigned)(int)((unsigned)gb[9] * (unsigned)-129)) | (unsigned)((unsigned)(gb[10] ^ v2) % ((unsigned)((unsigned)gU.i % ((unsigned)0xffffffffffffffffull | 1u)) | 1u)));
  }
  return (bool)D2I(v1);
}
static int remainders(unsigned p0, bool p1, char p2) {
  short v0 = (short)((unsigned long long)((unsigned)ga[5] << 0) >> 32);
  int v1 = (int)((unsigned)p2 << 24);
  int v4 = (int)v0;
  for (int i0 = 0; i0 != 17; i0 += 1) {
  v4 = (int)D2I(((double)((double)((double)gs[13] + (double)gd[2]) - (double)((unsigned)p1 >> 3)) - (double)((unsigned long long)(255 != p2) % ((unsigned long long)(unsigned long long)((unsigned long long)-1ll | (unsigned long long)v4) | 1u))));
  }
  chk((unsigned long long)v4);
  return (int)v1;
}
int main() {
    for (int i = 0; i < 16; i++) { ga[i] = i * 1000003 - 7; gb[i] = (unsigned char)(i * 37); gs[i] = (short)(i * 4099 - 30000); }
    for (int i = 0; i < 8; i++) gd[i] = i * 1.25 - 3;
    const bool d = divided();
    chk((unsigned long long)d); chk((unsigned long long)(unsigned)ga[1]);
    printf("%llx\n", acc);
    for (int i = 0; i < 16; i++) { ga[i] = 0; gs[i] = 0; }
    for (int i = 0; i < 8; i++) gd[i] = 0;
    const int r = remainders(1u, true, (char)-1);
    chk((unsigned long long)r);
    printf("%llx\n", acc);
    return 0;
}
