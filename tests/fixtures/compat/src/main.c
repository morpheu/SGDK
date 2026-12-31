/*
 * Names which SGDK 2.11 declared in genesis.h and projects use. The fixture only
 * includes genesis.h, so a missing declaration stops the build.
 */
#include <genesis.h>

volatile u32 fixtureFrames;
volatile u16 fixtureDone;
volatile u16 fixtureChecks;
volatile u16 fixtureFailures;
volatile u16 fixtureFirstFailure;

static void check(bool ok, u16 id)
{
    fixtureChecks++;
    if (!ok)
    {
        if (!fixtureFailures) fixtureFirstFailure = id;
        fixtureFailures++;
    }
}

int main(bool hardReset)
{
    check(font_default.numTile == FONT_LENGTH, 1);
    check(&font_lib == &font_default, 2);
    check(VDP_loadFont(&font_default, CPU), 3);
    check((sgdk_logo.w == 64) && (sgdk_logo.h == 64), 4);
    check(&logo_lib == &sgdk_logo, 5);

    fixtureDone = 1;

    char str[32];
    sprintf(str, "%u checks, %u failed", fixtureChecks, fixtureFailures);
    VDP_drawText(str, 1, 1);

    while (TRUE)
    {
        fixtureFrames++;
        SYS_doVBlankProcess();
    }

    return 0;
}
