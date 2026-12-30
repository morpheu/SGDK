/*
 * Sound fixtures, one for each driver (FIXTURE_SOUND). A tone starts after
 * SOUND_START frames and stops after SOUND_STOP frames.
 */
#include <genesis.h>
#include "tones.h"

#define SOUND_PSG       1
#define SOUND_PCM       2
#define SOUND_DPCM2     3
#define SOUND_PCM4      4
#define SOUND_XGM       5
#define SOUND_XGM2      6
#define SOUND_XGM2PCM   7

#define SOUND_START     60
#define SOUND_STOP      180

volatile u32 fixtureFrames;
volatile u16 fixtureDriver;     /* Z80_getLoadedDriver() */
volatile u16 fixturePlaying;    /* what the driver says */

#if FIXTURE_SOUND == SOUND_PSG
/* A custom driver which does nothing: jr to itself. Code of games compares the
 * loaded driver with Z80_DRIVER_CUSTOM. */
static const u8 idleDriver[] = { 0x18, 0xFE };
volatile u16 fixtureCustom;
#endif

static void load(void)
{
#if FIXTURE_SOUND == SOUND_PSG
    Z80_loadCustomDriver(idleDriver, sizeof idleDriver);
    fixtureCustom = Z80_getLoadedDriver() == Z80_DRIVER_CUSTOM;
#elif FIXTURE_SOUND == SOUND_PCM
    SND_PCM_loadDriver(TRUE);
#elif FIXTURE_SOUND == SOUND_DPCM2
    SND_DPCM2_loadDriver(TRUE);
#elif FIXTURE_SOUND == SOUND_PCM4
    SND_PCM4_loadDriver(TRUE);
#elif FIXTURE_SOUND == SOUND_XGM
    XGM_loadDriver(TRUE);
#else
    XGM2_loadDriver(TRUE);
#endif
}

static void start(void)
{
#if FIXTURE_SOUND == SOUND_PSG
    PSG_setFrequency(0, 440);
    PSG_setEnvelope(0, PSG_ENVELOPE_MAX);
#elif FIXTURE_SOUND == SOUND_PCM
    SND_PCM_startPlay(tonePcm, sizeof(tonePcm), SOUND_PCM_RATE_16000, SOUND_PAN_CENTER, TRUE);
#elif FIXTURE_SOUND == SOUND_DPCM2
    SND_DPCM2_startPlay(toneDpcm2, sizeof(toneDpcm2), SOUND_PCM_CH1, TRUE);
#elif FIXTURE_SOUND == SOUND_PCM4
    SND_PCM4_startPlay(tonePcm4, sizeof(tonePcm4), SOUND_PCM_CH1, TRUE);
#elif FIXTURE_SOUND == SOUND_XGM
    XGM_startPlay(toneXgm);
#elif FIXTURE_SOUND == SOUND_XGM2
    XGM2_play(toneXgm2);
#else
    XGM2_playPCMEx(toneXgm2Pcm, sizeof(toneXgm2Pcm), SOUND_PCM_CH1, 0, FALSE, TRUE);
#endif
}

static void stop(void)
{
#if FIXTURE_SOUND == SOUND_PSG
    PSG_setEnvelope(0, PSG_ENVELOPE_MIN);
#elif FIXTURE_SOUND == SOUND_PCM
    SND_PCM_stopPlay();
#elif FIXTURE_SOUND == SOUND_DPCM2
    SND_DPCM2_stopPlay(SOUND_PCM_CH1);
#elif FIXTURE_SOUND == SOUND_PCM4
    SND_PCM4_stopPlay(SOUND_PCM_CH1);
#elif FIXTURE_SOUND == SOUND_XGM
    XGM_stopPlay();
#elif FIXTURE_SOUND == SOUND_XGM2
    XGM2_stop();
#else
    XGM2_stopPCM(SOUND_PCM_CH1);
#endif
}

static u16 playing(void)
{
#if FIXTURE_SOUND == SOUND_PCM
    return SND_PCM_isPlaying();
#elif FIXTURE_SOUND == SOUND_DPCM2
    return SND_DPCM2_isPlaying(SOUND_PCM_CH1_MSK) != 0;
#elif FIXTURE_SOUND == SOUND_PCM4
    return SND_PCM4_isPlaying(SOUND_PCM_CH1_MSK) != 0;
#elif FIXTURE_SOUND == SOUND_XGM
    return XGM_isPlaying() != 0;
#elif FIXTURE_SOUND == SOUND_XGM2
    return XGM2_isPlaying() != 0;
#elif FIXTURE_SOUND == SOUND_XGM2PCM
    return XGM2_isPlayingPCM(SOUND_PCM_CH1_MSK) != 0;
#else
    return 0;
#endif
}

int main(bool hardReset)
{
    load();

    while (TRUE)
    {
        fixtureFrames++;
        if (fixtureFrames == SOUND_START)
            start();
        if (fixtureFrames == SOUND_STOP)
            stop();
        fixtureDriver = Z80_getLoadedDriver();
        fixturePlaying = playing();
        SYS_doVBlankProcess();
    }

    return 0;
}
