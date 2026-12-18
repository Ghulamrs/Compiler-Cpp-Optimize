// stdbool.h - bool, true and false (C99 7.16), for c90 and cpp11 alike.
//
// c90 takes it as an extension, since board code written for TI's cl6x uses it and
// an all-.c project goes to c90: bool is an unsigned char there, as cl6x has it in
// strict C89, so a bool that is given 2 holds 2 - test it for zero, not against true.
// In C++ bool, true and false are keywords ([support.runtime]/8), and only the macro
// that says the header was read is defined.
#ifndef __bool_true_false_are_defined
#define __bool_true_false_are_defined 1

#ifndef __cplusplus
typedef unsigned char _Bool;
#define bool _Bool
#define true 1
#define false 0
#endif

#endif
