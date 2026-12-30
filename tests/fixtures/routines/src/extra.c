/*
 * Trigonometry, 3D transforms, random numbers, resource allocation and the
 * stack used by the sorting functions.
 */
#include "checks.h"

static void angles(void)
{
    /* cos(a) is sin(a + 90), also when that sum does not fit in a fix16 */
    begin(18000);
    static const s16 degrees[] = { 0, 30, 60, 90, 180, 270, 359, 421, 423, 430, 500, -90, -430 };
    for (u16 i = 0; i < sizeof(degrees) / sizeof(degrees[0]); i++)
    {
        volatile fix16 angle = FIX16(degrees[i]);
        volatile fix16 same = FIX16((degrees[i] + 720) % 360);

        check(F16_cos(angle) == F16_cos(same));
        check(F32_cos(angle) == F32_cos(same));
        check(F16_sin(angle) == F16_sin(same));
    }
}

static bool sameMatrix(const M3f16 *a, const M3f16 *b)
{
    return (a->a.x == b->a.x) && (a->a.y == b->a.y) && (a->a.z == b->a.z) &&
           (a->b.x == b->b.x) && (a->b.y == b->b.y) && (a->b.z == b->b.z) &&
           (a->c.x == b->c.x) && (a->c.y == b->c.y) && (a->c.z == b->c.z);
}

/* a result transformation which was never built keeps what was combined in it */
static void transforms(void)
{
    static Transformation3D left, right, result;
    static Translation3D leftT, rightT, resultT;
    static Rotation3D leftR, rightR, resultR;
    V3f16 source = { FIX16(1), FIX16(2), FIX16(3) };
    V3f16 expected, found;

    M3D_reset();
    M3D_setTransform(&left, &leftT, &leftR);
    M3D_setTransform(&right, &rightT, &rightR);
    M3D_setRotation(&left, FIX16(0), FIX16(0), FIX16(90));

    for (u16 lights = 0; lights < 2; lights++)
    {
        begin(19000 + lights * 20);
        M3D_setLightEnabled(lights);

        /* the right one does nothing, so the result is the left one */
        M3D_setTransform(&result, &resultT, &resultR);
        result.rebuildMat = 1;
        M3D_combineTransform(&left, &right, &result);
        M3D_rotate(&result, &source, &found, 1);
        M3D_rotate(&left, &source, &expected, 1);
        check((found.x == expected.x) && (found.y == expected.y) && (found.z == expected.z));
        check(sameMatrix(&result.mat, &left.mat));

        Translation3D move = { FIX16(5), FIX16(0), FIX16(0) };

        result.rebuildMat = 1;
        M3D_combineTranslationLeft(&move, &left, &result);
        M3D_rotate(&result, &source, &found, 1);
        check(sameMatrix(&result.mat, &left.mat) && (found.x == expected.x));

        result.rebuildMat = 1;
        M3D_combineTranslationRight(&left, &move, &result);
        M3D_rotate(&result, &source, &found, 1);
        check(sameMatrix(&result.mat, &left.mat) && (found.x == expected.x));
    }

    M3D_setLightEnabled(FALSE);
}

static u16 next(u16 x)
{
    x ^= x >> 5;
    x ^= x << 9;
    x ^= x >> 7;
    return x;
}

static void randomNumbers(void)
{
    /* the same seed gives the same series as before */
    begin(20000);
    setRandomSeed(1234);
    u16 reference = 1234 ^ 0xD94B;
    for (u16 i = 0; i < 20; i++)
    {
        reference = next(reference);
        check(random() == reference);
    }

    /* no seed leaves the generator on zero or on a series of a few values:
     * 0 never changes, and the 7 values from 10213 only give each other */
    begin(20100);
    u16 state = 10213;
    for (u16 n = 0; n < 8; n++)
    {
        setRandomSeed(((n < 7) ? state : 0) ^ 0xD94B);
        const u16 first = random();
        for (u16 i = 0; i < 6; i++)
            random();
        check(random() != first);
        if (n < 7)
            state = next(state);
    }
    check(state == 10213);
}

static void resources(void)
{
    const u16 initialFree = MEM_getFree();

    begin(21000);
    void *p = allocateTileMapEx(40, 28);
    check(p != NULL);
    MEM_free(p);

    /* more than 64 KB */
    check(allocateTileMapEx(256, 256) == NULL);
    check(allocateTileMapEx(0xFFFF, 0xFFFF) == NULL);
    check(allocateTileSetEx(2048) == NULL);
    check(allocateBitmapEx(512, 256) == NULL);

    static const MapDefinition huge = { .w = 100, .h = 100, .hp = 100,
                                        .compression = 0x0111,
                                        .numMetaTile = 300, .numBlock = 1100 };
    check(allocateMap(&huge) == NULL);

    MEM_pack();
    check(MEM_getFree() == initialFree);
}

#define SORTED      600

/* sorting must not need more stack than there is */
static void sortingDepth(void)
{
    /* a block right below the stack */
    u16 *canary = MEM_allocAt(MEMORY_HIGH - 1100, 1000);
    u16 *data = MEM_alloc(SORTED * 2);

    begin(22000);
    check(canary && data);

    for (u16 order = 0; order < 3; order++)
    {
        for (u16 i = 0; i < 500; i++)
            canary[i] = 0xC0DE;
        for (u16 i = 0; i < SORTED; i++)
            data[i] = (order == 0) ? i : (order == 1) ? SORTED - i : 7;

        qsort_u16(data, 0, SORTED - 1);

        bool intact = TRUE, ordered = TRUE;
        for (u16 i = 0; i < 500; i++)
            intact &= canary[i] == 0xC0DE;
        for (u16 i = 1; i < SORTED; i++)
            ordered &= data[i - 1] <= data[i];
        check(intact);
        check(ordered);
    }

    MEM_free(data);
    MEM_free(canary);
    MEM_pack();
}

void extraChecks(void)
{
    angles();
    transforms();
    randomNumbers();
    SYS_doVBlankProcess();
    fixtureFrames++;
    resources();
    sortingDepth();
}
