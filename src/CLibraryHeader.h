#ifndef CXX1_C_LIBRARY_HEADER_H
#define CXX1_C_LIBRARY_HEADER_H

#include <cstddef>
#include <string>

// **Which header declares a function of the C library**, for the message that says one was called undeclared: `memcpy`
// is <string.h>'s, `abs` is <stdlib.h>'s (2026-12-21). One table for the two compilers - c90 includes it from here.
// Null for any other name. C90's functions, and the few of C99's that both runtimes, GRIDE's and TI's, have.
inline const char *cLibraryHeader(const std::string &name) {
    static const struct { const char *header, *names; } kHeaders[] = {
        { "<string.h>", " memcpy memmove memset memcmp memchr strcpy strncpy strcat strncat strcmp strncmp strcoll "
                        "strxfrm strchr strrchr strspn strcspn strpbrk strstr strtok strlen strerror " },
        { "<stdlib.h>", " abs labs llabs div ldiv lldiv atoi atol atoll atof strtol strtoul strtoll strtoull strtod "
                        "strtof malloc calloc realloc free exit abort atexit getenv system rand srand qsort bsearch "
                        "mblen mbtowc wctomb mbstowcs wcstombs " },
        { "<stdio.h>",  " printf fprintf sprintf snprintf vprintf vfprintf vsprintf vsnprintf scanf fscanf sscanf "
                        "fopen freopen fclose fflush fread fwrite fgetc fgets fputc fputs getc getchar putc putchar "
                        "puts ungetc fseek ftell rewind fgetpos fsetpos feof ferror clearerr perror remove rename "
                        "tmpfile tmpnam setbuf setvbuf " },
        { "<math.h>",   " sin cos tan asin acos atan atan2 sinh cosh tanh exp log log10 pow sqrt ceil floor fabs fmod "
                        "ldexp frexp modf sinf cosf tanf asinf acosf atanf atan2f expf logf log10f powf sqrtf ceilf "
                        "floorf fabsf fmodf " },
        { "<ctype.h>",  " isalnum isalpha iscntrl isdigit isgraph islower isprint ispunct isspace isupper isxdigit "
                        "tolower toupper " },
        { "<time.h>",   " time clock difftime mktime asctime ctime gmtime localtime strftime " },
        { "<signal.h>", " signal raise " },
        { "<setjmp.h>", " setjmp longjmp " },
        { "<locale.h>", " setlocale localeconv " },
    };
    if (name.empty() || name.find(' ') != std::string::npos) return nullptr;
    const std::string word = " " + name + " ";
    for (const auto &h : kHeaders)
        if (std::string(h.names).find(word) != std::string::npos) return h.header;
    return nullptr;
}

#endif
