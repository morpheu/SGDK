/*
 * Stops a looping XGM tune at every phase around its loop point. Whatever the
 * phase, the driver has to take the stop and end at the end of the stop sequence.
 */
#include <genesis.h>
#include "tones.h"

#define FIRST_PHASE     52      /* the tune loops 60 frames after its start */
#define LAST_PHASE      76
#define STOP_SIZE       172     /* of res/sound/stop_xgm.bin */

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

static void wait(u16 frames)
{
    while (frames--)
    {
        fixtureFrames++;
        SYS_doVBlankProcess();
    }
}

/* address of the driver: 24 bits, least significant byte first */
static u32 readAddress(vu8* p)
{
    return p[0] | ((u32) p[1] << 8) | ((u32) p[2] << 16);
}

static void testStop(u16 phase)
{
    XGM_startPlay(toneXgm);
    wait(phase);
    XGM_stopPlay();
    wait(10);

    Z80_requestBus(TRUE);
    vu8* params = (vu8*) Z80_DRV_PARAMS;
    const u32 song = readAddress(params + 0x00);
    const u32 position = readAddress(params + 0x30);
    const u8 command = *((vu8*) Z80_DRV_COMMAND);
    Z80_releaseBus();

    /* a driver which ran into data restarts, which clears its parameters */
    check(song && (position == (song + STOP_SIZE)) && !command && !XGM_isPlaying(), phase);
}

int main(bool hardReset)
{
    XGM_loadDriver(TRUE);

    for (u16 phase = FIRST_PHASE; phase <= LAST_PHASE; phase++)
        testStop(phase);

    fixtureDone = 1;

    char str[32];
    sprintf(str, "%u checks, %u failed", fixtureChecks, fixtureFailures);
    VDP_drawText(str, 1, 1);

    while (TRUE) wait(1);

    return 0;
}
