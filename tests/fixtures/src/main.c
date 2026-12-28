/*
 * Size and boot fixture. "minimal" initializes SGDK and waits for VBlank.
 * "text" is the same source with FIXTURE_TEXT, which adds one visible line.
 * "probe" adds FIXTURE_PROBE bytes of retained data, to check the measurement.
 */
#include <genesis.h>

/* Frames completed. volatile, so checks can find it and LTO cannot drop it. */
volatile u32 fixtureFrames;

#ifdef FIXTURE_PROBE
__attribute__((externally_visible, used)) const u8 fixtureProbe[FIXTURE_PROBE] = { 1 };
#endif

int main(bool hardReset)
{
#ifdef FIXTURE_TEXT
    VDP_drawText("SGDK fixture", 14, 13);
#endif

    while (TRUE)
    {
        fixtureFrames++;
        SYS_doVBlankProcess();
    }

    return 0;
}
