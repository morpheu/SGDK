/*
 * Checks of the controller functions, run on the 68000. The test holds UP and A
 * on the 6 button pad of port 1 during the whole run.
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

#define HELD    (BUTTON_UP | BUTTON_A)

static volatile u16 pressed;

static void onJoy(u16 joy, u16 changed, u16 state)
{
    if (joy == JOY_1)
        pressed |= changed & state;
}

static void wait(void)
{
    SYS_doVBlankProcess();
    SYS_doVBlankProcess();
}

static void reading(void)
{
    u32 start;

    begin(1000);
    check(JOY_getPortType(PORT_1) == PORT_TYPE_PAD);
    check(JOY_getJoypadType(JOY_1) == JOY_TYPE_PAD6);
    check(JOY_readJoypad(JOY_1) == HELD);
    check(JOY_readJoypad(JOY_ALL) == HELD);
    check(JOY_readJoypad(JOY_2) == 0);
    check(JOY_readJoypad(JOY_NUM) == 0);
    check(JOY_waitPress(JOY_1, BUTTON_A) == BUTTON_A);
    check(JOY_waitPressBtnTime(500) == BUTTON_A);

    start = getTime(TRUE);
    check(JOY_waitPressTime(JOY_2, BUTTON_ALL, 250) == 0);
    /* getTime() counts 1/256 second */
    check(getTime(TRUE) - start >= 60);

    /* a reset clears the states, so the next reads report them as pressed */
    JOY_setEventHandler(onJoy);
    check(JOY_getEventHandler() == onJoy);
    JOY_reset();
    check(pressed == HELD);
    JOY_setEventHandler(NULL);
}

/* the light gun latches the HV counter and uses the external interrupt */
static bool gunOn(void)
{
    return (VDP_getReg(0) & 0x02) && (VDP_getReg(11) & 0x08);
}

static bool gunOff(void)
{
    return !(VDP_getReg(0) & 0x02) && !(VDP_getReg(11) & 0x08);
}

static void phaser(void)
{
    JOY_setSupport(PORT_1, JOY_SUPPORT_OFF);
    JOY_setSupport(PORT_1, JOY_SUPPORT_PHASER);
    wait();
    check(gunOn());
    check(JOY_getJoypadType(JOY_1) == JOY_TYPE_PHASER);
}

static void padAgain(void)
{
    wait();
    check(gunOff());
    check(JOY_getJoypadType(JOY_1) == JOY_TYPE_PAD6);
    check(JOY_readJoypad(JOY_1) == HELD);
}

static void support(void)
{
    begin(2000);
    phaser();
    JOY_setSupport(PORT_1, JOY_SUPPORT_OFF);
    check(gunOff());
    JOY_setSupport(PORT_1, JOY_SUPPORT_6BTN);
    padAgain();

    begin(3000);
    phaser();
    JOY_setSupport(PORT_1, JOY_SUPPORT_6BTN);
    padAgain();

    begin(4000);
    phaser();
    JOY_reset();
    padAgain();
}

int main(bool hardReset)
{
    reading();
    support();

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
