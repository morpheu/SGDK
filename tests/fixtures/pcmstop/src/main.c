/*
 * A stop which comes before the driver has read the play command still stops the
 * sample. The bus is held across both calls, so the driver cannot read between.
 */
#include <genesis.h>

#define ALL_PCM4    (SOUND_PCM_CH1_MSK | SOUND_PCM_CH2_MSK | SOUND_PCM_CH3_MSK | SOUND_PCM_CH4_MSK)

volatile u32 fixtureFrames;
volatile u16 fixtureDone;
volatile u16 fixtureChecks;
volatile u16 fixtureFailures;
volatile u16 fixtureFirstFailure;

/* silence: only the state of the driver matters here */
static const u8 sample[8192] __attribute__((aligned(256)));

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

static void testPCM(void)
{
    SND_PCM_loadDriver(TRUE);

    SND_PCM_startPlay(sample, sizeof(sample), SOUND_PCM_RATE_8000, SOUND_PAN_CENTER, TRUE);
    wait(3);
    check(SND_PCM_isPlaying(), 100);
    SND_PCM_stopPlay();
    wait(3);
    check(!SND_PCM_isPlaying(), 101);

    Z80_requestBus(TRUE);
    SND_PCM_startPlay(sample, sizeof(sample), SOUND_PCM_RATE_8000, SOUND_PAN_CENTER, TRUE);
    SND_PCM_stopPlay();
    Z80_releaseBus();
    wait(3);
    check(!SND_PCM_isPlaying(), 102);
}

static void testDPCM2(void)
{
    SND_DPCM2_loadDriver(TRUE);

    /* the stop of one channel keeps the pending play of the other */
    Z80_requestBus(TRUE);
    SND_DPCM2_startPlay(sample, sizeof(sample), SOUND_PCM_CH1, TRUE);
    SND_DPCM2_startPlay(sample, sizeof(sample), SOUND_PCM_CH2, TRUE);
    SND_DPCM2_stopPlay(SOUND_PCM_CH1);
    Z80_releaseBus();
    wait(3);
    check(!SND_DPCM2_isPlaying(SOUND_PCM_CH1_MSK), 200);
    check(SND_DPCM2_isPlaying(SOUND_PCM_CH2_MSK), 201);
}

static void testPCM4(void)
{
    SND_PCM4_loadDriver(TRUE);

    for (u16 ch = 0; ch < 4; ch++)
    {
        Z80_requestBus(TRUE);
        SND_PCM4_startPlay(sample, sizeof(sample), SOUND_PCM_CH1 + ch, TRUE);
        SND_PCM4_stopPlay(SOUND_PCM_CH1 + ch);
        Z80_releaseBus();
        wait(3);
        check(!SND_PCM4_isPlaying(ALL_PCM4), 300 + ch);
    }
}

int main(bool hardReset)
{
    testPCM();
    testDPCM2();
    testPCM4();

    fixtureDone = 1;

    char str[32];
    sprintf(str, "%u checks, %u failed", fixtureChecks, fixtureFailures);
    VDP_drawText(str, 1, 1);

    while (TRUE) wait(1);

    return 0;
}
