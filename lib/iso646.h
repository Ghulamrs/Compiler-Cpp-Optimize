// iso646.h - spellings of the operators for keyboards without them (C90 Amendment 1,
// 7.9), for c90 and cpp11 alike. In C++ they are keywords already ([lex.digraph]/2),
// so the header defines nothing there.
#ifndef _GRIDE_ISO646_H
#define _GRIDE_ISO646_H

#ifndef __cplusplus
#define and &&
#define and_eq &=
#define bitand &
#define bitor |
#define compl ~
#define not !
#define not_eq !=
#define or ||
#define or_eq |=
#define xor ^
#define xor_eq ^=
#endif

#endif
