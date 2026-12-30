/*
 * Checks of the sound functions of the 68000 side: PSG frequency, XGM2 volume
 * fades and the Z80 bus of the PCM driver functions.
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

static void wait(u16 frames)
{
    while (frames--)
        SYS_doVBlankProcess();
}

/* a frequency under the lowest tone of the PSG, heard from the boot to frame 100 */
static void lowTone(void)
{
    PSG_setFrequency(0, 100);
    PSG_setEnvelope(0, 0);
    while (vtimer < 100)
        SYS_doVBlankProcess();
    PSG_setEnvelope(0, 15);
}

/* an argument of the XGM2 driver, an attenuation */
static u8 argument(u16 offset)
{
    Z80_requestBus(TRUE);
    const u8 value = Z80_read((Z80_DRV_PARAMS + offset) & 0xFFFF);
    Z80_releaseBus();
    return value;
}

#define FM()    argument(8)
#define PSG()   argument(9)

static void loudest(void)
{
    XGM2_setFMVolume(100);
    XGM2_setPSGVolume(100);
}

static void fadeState(void)
{
    begin(2000);
    XGM2_loadDriver(TRUE);
    check(!XGM2_isProcessingFade());
    XGM2_fadeOut(10);
    check(XGM2_isProcessingFade());
    wait(14);
    check(!XGM2_isProcessingFade());
}

static void fades(void)
{
    /* an odd number of frames */
    begin(3000);
    loudest();
    XGM2_fadeOut(61);
    wait(64);
    check(FM() == 127);
    check(PSG() == 15);

    /* more than 511 frames */
    begin(4000);
    loudest();
    XGM2_fadeOut(600);
    wait(300);
    check((FM() >= 6) && (FM() <= 18));
    check((PSG() >= 2) && (PSG() <= 5));
    wait(304);
    check(FM() == 127);
    check(PSG() == 15);

    /* to a level, then back from silence */
    begin(5000);
    loudest();
    XGM2_fadeTo(50, 50, 30);
    wait(33);
    check(FM() == 10);
    check(PSG() == 3);
    XGM2_fadeIn(1);
    wait(4);
    check(FM() == 0);
    check(PSG() == 0);
}

__attribute__((aligned(256))) static const u8 sample[256];

/* the call must leave the bus as it was */
#define KEEPS_BUS(call)                 \
    Z80_requestBus(TRUE);               \
    call;                               \
    check(Z80_isBusTaken());            \
    Z80_releaseBus();                   \
    call;                               \
    check(!Z80_isBusTaken());

static void bus(void)
{
    begin(6000);
    SND_PCM_loadDriver(TRUE);
    KEEPS_BUS(SND_PCM_isPlaying())
    KEEPS_BUS(SND_PCM_startPlay(sample, sizeof(sample), SOUND_PCM_RATE_8000, SOUND_PAN_CENTER, FALSE))
    KEEPS_BUS(SND_PCM_stopPlay())

    begin(7000);
    SND_DPCM2_loadDriver(TRUE);
    KEEPS_BUS(SND_DPCM2_isPlaying(SOUND_PCM_CH1_MSK))
    KEEPS_BUS(SND_DPCM2_startPlay(sample, sizeof(sample), SOUND_PCM_CH_AUTO, FALSE))
    KEEPS_BUS(SND_DPCM2_stopPlay(SOUND_PCM_CH1))

    begin(8000);
    SND_PCM4_loadDriver(TRUE);
    KEEPS_BUS(SND_PCM4_isPlaying(SOUND_PCM_CH1_MSK))
    KEEPS_BUS(SND_PCM4_startPlay(sample, sizeof(sample), SOUND_PCM_CH_AUTO, FALSE))
    KEEPS_BUS(SND_PCM4_stopPlay(SOUND_PCM_CH1))
    KEEPS_BUS(SND_PCM4_setVolume(SOUND_PCM_CH1, 7))
    KEEPS_BUS(SND_PCM4_getVolume(SOUND_PCM_CH1))
    check(SND_PCM4_getVolume(SOUND_PCM_CH1) == 7);
}

int main(bool hardReset)
{
    lowTone();
    fadeState();
    fades();
    bus();

    char line[41];
    sprintf(line, "CHECKS %u FAILED %u FIRST %u", fixtureChecks, fixtureFailures, fixtureFirstFailure);
    VDP_drawText(line, 2, 12);
    fixtureDone = TRUE;

    while (TRUE)
    {
        SYS_doVBlankProcess();
        fixtureFrames++;
    }
    return 0;
}
