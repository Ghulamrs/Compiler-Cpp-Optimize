// c6x.h - the TMS320C6747's control registers by name, as TI's header of this name declares them.
//
// TI's compiler has this header for three things: the control registers, declared with its __cregister keyword;
// the intrinsics (_sadd, _mpy, _amem4 ...), some of them macros here; and the types they take (__int40_t,
// __float2_t). GRIDE's c90 and cpp11 take __cregister (c90 1.11, cpp11 1.94), and this is that part of the header:
// every control register of the C6740 family (SPRUI04 tables 7-4 and 7-5), declared as TI declares it. A program
// that includes <c6x.h> for CSR, IER, ISTP or TSCL compiles with either compiler.
//
// The intrinsics and their types are not here. GRIDE's compilers do not have them: an intrinsic used after this
// header is an undeclared function, and the compiler says of each that it is TI's. What it does is written in C,
// or the file is built with TI's cl6x.
#ifndef _GRIDE_C6X_H
#define _GRIDE_C6X_H

#if !defined(__TMS320C6X__)
#error "<c6x.h>: the control registers are the TMS320C6000's, and this code is for another machine"
#endif

// The registers of every C6400+, C6740 and C6600 core. IFR is read only - ISR sets a flag and ICR clears one, and
// those two are written only; so are ECR against EFR. DNUM, PCE1 and TSCH are read only.
extern __cregister volatile unsigned int AMR;       // addressing mode
extern __cregister volatile unsigned int CSR;       // control status: GIE is bit 0, PGIE bit 1
extern __cregister volatile unsigned int DNUM;      // the core's number
extern __cregister volatile unsigned int ECR;       // exception clear
extern __cregister volatile unsigned int EFR;       // exception flags
extern __cregister volatile unsigned int GFPGFR;    // Galois field polynomial
extern __cregister volatile unsigned int GPLYA;     // GMPY polynomial, A side
extern __cregister volatile unsigned int GPLYB;     // GMPY polynomial, B side
extern __cregister volatile unsigned int ICR;       // interrupt clear
extern __cregister volatile unsigned int IER;       // interrupt enable: NMIE is bit 1, IE4 to IE15 bits 4 to 15
extern __cregister volatile unsigned int IERR;      // internal exception report
extern __cregister volatile unsigned int IFR;       // interrupt flags
extern __cregister volatile unsigned int ILC;       // inner loop count
extern __cregister volatile unsigned int IRP;       // interrupt return pointer
extern __cregister volatile unsigned int ISR;       // interrupt set
extern __cregister volatile unsigned int ISTP;      // interrupt service table pointer
extern __cregister volatile unsigned int ITSR;      // interrupt task state
extern __cregister volatile unsigned int NRP;       // non-maskable interrupt return pointer
extern __cregister volatile unsigned int NTSR;      // NMI and exception task state
extern __cregister volatile unsigned int PCE1;      // program counter, E1 phase
extern __cregister volatile unsigned int REP;       // restricted entry point
extern __cregister volatile unsigned int RILC;      // reload inner loop count
extern __cregister volatile unsigned int SSR;       // saturation status
extern __cregister volatile unsigned int TSCH;      // time-stamp counter, high word
extern __cregister volatile unsigned int TSCL;      // time-stamp counter, low word
extern __cregister volatile unsigned int TSR;       // task state

// The floating-point registers of the C6740 and C6600.
extern __cregister volatile unsigned int FADCR;     // floating-point adder configuration
extern __cregister volatile unsigned int FAUCR;     // floating-point auxiliary configuration
extern __cregister volatile unsigned int FMCR;      // floating-point multiplier configuration

#endif
