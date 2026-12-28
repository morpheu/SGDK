/*
 * Size and boot fixture. "minimal" initializes SGDK and waits for VBlank.
 * "text" is the same source with FIXTURE_TEXT, which adds one visible line.
 * "input" reads the first controller every frame.
 * "probe" adds FIXTURE_PROBE bytes of retained data, to check the measurement.
 * "hang" never waits for VBlank, to check that the emulator run reports it.
 */
#include <genesis.h>

/* Frames completed. volatile, so checks can find it and LTO cannot drop it. */
volatile u32 fixtureFrames;

#ifdef FIXTURE_INPUT
volatile u16 fixtureButtons;    /* buttons down in the last frame */
volatile u16 fixtureSeen;       /* every button seen since boot */
#endif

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
#ifdef FIXTURE_HANG
        while (TRUE);
#endif
        fixtureFrames++;
#ifdef FIXTURE_INPUT
        fixtureButtons = JOY_readJoypad(JOY_1);
        fixtureSeen |= fixtureButtons;
#endif
        SYS_doVBlankProcess();
    }

    return 0;
}
