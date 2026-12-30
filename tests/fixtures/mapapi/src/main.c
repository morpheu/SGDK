/*
 * Checks of the map functions: scrolling on a plane 32 tiles wide, and a full
 * transfer buffer.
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

/* a map of 4x4 blocks, so 32x32 metatiles, with tiles which tell them apart */
static u16 metaTiles[64 * 4];
static u8 blocks[4 * 64];
static u8 blockIndexes[4 * 4];
static u16 blockRowOffsets[4] = { 0, 4, 8, 12 };

static MapDefinition level = { 4, 4, 4, 0, 64, 4, metaTiles, blocks, blockIndexes, blockRowOffsets };

static void buildLevel(void)
{
    for (u16 i = 0; i < 64 * 4; i++)
        metaTiles[i] = 0x100 + i;
    for (u16 i = 0; i < 4 * 64; i++)
        blocks[i] = ((i & 7) + ((i >> 3) & 7) * 8 + (i >> 6) * 17) & 63;
    for (u16 i = 0; i < 4 * 4; i++)
        blockIndexes[i] = ((i & 3) + (i >> 2)) & 3;
}

static u16 readVRAM(u16 address)
{
    VDP_setAutoInc(2);
    *((vu32*) VDP_CTRL_PORT) = VDP_READ_VRAM_ADDR(address);
    return *((vu16*) VDP_DATA_PORT);
}

static u16 planeTile(u16 x, u16 y)
{
    return readVRAM(VDP_BG_A + ((((y & (planeHeight - 1)) * planeWidth) + (x & (planeWidth - 1))) * 2));
}

/* the 32 columns and 28 rows from the camera position show the map */
static bool shows(Map* map, u16 cameraX, u16 cameraY)
{
    for (u16 y = cameraY / 8; y < (cameraY / 8) + 28; y++)
        for (u16 x = cameraX / 8; x < (cameraX / 8) + 32; x++)
            if (planeTile(x, y) != MAP_getTile(map, x, y))
                return FALSE;

    return TRUE;
}

static void scrollCheck(Map* map, u16 x, u16 y)
{
    MAP_scrollTo(map, x, y);
    SYS_doVBlankProcess();
    check(shows(map, x, y));
}

static void testNarrowPlane(void)
{
    begin(100);
    VDP_setPlaneSize(32, 64, TRUE);

    Map* map = MAP_create(&level, BG_A, 0);

    check(map != NULL);
    /* the full update starts 12 metatiles into the plane */
    scrollCheck(map, 192, 0);
    scrollCheck(map, 208, 0);
    scrollCheck(map, 224, 0);
    scrollCheck(map, 208, 0);
    scrollCheck(map, 208, 16);
    scrollCheck(map, 208, 64);
    MAP_release(map);
}

static void testFullBuffer(void)
{
    begin(200);
    VDP_setPlaneSize(64, 32, TRUE);
    VDP_clearPlane(BG_A, TRUE);

    Map* map = MAP_create(&level, BG_A, 0);

    scrollCheck(map, 0, 0);

    const u16 words = DMA_getBufferSize() / 2;
    u16 before[32];
    bool same = TRUE;

    /* one metatile to the right draws the metatile column 21 */
    for (u16 y = 0; y < 32; y++)
        before[y] = planeTile(42, y);
    check(DMA_allocateTemp(words) != NULL);
    MAP_scrollTo(map, 16, 0);
    DMA_releaseTemp(words);
    SYS_doVBlankProcess();
    for (u16 y = 0; y < 32; y++)
        if (planeTile(42, y) != before[y])
            same = FALSE;
    check(same);
    MAP_release(map);
}

int main(bool hardReset)
{
    buildLevel();
    testNarrowPlane();
    testFullBuffer();
    fixtureDone = 1;

    VDP_setPlaneSize(64, 32, TRUE);
    VDP_clearPlane(BG_A, TRUE);

    char text[41];
    sprintf(text, "CHECKS %u FAILED %u FIRST %u", fixtureChecks, fixtureFailures, fixtureFirstFailure);
    VDP_setHorizontalScroll(BG_A, 0);
    VDP_setVerticalScroll(BG_A, 0);
    VDP_drawText(text, 1, 1);

    while (TRUE)
    {
        fixtureFrames++;
        SYS_doVBlankProcess();
    }

    return 0;
}
