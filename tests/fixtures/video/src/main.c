/*
 * Checks of the DMA, VDP, palette and VRAM functions, run on the 68000. Results
 * are read back from VRAM and CRAM and compared with values computed here.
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

/* pseudo random values which do not come from the library */
static u32 state = 0x2545F491;

static u16 value16(void)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

/* VRAM which no plane, table or font of the default layout uses */
#define SCRATCH     0x2000
#define FAR_SCRATCH 0x8000
#define WORDS       64

static u16 words[WORDS];

static u16 readVRam(u16 addr)
{
    VDP_setAutoInc(2);
    *((vu32*) VDP_CTRL_PORT) = VDP_READ_VRAM_ADDR((u32) addr);
    return *((vu16*) VDP_DATA_PORT);
}

static void writeVRam(u16 addr, u16 value)
{
    VDP_setAutoInc(2);
    *((vu32*) VDP_CTRL_PORT) = VDP_WRITE_VRAM_ADDR((u32) addr);
    *((vu16*) VDP_DATA_PORT) = value;
}

static void paint(u16 addr, u16 count, u16 value)
{
    for (u16 i = 0; i < count; i++)
        writeVRam(addr + i * 2, value);
}

static bool painted(u16 addr, u16 count, u16 value)
{
    for (u16 i = 0; i < count; i++)
        if (readVRam(addr + i * 2) != value)
            return FALSE;
    return TRUE;
}

static bool holds(u16 addr, const u16 *expected, u16 count, u16 step)
{
    for (u16 i = 0; i < count; i++)
        if (readVRam(addr + i * step) != expected[i])
            return FALSE;
    return TRUE;
}

static void transfers(void)
{
    static const u16 lengths[] = { 1, 2, 3, 15, 16, 17, 63 };

    for (u16 i = 0; i < WORDS; i++)
        words[i] = 0x1000 + i * 3;

    begin(1000);
    for (u16 n = 0; n < sizeof(lengths) / sizeof(lengths[0]); n++)
        for (TransferMethod tm = CPU; tm <= DMA_QUEUE_COPY; tm++)
            for (u16 step = 2; step <= 4; step += 2)
            {
                const u16 len = lengths[n];

                paint(SCRATCH - 2, 2 * WORDS, 0xAAAA);
                check(DMA_transfer(tm, DMA_VRAM, words, SCRATCH, len, step));
                DMA_flushQueue();
                VDP_waitDMACompletion();
                check(holds(SCRATCH, words, len, step));
                check(readVRam(SCRATCH - 2) == 0xAAAA);
                check(readVRam(SCRATCH + len * step) == 0xAAAA);
            }

    /* fill: exactly len bytes, for an even address and an even length */
    begin(2000);
    for (u16 offset = 0; offset < 4; offset += 2)
        for (u16 len = 2; len <= 12; len += 2)
        {
            bool ok = TRUE;

            paint(SCRATCH, 16, 0xAAAA);
            DMA_doVRamFill(SCRATCH + 4 + offset, len, 0x5C, 1);
            VDP_waitDMACompletion();
            for (u16 i = 0; i < 32; i++)
            {
                const u16 word = readVRam(SCRATCH + (i & ~1));
                const u8 byte = (i & 1) ? word : word >> 8;
                const bool inside = (i >= 4 + offset) && (i < 4 + offset + len);

                ok &= byte == (inside ? 0x5C : 0xAA);
            }
            check(ok);
        }

    begin(3000);
    paint(SCRATCH, WORDS, 0xAAAA);
    for (u16 i = 0; i < 8; i++)
        writeVRam(SCRATCH + i * 2, words[i]);
    DMA_doVRamCopy(SCRATCH, SCRATCH + 64, 16, 1);
    VDP_waitDMACompletion();
    check(holds(SCRATCH + 64, words, 8, 2));
    check(readVRam(SCRATCH + 64 + 16) == 0xAAAA);
}

/* With ignore over capacity, a transfer which was refused is not done. */
static void capacity(void)
{
    DMA_setIgnoreOverCapacity(TRUE);
    DMA_setMaxTransferSize(64);

    /* the first transfer alone is over the capacity */
    begin(4000);
    paint(SCRATCH, WORDS, 0xAAAA);
    paint(FAR_SCRATCH, 8, 0xAAAA);
    check(!DMA_queueDma(DMA_VRAM, words, SCRATCH, 64, 2));
    check(!DMA_queueDma(DMA_VRAM, words, FAR_SCRATCH, 8, 2));
    DMA_flushQueue();
    VDP_waitDMACompletion();
    check(painted(SCRATCH, WORDS, 0xAAAA));
    check(painted(FAR_SCRATCH, 8, 0xAAAA));

    /* a later transfer is over the capacity */
    begin(4100);
    paint(SCRATCH, WORDS, 0xAAAA);
    paint(FAR_SCRATCH, 8, 0xAAAA);
    check(DMA_queueDma(DMA_VRAM, words, SCRATCH, 16, 2));
    check(!DMA_queueDma(DMA_VRAM, words, FAR_SCRATCH, 32, 2));
    DMA_flushQueue();
    VDP_waitDMACompletion();
    check(holds(SCRATCH, words, 16, 2));
    check(painted(FAR_SCRATCH, 8, 0xAAAA));

    DMA_setIgnoreOverCapacity(FALSE);
    DMA_setMaxTransferSize(0);
}

/* A transfer of no words writes nothing. */
static void empty(void)
{
    begin(5000);
    paint(FAR_SCRATCH, WORDS, 0xAAAA);

    DMA_queueDma(DMA_VRAM, words, SCRATCH, 0, 2);
    DMA_flushQueue();
    VDP_waitDMACompletion();
    check(painted(FAR_SCRATCH, WORDS, 0xAAAA));

    paint(FAR_SCRATCH, WORDS, 0xAAAA);
    DMA_doDma(DMA_VRAM, words, SCRATCH, 0, 2);
    VDP_waitDMACompletion();
    check(painted(FAR_SCRATCH, WORDS, 0xAAAA));

    paint(FAR_SCRATCH, WORDS, 0xAAAA);
    VDP_drawTextEx(BG_A, "", 0, 0, 0, DMA_QUEUE);
    DMA_flushQueue();
    VDP_waitDMACompletion();
    check(painted(FAR_SCRATCH, WORDS, 0xAAAA));

    paint(FAR_SCRATCH, WORDS, 0xAAAA);
    VDP_setTileMapDataColumn(BG_A, words, 0, 0, 0, 1, DMA_QUEUE);
    DMA_flushQueue();
    VDP_waitDMACompletion();
    check(painted(FAR_SCRATCH, WORDS, 0xAAAA));
}

/* cell (x, y) of BG_B */
static u16 cell(u16 x, u16 y)
{
    return readVRam(VDP_getPlaneAddress(BG_B, x, y));
}

#define MAP_W   24
#define MAP_H   24
#define BASE    TILE_ATTR_FULL(PAL1, TRUE, FALSE, TRUE, 100)

static u16 map[MAP_W * MAP_H];

/* a rectangle of the map at (x, y), wrapping in the plane */
static bool drawn(u16 x, u16 y, u16 w, u16 h, bool based)
{
    for (u16 row = 0; row < h; row++)
        for (u16 column = 0; column < w; column++)
        {
            u16 expected = map[row * MAP_W + column];

            if (based)
                expected = (BASE & 0x9800) | (expected + (BASE & 0x67FF));
            if (cell(x + column, y + row) != expected)
                return FALSE;
        }
    return TRUE;
}

static void maps(void)
{
    for (u16 i = 0; i < MAP_W * MAP_H; i++)
        map[i] = (value16() & 0x1FF);

    /* wide rectangles go by rows, narrow ones by columns */
    static const u16 rects[][4] =
    {
        { 0, 0, 20, 4 }, { 54, 30, 20, 4 }, { 3, 2, 4, 20 }, { 62, 25, 4, 20 }, { 1, 1, 1, 1 }
    };

    for (u16 r = 0; r < sizeof(rects) / sizeof(rects[0]); r++)
        for (TransferMethod tm = CPU; tm <= DMA_QUEUE_COPY; tm++)
        {
            const u16 *q = rects[r];

            begin(6000 + r * 100);
            VDP_clearPlane(BG_B, TRUE);
            VDP_setTileMapDataRect(BG_B, map, q[0], q[1], q[2], q[3], MAP_W, tm);
            DMA_flushQueue();
            VDP_waitDMACompletion();
            check(drawn(q[0], q[1], q[2], q[3], FALSE));
            check(cell(q[0] + q[2], q[1]) == 0);
            check(cell(q[0], q[1] + q[3]) == 0);

            VDP_clearPlane(BG_B, TRUE);
            VDP_setTileMapDataRectEx(BG_B, map, BASE, q[0], q[1], q[2], q[3], MAP_W, tm);
            DMA_flushQueue();
            VDP_waitDMACompletion();
            check(drawn(q[0], q[1], q[2], q[3], TRUE));
            check(cell(q[0] + q[2], q[1]) == 0);
            check(cell(q[0], q[1] + q[3]) == 0);
        }

    /* DMA of more than 16 cells without room in the temporary buffer */
    begin(7000);
    const u16 buffer = DMA_getBufferSize() / 2;
    check(DMA_allocateTemp(buffer) != NULL);
    VDP_clearPlane(BG_B, TRUE);
    VDP_setTileMapDataRectEx(BG_B, map, BASE, 0, 0, 20, 1, MAP_W, DMA);
    VDP_waitDMACompletion();
    check(drawn(0, 0, 20, 1, TRUE));
    check(DMA_allocateTemp(1) == NULL);

    VDP_clearPlane(BG_B, TRUE);
    VDP_setTileMapDataColumn(BG_B, map, 5, 0, 20, MAP_W, DMA);
    VDP_waitDMACompletion();
    bool ok = TRUE;
    for (u16 i = 0; i < 20; i++)
        ok &= cell(5, i) == map[i * MAP_W];
    check(ok);

    VDP_clearPlane(BG_B, TRUE);
    VDP_setTileMapDataColumnEx(BG_B, map, BASE, 6, 0, 20, MAP_W, DMA);
    VDP_waitDMACompletion();
    ok = TRUE;
    for (u16 i = 0; i < 20; i++)
        ok &= cell(6, i) == ((BASE & 0x9800) | (map[i * MAP_W] + (BASE & 0x67FF)));
    check(ok);
    DMA_releaseTemp(buffer);
    VDP_clearPlane(BG_B, TRUE);
}

#define REGION_START    32
#define REGION_SIZE     200
#define BLOCKS          24

static void regions(void)
{
    static u8 used[REGION_SIZE];
    static s16 blockAt[BLOCKS];
    static u16 blockSize[BLOCKS];
    VRAMRegion region;

    VRAM_createRegion(&region, REGION_START, REGION_SIZE);
    memset(used, 0, sizeof(used));
    memset(blockSize, 0, sizeof(blockSize));

    for (u16 step = 0; step < 600; step++)
    {
        const u16 b = value16() % BLOCKS;

        begin(8000);
        if (blockSize[b])
        {
            VRAM_free(&region, blockAt[b]);
            memset(used + (blockAt[b] - REGION_START), 0, blockSize[b]);
            blockSize[b] = 0;
        }
        else
        {
            const u16 size = 1 + (value16() % 40);
            u16 run = 0, largest = 0;

            for (u16 i = 0; i < REGION_SIZE; i++)
            {
                run = used[i] ? 0 : run + 1;
                if (run > largest)
                    largest = run;
            }

            const s16 at = VRAM_alloc(&region, size);

            /* allocation fails only when no free run is large enough */
            check((at >= 0) == (largest >= size));
            if (at >= 0)
            {
                const u16 first = at - REGION_START;
                bool free = (at >= REGION_START) && (first + size <= REGION_SIZE);

                for (u16 i = 0; free && (i < size); i++)
                    free = !used[first + i];
                check(free);
                if (free)
                {
                    memset(used + first, 1, size);
                    blockAt[b] = at;
                    blockSize[b] = size;
                }
            }
        }

        u16 count = 0;
        for (u16 i = 0; i < REGION_SIZE; i++)
            count += used[i];
        check(VRAM_getAllocated(&region) == count);
        check(VRAM_getFree(&region) == REGION_SIZE - count);

        u16 run = 0, largest = 0;
        for (u16 i = 0; i < REGION_SIZE; i++)
        {
            run = used[i] ? 0 : run + 1;
            if (run > largest)
                largest = run;
        }
        check(VRAM_getLargestFreeBlock(&region) == largest);
    }

    begin(8500);
    VRAM_clearRegion(&region);
    check(VRAM_getFree(&region) == REGION_SIZE);
    check(VRAM_alloc(&region, REGION_SIZE) == REGION_START);
    check(VRAM_alloc(&region, 1) == -1);
    VRAM_releaseRegion(&region);
}

/* number of sprites of the link chain which starts at index */
static u16 chain(u16 index, u8 *seen)
{
    u16 count = 0;

    do
    {
        if (seen[index])
            return 0;
        seen[index] = TRUE;
        count++;
        index = vdpSpriteCache[index].link;
    }
    while (index);

    return count;
}

static void sprites(void)
{
    static u8 seen[SAT_MAX_SIZE];

    begin(9000);
    VDP_resetSprites();
    const s16 a = VDP_allocateSprites(5);
    const s16 b = VDP_allocateSprites(3);
    check((a >= 0) && (b >= 0));
    check(VDP_getAvailableSprites() == SAT_MAX_SIZE - 8);
    memset(seen, 0, sizeof(seen));
    check(chain(a, seen) == 5);
    check(chain(b, seen) == 3);
    VDP_releaseSprites(a, 5);
    check(VDP_getAvailableSprites() == SAT_MAX_SIZE - 3);
    check(VDP_refreshHighestAllocatedSpriteIndex() == 7);
    VDP_releaseSprites(b, 3);
    check(VDP_refreshHighestAllocatedSpriteIndex() == -1);
    VDP_allocateSprites(3);
    check(VDP_allocateSprites(SAT_MAX_SIZE - 2) == -1);
    check(VDP_getAvailableSprites() == SAT_MAX_SIZE - 3);

    /* no sprite asked or released */
    check(VDP_allocateSprites(0) == -1);
    check(VDP_getAvailableSprites() == SAT_MAX_SIZE - 3);
    VDP_releaseSprites(b, 0);
    check(VDP_getAvailableSprites() == SAT_MAX_SIZE - 3);
    VDP_resetSprites();
}

/* a fade ends on the destination colors, whatever its number of frames */
static void fades(void)
{
    static const u16 frames[] =
    {
        1, 2, 7, 30, 60, 127, 128,
        129, 200, 300, 600, 1000, 2000
    };
    static u16 from[16], to[16];

    for (u16 i = 0; i < 16; i++)
    {
        from[i] = value16() & 0x0EEE;
        to[i] = value16() & 0x0EEE;
    }
    from[0] = 0x0EEE;
    to[0] = 0x0000;
    from[1] = 0x0000;
    to[1] = 0x0EEE;

    for (u16 n = 0; n < sizeof(frames) / sizeof(frames[0]); n++)
    {
        u16 steps = 0;
        u16 final[16];
        bool more;

        begin(10000 + n * 10);
        check(PAL_initFade(0, 15, from, to, frames[n]));
        DMA_flushQueue();
        PAL_getColors(0, final, 16);
        check(memcmp(final, from, sizeof(from)) == 0);

        do
        {
            more = PAL_doFadeStep();
            DMA_flushQueue();
            steps++;
        }
        while (more);
        check(steps == frames[n]);
        VDP_waitDMACompletion();
        PAL_getColors(0, final, 16);
        check(memcmp(final, to, sizeof(to)) == 0);
    }
}

int main(bool hardReset)
{
    DMA_setAutoFlush(FALSE);

    transfers();
    capacity();
    maps();
    regions();
    sprites();
    fades();
    empty();

    /* the screen is drawn again, whatever the checks did to VRAM */
    VDP_resetScreen();
    VDP_clearPlane(BG_A, TRUE);
    VDP_clearPlane(BG_B, TRUE);
    DMA_setAutoFlush(TRUE);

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
