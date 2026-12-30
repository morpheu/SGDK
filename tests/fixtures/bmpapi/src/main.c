/*
 * Checks of the bitmap functions: pixels, lines against a reference in C,
 * polygons against their outline, and empty requests.
 *
 * Each group has a base number. fixtureFirstFailure is the number of the first
 * check which failed, and fixtureChecks the number of checks which ran.
 */
#include <genesis.h>

volatile u32 fixtureFrames;
volatile u16 fixtureDone;
volatile u16 fixtureChecks;
volatile u16 fixtureFailures;
volatile u16 fixtureFirstFailure;
/* number of the line or polygon which failed first */
volatile u16 fixtureCase;

#define BUFFER_SIZE     (BMP_PITCH * BMP_HEIGHT)

static u16 group;
static u16 item;

static void begin(u16 base)
{
    group = base;
    item = 0;
}

static void check(bool ok)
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

static u32 seed = 1;

/* a value from min to max, the same on each run */
static s16 pick(s16 min, s16 max)
{
    seed = (seed * 1103515245) + 12345;
    return min + (s16) ((seed >> 16) % (u16) (max - min + 1));
}

static u8* buffer(void)
{
    return BMP_getWritePointer(0, 0);
}

static bool equal(const u8* first, const u8* second)
{
    const u32* a = (const u32*) first;
    const u32* b = (const u32*) second;

    for (u16 i = 0; i < BUFFER_SIZE / 4; i++)
        if (a[i] != b[i])
            return FALSE;

    return TRUE;
}

static bool blank(void)
{
    const u32* p = (const u32*) buffer();

    for (u16 i = 0; i < BUFFER_SIZE / 4; i++)
        if (p[i])
            return FALSE;

    return TRUE;
}

static void testPixels(void)
{
    begin(100);
    BMP_clear();

    /* the left pixel of a byte is in the high nibble */
    BMP_setPixel(10, 5, 0x33);
    BMP_setPixel(11, 5, 0x55);
    check(*BMP_getWritePointer(10, 5) == 0x35);
    check(BMP_getPixel(10, 5) == 3);
    check(BMP_getPixel(11, 5) == 5);
    BMP_setPixelFast(20, 6, 0x77);
    check(BMP_getPixelFast(20, 6) == 7);
    check(BMP_getPixelFast(21, 6) == 0);
    check(BMP_getPixel(256, 0) == 0);
}

static void referenceLine(u8* dest, const Line* l)
{
    s16 x = l->pt1.x;
    s16 dx = l->pt2.x - x;
    s16 dy = l->pt2.y - l->pt1.y;
    s16 stepX = 1;
    s16 stepY = BMP_PITCH;
    u8* row = dest + (l->pt1.y * BMP_PITCH);

    if (dx < 0)
    {
        dx = -dx;
        stepX = -1;
    }
    if (dy < 0)
    {
        dy = -dy;
        stepY = -BMP_PITCH;
    }

    const bool steep = dy >= dx;
    s16 delta = (steep ? dy : dx) >> 1;
    s16 count = (steep ? dy : dx) + 1;

    while (count--)
    {
        u8* d = row + (x >> 1);

        if (x & 1) *d = (*d & 0xF0) | (l->col & 0x0F);
        else *d = (*d & 0x0F) | (l->col & 0xF0);

        if (steep)
        {
            row += stepY;
            if ((delta -= dx) < 0)
            {
                x += stepX;
                delta += dy;
            }
        }
        else
        {
            x += stepX;
            if ((delta -= dy) < 0)
            {
                row += stepY;
                delta += dx;
            }
        }
    }
}

static void testLines(void)
{
    begin(200);

    /* the other buffer is free while nothing is flipped, there is no RAM for a third */
    u8* reference = bmp_buffer_read;
    bool same = TRUE;

    for (u16 i = 0; i < 100; i++)
    {
        Line l = { { pick(0, 255), pick(0, 159) }, { pick(0, 255), pick(0, 159) }, 0xAA };

        /* some of them horizontal, vertical or a single pixel */
        if ((i % 10) == 1) l.pt2.y = l.pt1.y;
        if ((i % 10) == 2) l.pt2.x = l.pt1.x;
        if ((i % 10) == 3) l.pt2 = l.pt1;

        BMP_clear();
        memsetU32((u32*) reference, 0, BUFFER_SIZE / 4);
        BMP_drawLine(&l);
        referenceLine(reference, &l);

        if (same && !equal(buffer(), reference))
        {
            same = FALSE;
            fixtureCase = i;
        }
    }
    check(same);
}

/* 16 points around a circle of radius 64, clockwise on the screen */
static const s16 circle[16][2] = {
    { 64, 0 }, { 59, 24 }, { 45, 45 }, { 24, 59 }, { 0, 64 }, { -24, 59 }, { -45, 45 }, { -59, 24 },
    { -64, 0 }, { -59, -24 }, { -45, -45 }, { -24, -59 }, { 0, -64 }, { 24, -59 }, { 45, -45 }, { 59, -24 } };

/* nothing drawn further than a pixel from the box of the points */
static bool insideBox(const Vect2D_s16* pts, u16 num)
{
    s16 minX = 32767, maxX = -32768, minY = 32767, maxY = -32768;

    for (u16 i = 0; i < num; i++)
    {
        if (pts[i].x < minX) minX = pts[i].x;
        if (pts[i].x > maxX) maxX = pts[i].x;
        if (pts[i].y < minY) minY = pts[i].y;
        if (pts[i].y > maxY) maxY = pts[i].y;
    }
    minX = (minX - 1) >> 1;
    maxX = (maxX + 1) >> 1;

    const u32* p = (const u32*) buffer();

    for (s16 y = 0; y < BMP_HEIGHT; y++)
    {
        const bool row = (y >= (minY - 1)) && (y <= (maxY + 1));

        for (s16 x = 0; x < BMP_PITCH; x += 4, p++)
        {
            if (*p == 0)
                continue;

            const u8* bytes = (const u8*) p;

            for (u16 b = 0; b < 4; b++)
                if (bytes[b] && (!row || ((x + b) < minX) || ((x + b) > maxX)))
                    return FALSE;
        }
    }

    return TRUE;
}

/* every pixel which is 2 pixels or more inside of each edge is drawn */
static bool filled(const Vect2D_s16* pts, u16 num)
{
    for (u16 k = 0; k < 300; k++)
    {
        const s16 x = pick(0, 255);
        const s16 y = pick(0, 159);
        bool inside = TRUE;

        for (u16 i = 0; i < num; i++)
        {
            const Vect2D_s16* a = &pts[i];
            const Vect2D_s16* b = &pts[(i + 1 == num) ? 0 : i + 1];
            const s16 dx = b->x - a->x;
            const s16 dy = b->y - a->y;
            const s32 cross = muls(dx, y - a->y) - muls(dy, x - a->x);

            if (cross < (s32) (2 * (abs(dx) + abs(dy))))
            {
                inside = FALSE;
                break;
            }
        }
        if (inside && (BMP_getPixel(x, y) == 0))
            return FALSE;
    }

    return TRUE;
}

static void testPolygons(void)
{
    begin(300);

    bool box = TRUE, full = TRUE, heap = TRUE;
    /* the words around the buffer belong to the heap */
    const u16* before = (const u16*) buffer() - 1;
    const u16* after = (const u16*) (buffer() + BUFFER_SIZE);
    const u16 valueBefore = *before;
    const u16 valueAfter = *after;

    for (u16 i = 0; i < 120; i++)
    {
        Vect2D_s16 pts[8];
        const u16 num = 3 + (i % 4);
        /* a third of them cross the borders of the screen */
        const bool wide = (i % 3) == 0;
        const s16 cx = wide ? pick(-40, 300) : pick(70, 185);
        const s16 cy = wide ? pick(-30, 190) : pick(50, 110);
        const s16 rx = pick(2, 60);
        const s16 ry = pick(2, 45);
        u16 angle = pick(0, 15);

        for (u16 p = 0; p < num; p++)
        {
            pts[p].x = cx + ((circle[angle & 15][0] * rx) >> 6);
            pts[p].y = cy + ((circle[angle & 15][1] * ry) >> 6);
            angle += pick(1, 16 / num);
        }

        BMP_clear();
        BMP_drawPolygon(pts, num, 0xFF);

        if (box && !insideBox(pts, num))
        {
            box = FALSE;
            fixtureCase = i;
        }
        if (full && !filled(pts, num))
        {
            full = FALSE;
            fixtureCase = i;
        }
        heap = heap && (*before == valueBefore) && (*after == valueAfter);
    }
    check(box);
    check(full);
    check(heap);
}

static const Vect2D_u16 oneCoordinate[1] = { { 5, 5 } };
static const Pixel onePixel[1] = { { { 7, 7 }, 0xFF } };

static void testEmptyPixels(void)
{
    begin(400);
    BMP_clear();
    BMP_setPixels_V2D(oneCoordinate, 0xFF, 0);
    check(blank());
    BMP_clear();
    BMP_setPixels(onePixel, 0);
    check(blank());
    BMP_clear();
    BMP_setPixelsFast_V2D(oneCoordinate, 0xFF, 0);
    check(blank());
    BMP_clear();
    BMP_setPixelsFast(onePixel, 0);
    check(blank());
}

static const u8 image[4 * 8] = { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11 };
static const Bitmap bitmap = { COMPRESSION_NONE, 8, 8, NULL, image };

static void testEmptyImage(void)
{
    begin(500);
    BMP_clear();
    check(BMP_drawBitmapScaled(&bitmap, 0, 0, 0, 0, FALSE));
    check(blank());
    check(BMP_drawBitmapScaled(&bitmap, 0, 0, 1, 8, FALSE));
    check(blank());
}

int main(bool hardReset)
{
    BMP_init(FALSE, BG_A, PAL0, FALSE);
    testPixels();
    testLines();
    testPolygons();
    testEmptyPixels();
    testEmptyImage();
    BMP_end();
    fixtureDone = 1;

    char text[41];
    sprintf(text, "CHECKS %u FAILED %u FIRST %u", fixtureChecks, fixtureFailures, fixtureFirstFailure);
    VDP_drawText(text, 1, 1);

    while (TRUE)
    {
        fixtureFrames++;
        SYS_doVBlankProcess();
    }

    return 0;
}
