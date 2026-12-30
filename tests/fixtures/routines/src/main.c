/*
 * Checks of library routines, run on the 68000. The expected results come from
 * the definition of each operation, computed here with plain C, not from SGDK.
 *
 * Each group has a base number. fixtureFirstFailure is the number of the first
 * check which failed, and fixtureChecks the number of checks which ran.
 */
#include "checks.h"

volatile u32 fixtureFrames;
volatile u16 fixtureDone;
volatile u16 fixtureChecks;
volatile u16 fixtureFailures;
volatile u16 fixtureFirstFailure;

static u16 group;
static u16 item;

void begin(u16 base)
{
    group = base;
    item = 0;
}

void check(bool ok)
{
    fixtureChecks++;
    if (!ok)
    {
        if (!fixtureFailures)
            fixtureFirstFailure = group + item;
        fixtureFailures++;
    }
    item++;
}

/* pseudo random values which do not come from the library */
static u32 state = 0x2545F491;

u32 value32(void)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

#define GUARD       8
#define LARGEST     1000

static u8 source[LARGEST + 2 * GUARD + 4] __attribute__((aligned(4)));
static u8 target[LARGEST + 2 * GUARD + 4] __attribute__((aligned(4)));

static u8 pattern(u16 index)
{
    return index * 7 + 3;
}

/* the bytes from start to start + len are expect(i), the others are 0xAA */
static bool region(u16 start, u16 len, u16 from, s16 fill)
{
    for (u16 i = 0; i < sizeof(target); i++)
    {
        u8 expected = 0xAA;

        if ((i >= start) && (i < start + len))
            expected = (fill >= 0) ? fill : pattern(from + i - start);
        if (target[i] != expected)
            return FALSE;
    }
    return TRUE;
}

static void clear(void)
{
    for (u16 i = 0; i < sizeof(target); i++)
        target[i] = 0xAA;
}

static void memory(void)
{
    static const u16 lengths[] = { 0, 1, 2, 3, 4, 5, 7, 8, 9, 15, 16, 17, 31, 32, 33,
                                   63, 64, 65, 127, 128, 255, 256, 257, LARGEST };

    for (u16 i = 0; i < sizeof(source); i++)
        source[i] = pattern(i);

    for (u16 n = 0; n < sizeof(lengths) / sizeof(lengths[0]); n++)
    {
        const u16 len = lengths[n];

        for (u16 to = GUARD; to < GUARD + 4; to++)
        {
            begin(1000);
            clear();
            memset(target + to, 0x5C, len);
            check(region(to, len, 0, 0x5C));

            for (u16 from = 0; from < 4; from++)
            {
                begin(2000);
                clear();
                memcpy(target + to, source + from, len);
                check(region(to, len, from, -1));
            }
        }
        SYS_doVBlankProcess();
        fixtureFrames++;
    }

    for (u16 len = 0; len <= 40; len++)
    {
        bool ok = TRUE;

        begin(3000);
        clear();
        memsetU16((u16*) (target + GUARD), 0x1234, len);
        for (u16 i = 0; i < 48; i++)
            ok &= ((u16*) (target + GUARD))[i] == ((i < len) ? 0x1234 : 0xAAAA);
        check(ok);

        clear();
        memsetU32((u32*) (target + GUARD), 0x89ABCDEF, len);
        ok = TRUE;
        for (u16 i = 0; i < 48; i++)
            ok &= ((u32*) (target + GUARD))[i] == ((i < len) ? 0x89ABCDEF : 0xAAAAAAAA);
        check(ok);
    }

    /* memcmp: the sign of the first different byte, as unsigned */
    begin(4000);
    for (u16 at = 0; at < 20; at++)
    {
        for (u16 i = 0; i < 32; i++)
            source[i] = target[i] = 0x70 + i;
        check(memcmp(source, target, 20) == 0);
        target[at] = 0xF0;
        check(memcmp(source, target, 20) < 0);
        check(memcmp(target, source, 20) > 0);
        check(memcmp(source, target, at) == 0);
    }
}

/* reference conversion, base 10 or 16 */
static u16 toText(u32 value, u16 base, u16 minsize, char *text)
{
    char digits[34];
    u16 count = 0;

    do
    {
        digits[count++] = "0123456789ABCDEF"[value % base];
        value /= base;
    }
    while (value);
    while (count < minsize)
        digits[count++] = '0';

    for (u16 i = 0; i < count; i++)
        text[i] = digits[count - 1 - i];
    text[count] = 0;

    return count;
}

static bool same(const char *a, const char *b)
{
    while (*a && (*a == *b))
    {
        a++;
        b++;
    }
    return *a == *b;
}

static void number(u32 value, u16 minsize)
{
    char expected[40], found[40];
    u16 len;

    begin(5000);
    len = toText(value, 10, minsize, expected);
    check((uintToStr(value, found, minsize) == len) && same(found, expected));

    begin(5100);
    len = toText(value, 16, minsize, expected);
    check((intToHex(value, found, minsize) == len) && same(found, expected));

    begin(5200);
    len = toText(value, 10, minsize, expected + 1) + 1;
    expected[0] = '-';
    if (value)
        check((intToStr(-(s32) value, found, minsize) == len) && same(found, expected));
    else
        check((intToStr(0, found, minsize) == len - 1) && same(found, expected + 1));
}

static void strings(void)
{
    static const u32 edges[] = { 0, 1, 9, 10, 99, 100, 999, 1000, 9999, 10000, 10001,
                                 65535, 65536, 99999999, 100000000, 499999999, 500000000 };
    char a[48], b[48];

    for (u16 i = 0; i < sizeof(edges) / sizeof(edges[0]); i++)
        for (u16 minsize = 1; minsize <= 9; minsize += 4)
            number(edges[i], minsize);
    for (u16 i = 0; i < 200; i++)
        number(value32() % (500000001 >> (i % 20)), 1 + (i % 3));

    begin(6000);
    for (u16 len = 0; len < 24; len++)
    {
        for (u16 i = 0; i < len; i++)
            a[i] = b[i] = 'a' + i;
        a[len] = b[len] = 0;
        check(strlen(a) == len);
        check(strnlen(a, 8) == min(len, 8));
        check(strcmp(a, b) == 0);
        b[len] = 'z';
        b[len + 1] = 0;
        check(strcmp(a, b) < 0);
        check(strcmp(b, a) > 0);
    }

    /* bytes are compared as unsigned, also when they differ by 128 or more */
    begin(6500);
    check(strcmp("\xF0", "\x01") > 0);
    check(strcmp("\x01", "\xF0") < 0);
    check(strcmp("a", "b") == -1);

    begin(7000);
    sprintf(a, "%d %d %u", -1234, 0, 56789);
    check(same(a, "-1234 0 56789"));
    sprintf(a, "%x %X", 0xbeef, 0xbeef);
    check(same(a, "beef BEEF"));
    sprintf(a, "[%5d][%05d][%-5d]", 42, 42, 42);
    check(same(a, "[   42][00042][42   ]"));
    sprintf(a, "%s-%c%c %%", "SGDK", 'o', 'k');
    check(same(a, "SGDK-ok %"));
    sprintf(a, "%ld %lu", -100000L, 100000UL);
    check(same(a, "-100000 100000"));
}

static void arithmetic(void)
{
    for (u16 i = 0; i < 400; i++)
    {
        const u32 a = value32();
        const u16 b = (value32() >> (i % 16)) | 1;
        const s16 c = (s16) b;
        /* a dividend whose quotient fits in 16 bits */
        const u32 n = a % ((u32) b << 16);
        const s32 m = (s32) (a % ((u32) (c < 0 ? -c : c) << 14)) - (1 << 13);

        begin(8000);
        check(mulu(a, b) == (u32) (u16) a * b);
        check(muls(a, c) == (s32) (s16) a * c);
        check(divu(n, b) == n / b);
        check(modu(n, b) == n % b);
        check(divmodu(n, b) == (((n % b) << 16) | (n / b)));
        check(divs(m, c) == (s16) (m / c));
        check(mods(m, c) == (s16) (m % c));
        check(divmods(m, c) == (s32) (((u32) (u16) (m % c) << 16) | (u16) (m / c)));

        begin(9000);
        const u16 r = i % 16;
        const u16 w = a;
        check(rol16(w, r) == (u16) ((w << r) | (w >> ((16 - r) & 15))));
        check(ror16(w, r) == (u16) ((w >> r) | (w << ((16 - r) & 15))));
        check(rol32(a, r) == ((a << r) | (a >> ((32 - r) & 31))));
        check(ror32(a, r) == ((a >> r) | (a << ((32 - r) & 31))));
    }

    SYS_doVBlankProcess();
    fixtureFrames++;

    /* BCD: one decimal digit in each 4 bits */
    begin(10000);
    for (u16 i = 0; i < 200; i++)
    {
        const u16 small = (i < 8) ? (u16[]) { 0, 9, 10, 99, 100, 9999, 10000, 65535 }[i]
                                  : (u16) value32();
        const u32 large = value32() % 100000000;
        u32 bcd = 0, value = small;

        for (u16 shift = 0; value; shift += 4, value /= 10)
            bcd |= (value % 10) << shift;
        check(u16ToBCD(small) == bcd);

        bcd = 0;
        value = large;
        for (u16 shift = 0; value; shift += 4, value /= 10)
            bcd |= (value % 10) << shift;
        check(u32ToBCD(large) == bcd);
    }

    begin(11000);
    for (u16 bit = 2; bit < 31; bit++)
    {
        const u32 p = 1UL << bit;

        check(getNextPow2(p - 1 - (bit > 2)) == p);
        check(getNextPow2(p + 1) == p << 1);
        check(getLog2(p) == bit);
        check(getLog2(p + 1) == bit);
        check(getLog2(p - 1) == bit - 1);
    }
}

#define SORTED  64

#define SORT_TEST(type)                                                     \
    do                                                                      \
    {                                                                       \
        static type data[SORTED + 1];                                       \
        for (u16 len = 1; len <= SORTED; len += 7)                          \
        {                                                                   \
            u32 sum = 0, mix = 0;                                           \
            bool ordered = TRUE;                                            \
            for (u16 i = 0; i < len; i++)                                   \
            {                                                               \
                data[i] = value32() >> (len % 3);                           \
                sum += (u32) data[i];                                       \
                mix ^= (u32) data[i];                                       \
            }                                                               \
            data[len] = 0x5A;                                               \
            qsort_##type(data, 0, len - 1);                                 \
            for (u16 i = 0; i < len; i++)                                   \
            {                                                               \
                sum -= (u32) data[i];                                       \
                mix ^= (u32) data[i];                                       \
                if (i && (data[i - 1] > data[i]))                           \
                    ordered = FALSE;                                        \
            }                                                               \
            check(ordered && !sum && !mix && (data[len] == 0x5A));          \
        }                                                                   \
    }                                                                       \
    while (0)

static void sorting(void)
{
    begin(12000);
    SORT_TEST(u8);
    SORT_TEST(s8);
    SORT_TEST(u16);
    SORT_TEST(s16);
    SORT_TEST(u32);
    SORT_TEST(s32);
}

int main(bool hardReset)
{
    memory();
    strings();
    arithmetic();
    sorting();
    heapChecks();
    textChecks();
    extraChecks();

    char result[40];

    sprintf(result, "CHECKS %u FAILED %u FIRST %u", fixtureChecks, fixtureFailures,
            fixtureFirstFailure);
    VDP_drawText(result, 2, 12);
    fixtureDone = TRUE;

    while (TRUE)
    {
        fixtureFrames++;
        SYS_doVBlankProcess();
    }

    return 0;
}
