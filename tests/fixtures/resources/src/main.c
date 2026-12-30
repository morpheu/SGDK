/*
 * Checks what the resource compiler made of the files which generate.py writes.
 * The expected values come from the formulas of that script.
 */
#include <genesis.h>
#include "data.h"

volatile u32 fixtureFrames;
volatile u16 fixtureDone;
volatile u16 fixtureChecks;
volatile u16 fixtureFailures;
volatile u16 fixtureFirstFailure;

static void check(bool ok, u16 number)
{
    fixtureChecks++;
    if (!ok)
    {
        if (!fixtureFailures)
            fixtureFirstFailure = number;
        fixtureFailures++;
    }
}

static u16 shape(u16 kind, u16 x, u16 y)
{
    return (x + 2 * y + 5 * kind + ((x > y) ? x * y : 0)) % 16;
}

static u16 pixel(u16 x, u16 y)
{
    const u16 tx = x / 8, ty = y / 8;
    u16 px = x % 8, py = y % 8;

    if (ty & 1) px = 7 - px;
    if (ty & 2) py = 7 - py;

    return shape(tx % 4, px, py);
}

/* the tile map and the tile set draw the image again */
static void image(const TileSet *packedSet, const TileMap *packedMap, u16 tiles, u16 number)
{
    TileSet *set = unpackTileSet(packedSet, NULL);
    TileMap *map = unpackTileMap(packedMap, NULL);

    check(set && map, number);
    if (!set || !map) return;

    check(set->numTile == tiles, number + 1);
    check((map->w == 8) && (map->h == 8), number + 2);

    u16 wrong = 0;
    for (u16 y = 0; y < 64; y++)
    {
        for (u16 x = 0; x < 64; x++)
        {
            const u16 entry = map->tilemap[(y / 8) * 8 + x / 8];
            const u16 index = entry & TILE_INDEX_MASK;
            const u16 px = (entry & TILE_ATTR_HFLIP_MASK) ? 7 - (x % 8) : x % 8;
            const u16 py = (entry & TILE_ATTR_VFLIP_MASK) ? 7 - (y % 8) : y % 8;
            const u32 row = set->tiles[index * 8 + py];

            if ((index >= tiles) || (((row >> ((7 - px) * 4)) & 0xF) != pixel(x, y)))
                wrong++;
        }
    }
    check(wrong == 0, number + 3);

    MEM_free(set);
    MEM_free(map);
}

static u8 byteOf(u16 index)
{
    return (index / 9 + index % 5) % 256;
}

static bool isData(const u8 *found)
{
    for (u16 i = 0; i < 1000; i++)
        if (found[i] != byteOf(i))
            return FALSE;
    return TRUE;
}

static void binary(void)
{
    static u8 buffer[1024];

    /* aligned on 256 bytes, filled with 0x5A up to a multiple of 512 */
    check(((u32) dataAligned % 256) == 0, 200);
    check(sizeof(dataAligned) == 1024, 201);
    check(isData(dataAligned), 202);
    bool filled = TRUE;
    for (u16 i = 1000; i < 1024; i++)
        filled &= dataAligned[i] == 0x5A;
    check(filled, 203);

    check(sizeof(dataAplib) < 1000, 210);
    memset(buffer, 0, sizeof(buffer));
    aplib_unpack((u8*) dataAplib, buffer);
    check(isData(buffer), 211);

    check(sizeof(dataLz4w) < 1000, 220);
    memset(buffer, 0, sizeof(buffer));
    lz4w_unpack(dataLz4w, buffer);
    check(isData(buffer), 221);
}

int main(bool hardReset)
{
    /* the 16 colours of the image, as 3 bits of blue, green and red. The palette
     * has more entries, see docs/findings.md */
    check(testPalette.length >= 16, 1);
    for (u16 i = 0; i < 16; i++)
    {
        const u16 r = i % 8, g = (i * 3 + i / 8) % 8, b = (7 - i) & 7;

        check(testPalette.data[i] == ((b << 9) | (g << 5) | (r << 1)), 10 + i);
    }

    image(&tilesPlain, &mapPlain, 64, 100);
    image(&tilesOptimized, &mapOptimized, 4, 110);
    image(&tilesAplib, &mapAplib, 4, 120);
    image(&tilesLz4w, &mapLz4w, 4, 130);
    binary();

    char result[40];

    sprintf(result, "CHECKS %u FAILED %u FIRST %u", fixtureChecks, fixtureFailures,
            fixtureFirstFailure);
    VDP_drawText(result, 2, 27);
    fixtureDone = TRUE;

    while (TRUE)
    {
        fixtureFrames++;
        SYS_doVBlankProcess();
    }

    return 0;
}
