/*
 * sprintf, checked against what the C standard defines for printf.
 */
#include "checks.h"

static bool is(const char *a, const char *b)
{
    while (*a && (*a == *b))
    {
        a++;
        b++;
    }
    return *a == *b;
}

/* the formats are not literals, so the compiler does not rewrite the calls */
static void number(const char *format, s32 value, const char *expected)
{
    char found[64];
    const int len = sprintf(found, format, value);

    check(is(found, expected) && (len == (int) strlen(expected)));
}

static void text(const char *format, const char *value, const char *expected)
{
    char found[64];
    const int len = sprintf(found, format, value);

    check(is(found, expected) && (len == (int) strlen(expected)));
}

#pragma GCC diagnostic ignored "-Wformat-security"

void textChecks(void)
{
    /* the sign is next to the digits when padded with spaces */
    begin(17000);
    number("[%5d]", -42, "[  -42]");
    number("[%+5d]", 42, "[  +42]");
    number("[% 5d]", 42, "[   42]");
    number("[%05d]", -42, "[-0042]");
    number("[%+05d]", 42, "[+0042]");
    number("[%-5d]", -42, "[-42  ]");
    number("[%-+5d]", 42, "[+42  ]");
    number("[%2d]", -42, "[-42]");
    number("[%d]", -2147483647, "[-2147483647]");

    /* for numbers the precision is the minimum number of digits */
    begin(17100);
    number("[%.3d]", 5, "[005]");
    number("[%.1d]", 42, "[42]");
    number("[%.3d]", -5, "[-005]");
    number("[%6.3d]", -5, "[  -005]");
    number("[%-6.3d]", 5, "[005   ]");
    number("[%06.3d]", 5, "[   005]");
    number("[%.0d]", 0, "[]");
    number("[%.0d]", 7, "[7]");
    number("[%d]", 0, "[0]");
    number("[%.4x]", 0xab, "[00ab]");
    number("[%.1u]", 1234, "[1234]");
    number("[%6X]", 0xab, "[    AB]");

    /* for strings it is the maximum length */
    begin(17200);
    text("[%.3s]", "SGDK", "[SGD]");
    text("[%5.2s]", "SGDK", "[   SG]");
    text("[%-5s]", "ab", "[ab   ]");

    /* a % which ends the format does not read past it */
    begin(17300);
    static const char unfinished[] = "ab%\0cd";
    static const char unfinishedWidth[] = "ab%5\0cd";
    number(unfinished, 0, "ab");
    number(unfinishedWidth, 0, "ab");

    begin(17400);
    check(strnlen("SGDK", 0) == 0);
    check(strnlen("SGDK", 3) == 3);
    check(strnlen("SGDK", 9) == 4);
    check(strchr("SGDK", 'D') && (*strchr("SGDK", 'D') == 'D'));
    check(strchr("SGDK", 'x') == NULL);
}
