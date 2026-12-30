/*
 * Checks of the sprite engine: flags, failed VRAM allocations, the
 * size of the sprite table and a tile upload which cannot be queued.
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

/* internal status bit of the sprite engine: tiles not uploaded yet */
#define STATUS_TILES_UPLOAD     0x0004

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

static const u32 blankTiles[16 * 8];

static TileSet tiles1 = { COMPRESSION_NONE, 1, (u32*) blankTiles };
static TileSet tiles4 = { COMPRESSION_NONE, 4, (u32*) blankTiles };
static TileSet tiles12 = { COMPRESSION_NONE, 12, (u32*) blankTiles };
static TileSet tiles16 = { COMPRESSION_NONE, 16, (u32*) blankTiles };
/* never unpacked: the transfer buffer is full each time it is needed */
static TileSet tilesPacked = { COMPRESSION_APLIB, 4, (u32*) blankTiles };

#define PART(x, w)      { 0, 0, SPRITE_SIZE(w, 1), x, x, w }

static AnimationFrame frame4 = { 1, 5, &tiles4, NULL, { PART(0, 4) } };
static AnimationFrame frame4b = { 1, 5, &tiles4, NULL, { PART(0, 4) } };
static AnimationFrame frameShort = { 1, 1, &tiles4, NULL, { PART(0, 4) } };
static AnimationFrame frameShortB = { 1, 1, &tiles4, NULL, { PART(0, 4) } };
static AnimationFrame frame12 = { 1, 5, &tiles12, NULL, { PART(0, 4) } };
static AnimationFrame framePacked = { 1, 5, &tilesPacked, NULL, { PART(0, 4) } };
static AnimationFrame frame16 = { 16, 5, &tiles16, NULL, {
    PART(0, 1), PART(8, 1), PART(16, 1), PART(24, 1), PART(32, 1), PART(40, 1), PART(48, 1), PART(56, 1),
    PART(64, 1), PART(72, 1), PART(80, 1), PART(88, 1), PART(96, 1), PART(104, 1), PART(112, 1), PART(120, 1) } };

static AnimationFrame* frames4[] = { &frame4, &frame4b };
static AnimationFrame* framesShort[] = { &frameShort, &frameShortB };
static AnimationFrame* frames12[] = { &frame12 };
static AnimationFrame* framesPacked[] = { &framePacked };
static AnimationFrame* frames16[] = { &frame16 };

static Animation anim4 = { 2, 0, frames4 };
static Animation animShort = { 2, 0, framesShort };
static Animation anim12 = { 1, 0, frames12 };
static Animation animPacked = { 1, 0, framesPacked };
static Animation anim16 = { 1, 0, frames16 };

static Animation* animations4[] = { &anim4 };
static Animation* animationsShort[] = { &animShort };
static Animation* animations12[] = { &anim12 };
static Animation* animationsPacked[] = { &animPacked };
static Animation* animations16[] = { &anim16 };

static const SpriteDefinition def4 = { 32, 8, NULL, 1, animations4, 4, 1 };
static const SpriteDefinition defShort = { 32, 8, NULL, 1, animationsShort, 4, 1 };
static const SpriteDefinition def12 = { 32, 8, NULL, 1, animations12, 12, 2 };
static const SpriteDefinition defPacked = { 32, 8, NULL, 1, animationsPacked, 4, 1 };
static const SpriteDefinition def16 = { 128, 8, NULL, 1, animations16, 16, 16 };

#define AUTO_FLAGS      (SPR_FLAG_AUTO_VRAM_ALLOC | SPR_FLAG_AUTO_TILE_UPLOAD)

static void update(u16 frames)
{
    while (frames--)
    {
        SPR_update();
        SYS_doVBlankProcess();
    }
}

static u16 readVRAM(u16 address)
{
    VDP_setAutoInc(2);
    *((vu32*) VDP_CTRL_PORT) = VDP_READ_VRAM_ADDR(address);
    return *((vu16*) VDP_DATA_PORT);
}

static void writeVRAM(u16 address, u16 value)
{
    VDP_setAutoInc(2);
    *((vu32*) VDP_CTRL_PORT) = VDP_WRITE_VRAM_ADDR((u32) address);
    *((vu16*) VDP_DATA_PORT) = value;
}

static void testFlags(void)
{
    begin(100);
    SPR_initEx(64);

    Sprite* s = SPR_addSpriteEx(&defShort, 0, 0, 0, AUTO_FLAGS | SPR_FLAG_DISABLE_ANIMATION_LOOP);
    check(s != NULL);
    check((s->status & SPR_FLAG_DISABLE_ANIMATION_LOOP) != 0);
    update(8);
    check(s->frameInd == 1);
}

static void testSetDefinition(void)
{
    begin(200);
    SPR_initEx(16);

    Sprite* s = SPR_addSprite(&def4, 0, 0, 0);
    Sprite* other = SPR_addSprite(&def4, 0, 0, 0);
    const u16 used = SPR_getUsedVDPSprite();
    const u16 freeTiles = SPR_getFreeVRAM();

    /* 12 tiles do not fit next to the other sprite */
    check(!SPR_setDefinition(s, &def12));
    check(s->definition == &def4);
    check(SPR_getUsedVDPSprite() == used);
    check(SPR_getFreeVRAM() == freeTiles);

    /* two more sprites fill the region, there is no place for another one */
    Sprite* third = SPR_addSprite(&def4, 0, 0, 0);
    Sprite* fourth = SPR_addSprite(&def4, 0, 0, 0);
    check(fourth != NULL);
    check(SPR_addSprite(&def4, 0, 0, 0) == NULL);
}

static void testVRAMTileIndex(void)
{
    begin(300);
    SPR_initEx(16);

    Sprite* owner = SPR_addSprite(&def4, 0, 0, 0);
    /* shows the tiles of the first sprite */
    Sprite* manual = SPR_addSpriteEx(&def4, 0, 0, owner->attribut, SPR_FLAG_AUTO_TILE_UPLOAD);
    Sprite* filler = SPR_addSprite(&def12, 0, 0, 0);

    check(filler != NULL);
    check(!SPR_setVRAMTileIndex(manual, -1));
    check((manual->status & SPR_FLAG_AUTO_VRAM_ALLOC) == 0);
    SPR_releaseSprite(manual);
    check(SPR_getFreeVRAM() == 0);
}

static void testSpriteTable(void)
{
    begin(400);
    SPR_initEx(100);

    /* 1 + (5 * 16) entries, one more than the table has */
    check(SPR_addSprite(&def4, 0, 0, 0) != NULL);
    for (u16 i = 0; i < 5; i++)
        check(SPR_addSprite(&def16, 0, i * 8, 0) != NULL);

    /* the word after the last entry which the screen mode has */
    const u16 end = VDP_SPRITE_TABLE + ((screenWidth / 4) * 8);

    for (u16 i = 0; i < 4; i++)
        writeVRAM(end + (i * 2), 0x5A5A);
    update(2);
    for (u16 i = 0; i < 4; i++)
        check(readVRAM(end + (i * 2)) == 0x5A5A);
    /* and the last entry was sent */
    check(readVRAM(end - 8) == 0x80 + (4 * 8));
}

static void testFullBuffer(void)
{
    begin(500);
    SPR_initEx(16);

    Sprite* s = SPR_addSprite(&defPacked, 0, 0, 0);
    SYS_doVBlankProcess();

    const u16 words = DMA_getBufferSize() / 2;

    check(DMA_allocateTemp(words) != NULL);
    SPR_update();
    check((s->status & STATUS_TILES_UPLOAD) != 0);
    DMA_releaseTemp(words);
    SPR_releaseSprite(s);
    update(1);
}

int main(bool hardReset)
{
    testFlags();
    testSetDefinition();
    testVRAMTileIndex();
    testSpriteTable();
    testFullBuffer();
    SPR_end();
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
