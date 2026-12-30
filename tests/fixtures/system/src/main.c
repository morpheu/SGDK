/*
 * Checks of the system functions, run on the 68000: user task, interrupt mask,
 * timers, bank switch addresses, SRAM and ROM checksum.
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

/* frames left to wait, or -1 for ever (src/task.s) */
extern volatile s16 task_lock;

/* what the user task does the next time it runs */
#define POST_NOW        1
#define POST_AT_VINT    2
#define LOOK_AT_LOCK    3

static volatile u16 command;
static volatile s16 lockSeen;

static void userTask(void)
{
    while (TRUE)
    {
        const u16 todo = command;

        /* written only when not 0: the task can be interrupted here */
        if (todo)
            command = 0;
        if (todo == POST_NOW)
            TSK_superPost(TRUE);
        else if (todo == POST_AT_VINT)
            TSK_superPost(FALSE);
        else if (todo == LOOK_AT_LOCK)
        {
            const u32 start = vtimer;

            while (vtimer - start < 5);
            lockSeen = task_lock;
            TSK_superPost(TRUE);
        }
    }
}

/* TSK_superPend() with a register which is not 0 before the call */
static u16 pendWithValue(void)
{
    u16 result;

    asm volatile ("move.l #5,-(%%sp)\n\t"
                  "moveq #1,%%d0\n\t"
                  "jsr TSK_superPend\n\t"
                  "addq.l #4,%%sp\n\t"
                  "move.w %%d0,%0"
                  : "=d" (result) : : "d0", "d1", "a0", "a1", "memory", "cc");
    return result;
}

static void tasks(void)
{
    u32 start;
    bool timeout;

    begin(1000);
    check(!pendWithValue());

    TSK_userSet(userTask);
    SYS_doVBlankProcess();

    /* the timeout */
    for (u16 frames = 1; frames <= 4; frames++)
    {
        start = vtimer;
        timeout = TSK_superPend(frames);
        check(timeout && (vtimer - start == frames));
    }

    /* posted by the user task */
    SYS_doVBlankProcess();
    start = vtimer;
    command = POST_NOW;
    timeout = TSK_superPend(TSK_PEND_FOREVER);
    check(!timeout && (vtimer == start));

    command = POST_AT_VINT;
    timeout = TSK_superPend(TSK_PEND_FOREVER);
    check(!timeout && (vtimer - start == 1));

    /* a wait for ever does not count frames */
    command = LOOK_AT_LOCK;
    timeout = TSK_superPend(TSK_PEND_FOREVER);
    check(!timeout);
    check(lockSeen == TSK_PEND_FOREVER);

    TSK_stop();
}

static void interrupts(void)
{
    const u16 level = SYS_getInterruptMaskLevel();

    begin(2000);
    SYS_disableInts();
    check(SYS_getInterruptMaskLevel() == 7);
    SYS_disableInts();
    SYS_enableInts();
    check(SYS_getInterruptMaskLevel() == 7);
    SYS_enableInts();
    check(SYS_getInterruptMaskLevel() == level);
    check(SYS_getAndSetInterruptMaskLevel(5) == level);
    check(SYS_getInterruptMaskLevel() == 5);
    SYS_setInterruptMaskLevel(level);
}

static void timers(void)
{
    begin(3000);
    SYS_doVBlankProcess();
    u32 frame = vtimer;
    u32 tick = getTick();
    startTimer(0);
    waitTick(60);
    u32 frames = vtimer - frame;
    const u32 subticks = getTimer(0, FALSE);
    const u16 perFrame = IS_PAL_SYSTEM ? 6 : 5;

    check((getTick() - tick >= 60) && (getTick() - tick < 60 + 2 * perFrame));
    check((frames >= 60 / perFrame) && (frames <= 60 / perFrame + 1));
    check((subticks >= 14000) && (subticks <= 17000));

    frame = vtimer;
    waitMs(200);
    frames = vtimer - frame;
    check((frames >= 60 / perFrame - 1) && (frames <= 60 / perFrame + 1));

    /* a short wait: subticks of 1/76800 second, V-Int running */
    SYS_doVBlankProcess();
    VDP_waitVActive(FALSE);
    u32 from = getSubTick();
    waitSubTick(2000);
    u32 spent = getSubTick() - from;
    check((spent >= 2000) && (spent < 4000));

    /* sub ticks never go back */
    bool ordered = TRUE;
    u32 last = getSubTick();
    for (u16 i = 0; i < 2000; i++)
    {
        const u32 now = getSubTick();

        ordered &= now >= last;
        last = now;
    }
    check(ordered);
}

static void mapper(void)
{
    begin(4000);
    check(SYS_getFarData((void*) 0x123456) == (void*) 0x123456);
    check(SYS_getFarData((void*) 0xE0FF1234) == (void*) 0xE0FF1234);

    SYS_setNextFarAccessRegion(FALSE);
    u32 a = (u32) SYS_getFarData((void*) 0x480010);         /* bank 9 */
    check(a == 0x300010);
    check(SYS_getBank(6) == 9);
    u32 b = (u32) SYS_getFarData((void*) 0x500020);         /* bank 10 */
    check(b == 0x380020);
    check(SYS_getBank(7) == 10);
    check((u32) SYS_getFarData((void*) 0x480030) == 0x300030);
    check(SYS_getBank(7) == 10);

    check((u32) SYS_getFarDataEx((void*) 0x580040, TRUE) == 0x380040);
    check(SYS_getBank(7) == 11);
    check((u32) SYS_getFarDataEx((void*) 0x600050, FALSE) == 0x300050);
    check(SYS_getBank(6) == 12);

    check(SYS_isCrossingBank((void*) 0x37FFF0, 32));
    check(!SYS_isCrossingBank((void*) 0x37FFE0, 32));
    check((u32) SYS_getFarDataSafe((void*) 0x4FFFF0, 32) == 0x37FFF0);
    check((SYS_getBank(6) == 9) && (SYS_getBank(7) == 10));
    check((u32) SYS_getFarDataSafe((void*) 0x2FFFF0, 32) == 0x2FFFF0);
    check(SYS_getBank(6) == 6);

    SYS_resetBanks();
    bool identity = TRUE;
    for (u16 i = 0; i < 8; i++)
        identity &= SYS_getBank(i) == i;
    check(identity);
}

static void sram(void)
{
    begin(5000);
    SRAM_enable();
    SRAM_writeByte(0, 0x12);
    SRAM_writeByte(1, 0x34);
    SRAM_writeWord(2, 0x5678);
    SRAM_writeLong(4, 0x9ABCDEF0);
    check((SRAM_readByte(0) == 0x12) && (SRAM_readByte(1) == 0x34));
    check(SRAM_readWord(0) == 0x1234);
    check(SRAM_readWord(2) == 0x5678);
    check((SRAM_readByte(2) == 0x56) && (SRAM_readByte(3) == 0x78));
    check(SRAM_readLong(4) == 0x9ABCDEF0);
    check(SRAM_readLong(0) == 0x12345678);
    SRAM_disable();
}

static void checksum(void)
{
    begin(6000);
    check(SYS_isChecksumOk());
}

int main(bool hardReset)
{
    tasks();
    interrupts();
    timers();
    mapper();
    sram();
    checksum();

    char result[40];

    sprintf(result, "CHECKS %u FAILED %u FIRST %u", fixtureChecks, fixtureFailures,
            fixtureFirstFailure);
    VDP_drawText(result, 2, 12);
    fixtureDone = TRUE;

    while (TRUE)
    {
        fixtureFrames++;
        SYS_doVBlankProcess();
    }

    return 0;
}
