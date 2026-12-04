// The electrical engineer's sweep, as the trial of 1.83 wrote it (findings\_evidence\o2-recurrence-sweep.cpp; its
// report asked for it in the C6747 suite at -O1 and -O2): y[i] = y[i - d] * 3 and y[i] = y[i - d] + y[i], d from 1
// to 5, backward and forward, for float, double, int, short and long long, each at 15 trip counts. At 1.83 -O2 had
// 16 of its 100 lines wrong on the C6747 - the pipeliner let a load pass the store d turns before it.
#include <cstdio>
static unsigned h;
template <typename T> void dump(const T* x, int n) { for (int i = 0; i < n; ++i) h = h * 31u + unsigned((long long)(x[i] * 8)); }
void b_float_mul_1(float* y, int n) { for (int i = 1; i < n; ++i) y[i] = y[i - 1] * (float)3; }
void f_float_mul_1(float* y, int n) { for (int i = 0; i + 1 < n; ++i) y[i] = y[i + 1] * (float)3; }
void b_float_mul_2(float* y, int n) { for (int i = 2; i < n; ++i) y[i] = y[i - 2] * (float)3; }
void f_float_mul_2(float* y, int n) { for (int i = 0; i + 2 < n; ++i) y[i] = y[i + 2] * (float)3; }
void b_float_mul_3(float* y, int n) { for (int i = 3; i < n; ++i) y[i] = y[i - 3] * (float)3; }
void f_float_mul_3(float* y, int n) { for (int i = 0; i + 3 < n; ++i) y[i] = y[i + 3] * (float)3; }
void b_float_mul_4(float* y, int n) { for (int i = 4; i < n; ++i) y[i] = y[i - 4] * (float)3; }
void f_float_mul_4(float* y, int n) { for (int i = 0; i + 4 < n; ++i) y[i] = y[i + 4] * (float)3; }
void b_float_mul_5(float* y, int n) { for (int i = 5; i < n; ++i) y[i] = y[i - 5] * (float)3; }
void f_float_mul_5(float* y, int n) { for (int i = 0; i + 5 < n; ++i) y[i] = y[i + 5] * (float)3; }
void b_float_add_1(float* y, int n) { for (int i = 1; i < n; ++i) y[i] = y[i - 1] + y[i]; }
void f_float_add_1(float* y, int n) { for (int i = 0; i + 1 < n; ++i) y[i] = y[i + 1] + y[i]; }
void b_float_add_2(float* y, int n) { for (int i = 2; i < n; ++i) y[i] = y[i - 2] + y[i]; }
void f_float_add_2(float* y, int n) { for (int i = 0; i + 2 < n; ++i) y[i] = y[i + 2] + y[i]; }
void b_float_add_3(float* y, int n) { for (int i = 3; i < n; ++i) y[i] = y[i - 3] + y[i]; }
void f_float_add_3(float* y, int n) { for (int i = 0; i + 3 < n; ++i) y[i] = y[i + 3] + y[i]; }
void b_float_add_4(float* y, int n) { for (int i = 4; i < n; ++i) y[i] = y[i - 4] + y[i]; }
void f_float_add_4(float* y, int n) { for (int i = 0; i + 4 < n; ++i) y[i] = y[i + 4] + y[i]; }
void b_float_add_5(float* y, int n) { for (int i = 5; i < n; ++i) y[i] = y[i - 5] + y[i]; }
void f_float_add_5(float* y, int n) { for (int i = 0; i + 5 < n; ++i) y[i] = y[i + 5] + y[i]; }
void b_double_mul_1(double* y, int n) { for (int i = 1; i < n; ++i) y[i] = y[i - 1] * (double)3; }
void f_double_mul_1(double* y, int n) { for (int i = 0; i + 1 < n; ++i) y[i] = y[i + 1] * (double)3; }
void b_double_mul_2(double* y, int n) { for (int i = 2; i < n; ++i) y[i] = y[i - 2] * (double)3; }
void f_double_mul_2(double* y, int n) { for (int i = 0; i + 2 < n; ++i) y[i] = y[i + 2] * (double)3; }
void b_double_mul_3(double* y, int n) { for (int i = 3; i < n; ++i) y[i] = y[i - 3] * (double)3; }
void f_double_mul_3(double* y, int n) { for (int i = 0; i + 3 < n; ++i) y[i] = y[i + 3] * (double)3; }
void b_double_mul_4(double* y, int n) { for (int i = 4; i < n; ++i) y[i] = y[i - 4] * (double)3; }
void f_double_mul_4(double* y, int n) { for (int i = 0; i + 4 < n; ++i) y[i] = y[i + 4] * (double)3; }
void b_double_mul_5(double* y, int n) { for (int i = 5; i < n; ++i) y[i] = y[i - 5] * (double)3; }
void f_double_mul_5(double* y, int n) { for (int i = 0; i + 5 < n; ++i) y[i] = y[i + 5] * (double)3; }
void b_double_add_1(double* y, int n) { for (int i = 1; i < n; ++i) y[i] = y[i - 1] + y[i]; }
void f_double_add_1(double* y, int n) { for (int i = 0; i + 1 < n; ++i) y[i] = y[i + 1] + y[i]; }
void b_double_add_2(double* y, int n) { for (int i = 2; i < n; ++i) y[i] = y[i - 2] + y[i]; }
void f_double_add_2(double* y, int n) { for (int i = 0; i + 2 < n; ++i) y[i] = y[i + 2] + y[i]; }
void b_double_add_3(double* y, int n) { for (int i = 3; i < n; ++i) y[i] = y[i - 3] + y[i]; }
void f_double_add_3(double* y, int n) { for (int i = 0; i + 3 < n; ++i) y[i] = y[i + 3] + y[i]; }
void b_double_add_4(double* y, int n) { for (int i = 4; i < n; ++i) y[i] = y[i - 4] + y[i]; }
void f_double_add_4(double* y, int n) { for (int i = 0; i + 4 < n; ++i) y[i] = y[i + 4] + y[i]; }
void b_double_add_5(double* y, int n) { for (int i = 5; i < n; ++i) y[i] = y[i - 5] + y[i]; }
void f_double_add_5(double* y, int n) { for (int i = 0; i + 5 < n; ++i) y[i] = y[i + 5] + y[i]; }
void b_int_mul_1(int* y, int n) { for (int i = 1; i < n; ++i) y[i] = y[i - 1] * (int)3; }
void f_int_mul_1(int* y, int n) { for (int i = 0; i + 1 < n; ++i) y[i] = y[i + 1] * (int)3; }
void b_int_mul_2(int* y, int n) { for (int i = 2; i < n; ++i) y[i] = y[i - 2] * (int)3; }
void f_int_mul_2(int* y, int n) { for (int i = 0; i + 2 < n; ++i) y[i] = y[i + 2] * (int)3; }
void b_int_mul_3(int* y, int n) { for (int i = 3; i < n; ++i) y[i] = y[i - 3] * (int)3; }
void f_int_mul_3(int* y, int n) { for (int i = 0; i + 3 < n; ++i) y[i] = y[i + 3] * (int)3; }
void b_int_mul_4(int* y, int n) { for (int i = 4; i < n; ++i) y[i] = y[i - 4] * (int)3; }
void f_int_mul_4(int* y, int n) { for (int i = 0; i + 4 < n; ++i) y[i] = y[i + 4] * (int)3; }
void b_int_mul_5(int* y, int n) { for (int i = 5; i < n; ++i) y[i] = y[i - 5] * (int)3; }
void f_int_mul_5(int* y, int n) { for (int i = 0; i + 5 < n; ++i) y[i] = y[i + 5] * (int)3; }
void b_int_add_1(int* y, int n) { for (int i = 1; i < n; ++i) y[i] = y[i - 1] + y[i]; }
void f_int_add_1(int* y, int n) { for (int i = 0; i + 1 < n; ++i) y[i] = y[i + 1] + y[i]; }
void b_int_add_2(int* y, int n) { for (int i = 2; i < n; ++i) y[i] = y[i - 2] + y[i]; }
void f_int_add_2(int* y, int n) { for (int i = 0; i + 2 < n; ++i) y[i] = y[i + 2] + y[i]; }
void b_int_add_3(int* y, int n) { for (int i = 3; i < n; ++i) y[i] = y[i - 3] + y[i]; }
void f_int_add_3(int* y, int n) { for (int i = 0; i + 3 < n; ++i) y[i] = y[i + 3] + y[i]; }
void b_int_add_4(int* y, int n) { for (int i = 4; i < n; ++i) y[i] = y[i - 4] + y[i]; }
void f_int_add_4(int* y, int n) { for (int i = 0; i + 4 < n; ++i) y[i] = y[i + 4] + y[i]; }
void b_int_add_5(int* y, int n) { for (int i = 5; i < n; ++i) y[i] = y[i - 5] + y[i]; }
void f_int_add_5(int* y, int n) { for (int i = 0; i + 5 < n; ++i) y[i] = y[i + 5] + y[i]; }
void b_short_mul_1(short* y, int n) { for (int i = 1; i < n; ++i) y[i] = y[i - 1] * (short)3; }
void f_short_mul_1(short* y, int n) { for (int i = 0; i + 1 < n; ++i) y[i] = y[i + 1] * (short)3; }
void b_short_mul_2(short* y, int n) { for (int i = 2; i < n; ++i) y[i] = y[i - 2] * (short)3; }
void f_short_mul_2(short* y, int n) { for (int i = 0; i + 2 < n; ++i) y[i] = y[i + 2] * (short)3; }
void b_short_mul_3(short* y, int n) { for (int i = 3; i < n; ++i) y[i] = y[i - 3] * (short)3; }
void f_short_mul_3(short* y, int n) { for (int i = 0; i + 3 < n; ++i) y[i] = y[i + 3] * (short)3; }
void b_short_mul_4(short* y, int n) { for (int i = 4; i < n; ++i) y[i] = y[i - 4] * (short)3; }
void f_short_mul_4(short* y, int n) { for (int i = 0; i + 4 < n; ++i) y[i] = y[i + 4] * (short)3; }
void b_short_mul_5(short* y, int n) { for (int i = 5; i < n; ++i) y[i] = y[i - 5] * (short)3; }
void f_short_mul_5(short* y, int n) { for (int i = 0; i + 5 < n; ++i) y[i] = y[i + 5] * (short)3; }
void b_short_add_1(short* y, int n) { for (int i = 1; i < n; ++i) y[i] = y[i - 1] + y[i]; }
void f_short_add_1(short* y, int n) { for (int i = 0; i + 1 < n; ++i) y[i] = y[i + 1] + y[i]; }
void b_short_add_2(short* y, int n) { for (int i = 2; i < n; ++i) y[i] = y[i - 2] + y[i]; }
void f_short_add_2(short* y, int n) { for (int i = 0; i + 2 < n; ++i) y[i] = y[i + 2] + y[i]; }
void b_short_add_3(short* y, int n) { for (int i = 3; i < n; ++i) y[i] = y[i - 3] + y[i]; }
void f_short_add_3(short* y, int n) { for (int i = 0; i + 3 < n; ++i) y[i] = y[i + 3] + y[i]; }
void b_short_add_4(short* y, int n) { for (int i = 4; i < n; ++i) y[i] = y[i - 4] + y[i]; }
void f_short_add_4(short* y, int n) { for (int i = 0; i + 4 < n; ++i) y[i] = y[i + 4] + y[i]; }
void b_short_add_5(short* y, int n) { for (int i = 5; i < n; ++i) y[i] = y[i - 5] + y[i]; }
void f_short_add_5(short* y, int n) { for (int i = 0; i + 5 < n; ++i) y[i] = y[i + 5] + y[i]; }
void b_ll_mul_1(long long* y, int n) { for (int i = 1; i < n; ++i) y[i] = y[i - 1] * (long long)3; }
void f_ll_mul_1(long long* y, int n) { for (int i = 0; i + 1 < n; ++i) y[i] = y[i + 1] * (long long)3; }
void b_ll_mul_2(long long* y, int n) { for (int i = 2; i < n; ++i) y[i] = y[i - 2] * (long long)3; }
void f_ll_mul_2(long long* y, int n) { for (int i = 0; i + 2 < n; ++i) y[i] = y[i + 2] * (long long)3; }
void b_ll_mul_3(long long* y, int n) { for (int i = 3; i < n; ++i) y[i] = y[i - 3] * (long long)3; }
void f_ll_mul_3(long long* y, int n) { for (int i = 0; i + 3 < n; ++i) y[i] = y[i + 3] * (long long)3; }
void b_ll_mul_4(long long* y, int n) { for (int i = 4; i < n; ++i) y[i] = y[i - 4] * (long long)3; }
void f_ll_mul_4(long long* y, int n) { for (int i = 0; i + 4 < n; ++i) y[i] = y[i + 4] * (long long)3; }
void b_ll_mul_5(long long* y, int n) { for (int i = 5; i < n; ++i) y[i] = y[i - 5] * (long long)3; }
void f_ll_mul_5(long long* y, int n) { for (int i = 0; i + 5 < n; ++i) y[i] = y[i + 5] * (long long)3; }
void b_ll_add_1(long long* y, int n) { for (int i = 1; i < n; ++i) y[i] = y[i - 1] + y[i]; }
void f_ll_add_1(long long* y, int n) { for (int i = 0; i + 1 < n; ++i) y[i] = y[i + 1] + y[i]; }
void b_ll_add_2(long long* y, int n) { for (int i = 2; i < n; ++i) y[i] = y[i - 2] + y[i]; }
void f_ll_add_2(long long* y, int n) { for (int i = 0; i + 2 < n; ++i) y[i] = y[i + 2] + y[i]; }
void b_ll_add_3(long long* y, int n) { for (int i = 3; i < n; ++i) y[i] = y[i - 3] + y[i]; }
void f_ll_add_3(long long* y, int n) { for (int i = 0; i + 3 < n; ++i) y[i] = y[i + 3] + y[i]; }
void b_ll_add_4(long long* y, int n) { for (int i = 4; i < n; ++i) y[i] = y[i - 4] + y[i]; }
void f_ll_add_4(long long* y, int n) { for (int i = 0; i + 4 < n; ++i) y[i] = y[i + 4] + y[i]; }
void b_ll_add_5(long long* y, int n) { for (int i = 5; i < n; ++i) y[i] = y[i - 5] + y[i]; }
void f_ll_add_5(long long* y, int n) { for (int i = 0; i + 5 < n; ++i) y[i] = y[i + 5] + y[i]; }
int main() {
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); b_float_mul_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "b", "float", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); f_float_mul_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "f", "float", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); b_float_mul_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "b", "float", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); f_float_mul_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "f", "float", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); b_float_mul_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "b", "float", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); f_float_mul_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "f", "float", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); b_float_mul_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "b", "float", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); f_float_mul_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "f", "float", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); b_float_mul_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "b", "float", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); f_float_mul_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "f", "float", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); b_float_add_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "b", "float", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); f_float_add_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "f", "float", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); b_float_add_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "b", "float", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); f_float_add_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "f", "float", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); b_float_add_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "b", "float", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); f_float_add_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "f", "float", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); b_float_add_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "b", "float", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); f_float_add_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "f", "float", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); b_float_add_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "b", "float", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { float y[20]; for (int i = 0; i < 20; ++i) y[i] = (float)((i % 5) + 1); f_float_add_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "f", "float", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); b_double_mul_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "b", "double", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); f_double_mul_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "f", "double", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); b_double_mul_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "b", "double", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); f_double_mul_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "f", "double", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); b_double_mul_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "b", "double", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); f_double_mul_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "f", "double", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); b_double_mul_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "b", "double", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); f_double_mul_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "f", "double", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); b_double_mul_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "b", "double", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); f_double_mul_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "f", "double", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); b_double_add_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "b", "double", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); f_double_add_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "f", "double", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); b_double_add_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "b", "double", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); f_double_add_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "f", "double", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); b_double_add_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "b", "double", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); f_double_add_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "f", "double", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); b_double_add_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "b", "double", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); f_double_add_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "f", "double", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); b_double_add_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "b", "double", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { double y[20]; for (int i = 0; i < 20; ++i) y[i] = (double)((i % 5) + 1); f_double_add_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "f", "double", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); b_int_mul_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "b", "int", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); f_int_mul_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "f", "int", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); b_int_mul_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "b", "int", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); f_int_mul_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "f", "int", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); b_int_mul_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "b", "int", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); f_int_mul_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "f", "int", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); b_int_mul_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "b", "int", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); f_int_mul_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "f", "int", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); b_int_mul_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "b", "int", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); f_int_mul_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "f", "int", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); b_int_add_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "b", "int", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); f_int_add_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "f", "int", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); b_int_add_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "b", "int", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); f_int_add_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "f", "int", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); b_int_add_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "b", "int", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); f_int_add_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "f", "int", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); b_int_add_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "b", "int", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); f_int_add_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "f", "int", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); b_int_add_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "b", "int", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { int y[20]; for (int i = 0; i < 20; ++i) y[i] = (int)((i % 5) + 1); f_int_add_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "f", "int", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); b_short_mul_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "b", "short", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); f_short_mul_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "f", "short", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); b_short_mul_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "b", "short", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); f_short_mul_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "f", "short", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); b_short_mul_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "b", "short", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); f_short_mul_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "f", "short", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); b_short_mul_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "b", "short", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); f_short_mul_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "f", "short", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); b_short_mul_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "b", "short", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); f_short_mul_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "f", "short", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); b_short_add_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "b", "short", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); f_short_add_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "f", "short", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); b_short_add_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "b", "short", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); f_short_add_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "f", "short", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); b_short_add_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "b", "short", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); f_short_add_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "f", "short", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); b_short_add_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "b", "short", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); f_short_add_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "f", "short", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); b_short_add_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "b", "short", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { short y[20]; for (int i = 0; i < 20; ++i) y[i] = (short)((i % 5) + 1); f_short_add_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "f", "short", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); b_ll_mul_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "b", "ll", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); f_ll_mul_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "f", "ll", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); b_ll_mul_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "b", "ll", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); f_ll_mul_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "f", "ll", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); b_ll_mul_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "b", "ll", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); f_ll_mul_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "f", "ll", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); b_ll_mul_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "b", "ll", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); f_ll_mul_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "f", "ll", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); b_ll_mul_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "b", "ll", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); f_ll_mul_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "f", "ll", "mul", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); b_ll_add_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "b", "ll", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); f_ll_add_1(y, n); dump(y, 20); } std::printf("%s %-6s %s d=1 %08X\n", "f", "ll", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); b_ll_add_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "b", "ll", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); f_ll_add_2(y, n); dump(y, 20); } std::printf("%s %-6s %s d=2 %08X\n", "f", "ll", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); b_ll_add_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "b", "ll", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); f_ll_add_3(y, n); dump(y, 20); } std::printf("%s %-6s %s d=3 %08X\n", "f", "ll", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); b_ll_add_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "b", "ll", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); f_ll_add_4(y, n); dump(y, 20); } std::printf("%s %-6s %s d=4 %08X\n", "f", "ll", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); b_ll_add_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "b", "ll", "add", h);
  h = 0; for (int n = 0; n <= 14; ++n) { long long y[20]; for (int i = 0; i < 20; ++i) y[i] = (long long)((i % 5) + 1); f_ll_add_5(y, n); dump(y, 20); } std::printf("%s %-6s %s d=5 %08X\n", "f", "ll", "add", h);
  return 0; }
