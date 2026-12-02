// math.h - the C90 mathematical functions.
//
// The same bargain as <stdio.h>: prototypes only, and the real implementations
// arrive from the host's libm at link time. The suite builds every case twice,
// once with cc1 and once with the reference compiler, so a prototype that
// disagreed with the platform's would be caught by the answer coming out wrong
// rather than by anything here.
//
// Everything in C90's <math.h> is 'double' in and 'double' out. The float
// variants - 'sqrtf' and the rest - are C99's, declared below behind
// _GRIDE_C99_LIBRARY; c90 without it has none, and 'long double' is not a type
// this compiler has, so a C90 program wanting a float result converts one, which
// is what C90 programs did.
//
// The three that are not simply 'double f(double)' are the ones that return a
// second answer through a pointer: frexp splits a number into a fraction and an
// exponent, modf into a fractional and an integral part, and ldexp puts a
// frexp'd pair back together.
#ifndef _CC1_MATH_H
#define _CC1_MATH_H

#include <_gride.h>

// Everything here is the C library, so it is named the way C names it.
// Without this the compiler would give every declaration below a C++
// linkage name and ask the linker for a symbol libc has never had.
#ifdef __cplusplus
extern "C" {
#endif


// C90 requires HUGE_VAL to be a positive double, and permits it to be infinite.
// 1e400 has no finite double to round to, so it folds to +inf here exactly as
// it does under gcc - which was checked rather than assumed before writing it.
// In C++ a builtin, as gcc's and clang's is: past its type's range a literal is ill-formed, [lex.fcon]/1,
// and cpp11 says so of one in a program; the macro must not be taken for one.
#ifdef __cplusplus
#define HUGE_VAL __builtin_huge_val()
#else
#define HUGE_VAL 1e400
#endif

#ifdef _GRIDE_C99_LIBRARY
#define HUGE_VALF ((float)HUGE_VAL)
#define HUGE_VALL ((long double)HUGE_VAL)

// C99's: an infinity and a quiet NaN of type float. Infinity times zero is a NaN
// with the sign bit set on these processors, so the NaN is that one negated - the
// spelling the UCRT's header falls back to where it has no __builtin_nanf.
#define INFINITY ((float)HUGE_VAL)
#define NAN      (-(float)(INFINITY * 0.0F))

// What fpclassify answers, in each platform's own numbering: the UCRT's, Darwin's,
// and glibc's, which the C6000 takes as well.
#if defined(_WIN32)
#define FP_INFINITE  1
#define FP_NAN       2
#define FP_NORMAL    (-1)
#define FP_SUBNORMAL (-2)
#define FP_ZERO      0
#elif defined(__APPLE__)
#define FP_NAN       1
#define FP_INFINITE  2
#define FP_ZERO      3
#define FP_NORMAL    4
#define FP_SUBNORMAL 5
#else
#define FP_NAN       0
#define FP_INFINITE  1
#define FP_ZERO      2
#define FP_SUBNORMAL 3
#define FP_NORMAL    4
#endif

#define MATH_ERRNO     1
#define MATH_ERREXCEPT 2

// The types float and double arithmetic is evaluated in: themselves, on every
// target here, as FLT_EVAL_METHOD 0 in <float.h> says.
typedef float  float_t;
typedef double double_t;
#endif

// The M_ constants are **not in C90**, and are here on purpose.
//
// They are POSIX rather than ISO, and every implementation ships them - glibc
// unless __STRICT_ANSI__, macOS outright, MSVC behind _USE_MATH_DEFINES. A
// program that computes an angle writes M_PI and does not think of itself as
// reaching for an extension, so leaving them out means the first real
// trigonometric program written against this compiler does not build. That is
// a worse answer than being one macro wider than the standard.
//
// Written to more digits than a double can hold, so the value rounds to the
// nearest representable one rather than to whatever a shorter literal reaches.
#define M_E         2.71828182845904523536
#define M_LOG2E     1.44269504088896340736
#define M_LOG10E    0.43429448190325182765
#define M_LN2       0.69314718055994530942
#define M_LN10      2.30258509299404568402
#define M_PI        3.14159265358979323846
#define M_PI_2      1.57079632679489661923
#define M_PI_4      0.78539816339744830962
#define M_1_PI      0.31830988618379067154
#define M_2_PI      0.63661977236758134308
#define M_2_SQRTPI  1.12837916709551257390
#define M_SQRT2     1.41421356237309504880
#define M_SQRT1_2   0.70710678118654752440

double acos(double);
double asin(double);
double atan(double);
double atan2(double, double);
double cos(double);
double sin(double);
double tan(double);

double cosh(double);
double sinh(double);
double tanh(double);

double exp(double);
double log(double);
double log10(double);

// The exponent travels back through the pointer; the return is the fraction.
double frexp(double, int *);
double ldexp(double, int);
// The integral part travels back through the pointer; the return is the rest.
double modf(double, double *);

double pow(double, double);
double sqrt(double);

double ceil(double);
double fabs(double);
double floor(double);
double fmod(double, double);

#ifdef _GRIDE_C99_LIBRARY
#if defined(__TMS320C6X__)
/* What TI's runtime defines for the two (its math.h reaches them through
   _trunc and _nround); the emulator answers to the same names. */
double __c6xabi_trunc(double);
double __c6xabi_nround(double);
#ifdef __cplusplus
/* [headers]/6: in C++ what C declares as a function is a function, never a macro - `trunc` as one turned
   <fstream>'s ios_base::trunc into ios_base::__c6xabi_trunc where <cmath> came first (cpp11 1.83). */
inline double trunc(double x) { return __c6xabi_trunc(x); }
inline double round(double x) { return __c6xabi_nround(x); }
#else
#define trunc __c6xabi_trunc
#define round __c6xabi_nround
#endif
#else
double trunc(double);
double round(double);
#endif
double remainder(double, double);
double remquo(double, double, int *);
double fma(double, double, double);
double fmax(double, double);
double fmin(double, double);
double fdim(double, double);
double nan(const char *);
double exp2(double);
double expm1(double);
double log2(double);
double log1p(double);
double logb(double);
int ilogb(double);
double scalbn(double, int);
double scalbln(double, long);
double cbrt(double);
double hypot(double, double);
double asinh(double);
double acosh(double);
double atanh(double);
double erf(double);
double erfc(double);
double tgamma(double);
double lgamma(double);
long lround(double);
long long llround(double);
double rint(double);
long lrint(double);
long long llrint(double);
double nearbyint(double);
double copysign(double, double);
double nextafter(double, double);
double nexttoward(double, long double);
// C99's float functions, RTS6x's own on the C6747 and in grt on Windows: worked in
// double by kernels written for a float's 24 bits (sqrtf, sinf, cosf, tanf, expf,
// exp2f, logf, log2f, log10f, atanf, atan2f, powf), on the bits (fabsf, truncf,
// floorf, ceilf, roundf, copysignf, nextafterf), or as the double function rounded
// once. Each is within 1 ulp (RTS6x's src\math\FloatMath.h).
float acosf(float);
float asinf(float);
float atanf(float);
float atan2f(float, float);
float cosf(float);
float sinf(float);
float tanf(float);
float acoshf(float);
float asinhf(float);
float atanhf(float);
float coshf(float);
float sinhf(float);
float tanhf(float);
float expf(float);
float exp2f(float);
float expm1f(float);
float frexpf(float, int *);
int ilogbf(float);
float ldexpf(float, int);
float logf(float);
float log10f(float);
float log1pf(float);
float log2f(float);
float logbf(float);
float modff(float, float *);
float scalbnf(float, int);
float scalblnf(float, long);
float cbrtf(float);
float fabsf(float);
float hypotf(float, float);
float powf(float, float);
float sqrtf(float);
float erff(float);
float erfcf(float);
float lgammaf(float);
float tgammaf(float);
float ceilf(float);
float floorf(float);
float nearbyintf(float);
float rintf(float);
long lrintf(float);
long long llrintf(float);
float roundf(float);
long lroundf(float);
long long llroundf(float);
float truncf(float);
float fmodf(float, float);
float remainderf(float, float);
float remquof(float, float, int *);
float copysignf(float, float);
float nanf(const char *);
float nextafterf(float, float);
float nexttowardf(float, long double);
float fdimf(float, float);
float fmaxf(float, float);
float fminf(float, float);
float fmaf(float, float, float);
#endif


#ifdef __cplusplus
}  // extern "C"
#endif
#endif
