/*
 * Size and boot fixture. "minimal" initializes SGDK and waits for VBlank.
 * "text" is the same source with FIXTURE_TEXT, which adds one visible line.
 * "font" draws every character of the default font.
 * "joypads" records the type and the buttons of every controller.
 * "lightgun", "trackball" and "phaser" are "joypads" that turn that support on.
 * "mapjump" draws one position of a level. "mapscroll", "maplz4w" and "mapaplib"
 * scroll to that same position, so the four screens must be equal.
 * "input" reads the first controller every frame.
 * "sprite" moves one sprite with the sprite engine.
 * "dma" sends tiles and a tilemap row through the DMA queue every frame.
 * "lz4w" and "aplib" draw the same image from a compressed resource.
 * "addresserror", "illegal" and "zerodivide" crash after FIXTURE_CRASH frames.
 * "probe" adds FIXTURE_PROBE bytes of retained data, to check the measurement.
 * "hang" never waits for VBlank, to check that the emulator run reports it.
 */
#include <genesis.h>

#ifdef FIXTURE_MAPJUMP
#define FIXTURE_MAP
#endif

#ifdef FIXTURE_SPRITE
#include "sprite.h"
#endif

#ifdef FIXTURE_IMAGE
#include "image.h"

volatile u16 fixtureCompression;    /* how the drawn tiles were stored */
#endif

#ifdef FIXTURE_MAP
#include "level.h"

#define CAMERA_X    301     /* not a multiple of 8, to check the fine scroll */
#define CAMERA_Y    131

volatile u16 fixtureCompression;    /* how the level data was stored */
volatile u16 fixtureCameraX;

#ifndef FIXTURE_MAPJUMP
/* 40 frames right and down, 24 left and up, 16 right and up, 16 left and down:
 * every direction, at most 8 pixels a frame, ending at the camera position. */
static void cameraAt(u16 step, u16 *x, u16 *y)
{
    static const struct { u16 steps; s16 dx, dy; } legs[] =
        { { 40, 7, 3 }, { 24, -5, -4 }, { 16, 8, -2 }, { 16, -3, 1 } };

    s16 px = CAMERA_X - ((40 * 7) - (24 * 5) + (16 * 8) - (16 * 3));
    s16 py = CAMERA_Y - ((40 * 3) - (24 * 4) - (16 * 2) + (16 * 1));

    for (u16 i = 0; i < 4 && step; i++)
    {
        const u16 n = min(step, legs[i].steps);

        px += legs[i].dx * n;
        py += legs[i].dy * n;
        step -= n;
    }

    *x = px;
    *y = py;
}
#endif
#endif

#ifdef FIXTURE_DMA
#define DMA_TILES   16

static u32 tiles[DMA_TILES * 8];
static u16 row[40];

/* Tile i is a solid tile of colour (i + shift) % 16. */
static void sendFrame(u16 shift)
{
    for (u16 i = 0; i < DMA_TILES; i++)
    {
        const u32 pixels = ((i + shift) & 15) * 0x11111111;

        for (u16 line = 0; line < 8; line++)
            tiles[(i * 8) + line] = pixels;
    }

    for (u16 x = 0; x < 40; x++)
        row[x] = TILE_USER_INDEX + ((x + shift) & (DMA_TILES - 1));

    VDP_loadTileData(tiles, TILE_USER_INDEX, DMA_TILES, DMA_QUEUE);
    VDP_setTileMapDataRow(BG_A, row, (shift >> 2) & 15, 0, 40, DMA_QUEUE);
}
#endif

/* Frames completed. volatile, so checks can find it and LTO cannot drop it. */
volatile u32 fixtureFrames;

#ifdef FIXTURE_CRASH
static void crash(void)
{
#if FIXTURE_CRASH == 1
    /* word read at an odd address */
    asm volatile ("move.w 0x00FF0001, %%d0" : : : "d0");
#elif FIXTURE_CRASH == 2
    asm volatile ("illegal");
#else
    asm volatile ("moveq #0, %%d0\n\tdivu.w %%d0, %%d0" : : : "d0");
#endif
}
#endif

#ifdef FIXTURE_INPUT
volatile u16 fixtureButtons;    /* buttons down in the last frame */
volatile u16 fixtureSeen;       /* every button seen since boot */
#endif

#if defined(FIXTURE_LIGHTGUN) || defined(FIXTURE_TRACKBALL) || defined(FIXTURE_PHASER)
#define FIXTURE_JOYPADS
#endif

#ifdef FIXTURE_JOYPADS
volatile u16 fixtureAxis[4];    /* X and Y of the first two controllers */
volatile u16 fixturePortType[2];
volatile u16 fixtureType[8];    /* JOY_getJoypadType of each controller */
volatile u16 fixtureSeen[8];    /* every button seen since boot */
volatile s16 fixtureMouseX;
#endif

#ifdef FIXTURE_PROBE
__attribute__((externally_visible, used)) const u8 fixtureProbe[FIXTURE_PROBE] = { 1 };
#endif

int main(bool hardReset)
{
#ifdef FIXTURE_TEXT
    VDP_drawText("SGDK fixture", 14, 13);
#endif

#ifdef FIXTURE_JOYPADS
    /* Multitaps and mice are not always enabled by detection. */
    for (u16 port = PORT_1; port <= PORT_2; port++)
    {
        fixturePortType[port] = JOY_getPortType(port);
        if (fixturePortType[port] == PORT_TYPE_TEAMPLAYER)
            JOY_setSupport(port, JOY_SUPPORT_TEAMPLAYER);
        if (fixturePortType[port] == PORT_TYPE_MOUSE)
            JOY_setSupport(port, JOY_SUPPORT_MOUSE);
    }
#endif
    /* A light gun is only turned on for a port whose support is off. */
#ifdef FIXTURE_LIGHTGUN
    JOY_setSupport(PORT_2, JOY_SUPPORT_OFF);
    if (fixturePortType[PORT_2] == PORT_TYPE_MENACER)
        JOY_setSupport(PORT_2, JOY_SUPPORT_MENACER);
    if (fixturePortType[PORT_2] == PORT_TYPE_JUSTIFIER)
        JOY_setSupport(PORT_2, JOY_SUPPORT_JUSTIFIER_BOTH);
#endif
#ifdef FIXTURE_TRACKBALL
    JOY_setSupport(PORT_1, JOY_SUPPORT_TRACKBALL);
#endif
#ifdef FIXTURE_PHASER
    JOY_setSupport(PORT_1, JOY_SUPPORT_OFF);
    JOY_setSupport(PORT_1, JOY_SUPPORT_PHASER);
#endif

#ifdef FIXTURE_FONT
    for (u16 line = 0; line < 6; line++)
    {
        char text[17];

        for (u16 i = 0; i < 16; i++)
            text[i] = ' ' + (line * 16) + i;
        text[16] = 0;
        VDP_drawText(text, 12, 10 + line);
    }
#endif

#ifdef FIXTURE_MAP
    PAL_setPalette(PAL0, fixturePalette.data, DMA);
    VDP_loadTileSet(&fixtureTiles, TILE_USER_INDEX, DMA);
    Map *map = MAP_create(&fixtureLevel, BG_A,
                          TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_USER_INDEX));
    fixtureCompression = fixtureLevel.compression;
    u16 cameraX, cameraY;
#ifdef FIXTURE_MAPJUMP
    cameraX = CAMERA_X;
    cameraY = CAMERA_Y;
#else
    u16 step = 0;
    cameraAt(step, &cameraX, &cameraY);
#endif
    MAP_scrollTo(map, cameraX, cameraY);
    fixtureCameraX = cameraX;
#endif

#ifdef FIXTURE_IMAGE
    fixtureCompression = fixtureImage.tileset->compression;
    VDP_drawImageEx(BG_A, &fixtureImage,
                    TILE_ATTR_FULL(PAL1, FALSE, FALSE, FALSE, TILE_USER_INDEX),
                    12, 10, FALSE, TRUE);
    /* The image palette has 64 entries. Loading it at PAL1 would reach PAL0. */
    PAL_setPalette(PAL1, fixtureImage.palette->data, DMA);
#endif

#ifdef FIXTURE_CRASH
    /* cover the whole screen, so that the error screen has to show over it */
    VDP_setBackgroundColor(5);
    VDP_fillTileMapRect(BG_A, TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_FONT_INDEX + 33),
                        0, 0, 40, 28);
#endif

#ifdef FIXTURE_SPRITE
    SPR_init();
    PAL_setPalette(PAL1, fixtureSprite.palette->data, DMA);
    Sprite* sprite = SPR_addSprite(&fixtureSprite, 0, 100,
                                   TILE_ATTR(PAL1, FALSE, FALSE, FALSE));
#endif

    while (TRUE)
    {
#ifdef FIXTURE_HANG
        while (TRUE);
#endif
        fixtureFrames++;
#ifdef FIXTURE_CRASH
        if (fixtureFrames == 60)
            crash();
#endif
#ifdef FIXTURE_INPUT
        fixtureButtons = JOY_readJoypad(JOY_1);
        fixtureSeen |= fixtureButtons;
#endif
#ifdef FIXTURE_JOYPADS
        for (u16 i = 0; i < 8; i++)
        {
            fixtureType[i] = JOY_getJoypadType(i);
            fixtureSeen[i] |= JOY_readJoypad(i);
        }
        fixtureMouseX = JOY_readJoypadX(JOY_1);
        for (u16 i = 0; i < 2; i++)
        {
            fixtureAxis[i * 2] = JOY_readJoypadX(i);
            fixtureAxis[(i * 2) + 1] = JOY_readJoypadY(i);
        }
#endif
#if defined(FIXTURE_MAP) && !defined(FIXTURE_MAPJUMP)
        cameraAt(++step, &cameraX, &cameraY);
        MAP_scrollTo(map, cameraX, cameraY);
        fixtureCameraX = cameraX;
#endif
#ifdef FIXTURE_SPRITE
        SPR_setPosition(sprite, fixtureFrames & 0xFF, 100);
        SPR_update();
#endif
#ifdef FIXTURE_DMA
        sendFrame(fixtureFrames);
#endif
        SYS_doVBlankProcess();
    }

    return 0;
}
