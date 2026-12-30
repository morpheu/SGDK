/*
 * DMA transfers whose source crosses a 128 KiB boundary. The VDP cannot cross
 * it in one operation, so SGDK splits the transfer. Each result is the number of
 * words found where they belong, read back from VRAM.
 */
#include <genesis.h>

#define WORDS       32
#define HALF        (WORDS / 2)
#define COLUMN      128     /* one column of a 64 cell wide plane */

extern const u16 boundaryPattern[];

volatile u32 fixtureFrames;

/* immediate transfers (DMA_doDma) */
volatile u16 dmaImmCross, dmaImmStray, dmaImmStep2, dmaImmInBank, dmaImmBankEnd, dmaImmKeep;
/* queued transfers (DMA_queueDma) */
volatile u16 dmaQueueCross, dmaQueueStray, dmaQueueStep2, dmaQueueInBank, dmaQueueBankEnd;

static u16 readVram(u16 address)
{
    VDP_setAutoInc(2);
    *((vu32*) VDP_CTRL_PORT) = VDP_READ_VRAM_ADDR((u32) address);
    return *((vu16*) VDP_DATA_PORT);
}

/* words equal to the source, in order */
static u16 matching(const u16* source, u16 address, u16 step, u16 count)
{
    u16 found = 0;

    for (u16 i = 0; i < count; i++)
        if (readVram(address + (i * step)) == source[i])
            found++;

    return found;
}

/* words written in a column that no transfer targets */
static u16 written(u16 address)
{
    u16 found = 0;

    for (u16 i = 0; i < WORDS; i++)
        if (readVram(address + (i * COLUMN)) != 0)
            found++;

    return found;
}

static void runTransfers(void)
{
    /* the last 16 words before the first boundary inside the pattern */
    const u32 boundary = (((u32) boundaryPattern) + 32 + 0x1FFFF) & ~0x1FFFFUL;
    const u16* crossing = (const u16*) (boundary - 32);
    const u16* inside = crossing + HALF;    /* starts at the boundary */

    DMA_doVRamFill(0x2000, 0x9000, 0, 1);
    VDP_waitDMACompletion();

    DMA_doDma(DMA_VRAM, (void*) crossing, 0x2000, WORDS, COLUMN);
    DMA_doDma(DMA_VRAM, (void*) crossing, 0x3000, WORDS, 2);
    DMA_doDma(DMA_VRAM, (void*) inside, 0x4000, WORDS, COLUMN);
    DMA_doDma(DMA_VRAM, (void*) crossing, 0x5000, HALF, COLUMN);
    /* -1 keeps the current auto increment */
    VDP_setAutoInc(COLUMN);
    DMA_doDma(DMA_VRAM, (void*) crossing, 0x6000, WORDS, -1);

    DMA_queueDma(DMA_VRAM, (void*) crossing, 0x7000, WORDS, COLUMN);
    DMA_queueDma(DMA_VRAM, (void*) crossing, 0x8000, WORDS, 2);
    DMA_queueDma(DMA_VRAM, (void*) inside, 0x9000, WORDS, COLUMN);
    DMA_queueDma(DMA_VRAM, (void*) crossing, 0xA000, HALF, COLUMN);
    DMA_flushQueue();

    dmaImmCross = matching(crossing, 0x2000, COLUMN, WORDS);
    dmaImmStray = written(0x2000 + HALF * 2);
    dmaImmStep2 = matching(crossing, 0x3000, 2, WORDS);
    dmaImmInBank = matching(inside, 0x4000, COLUMN, WORDS);
    dmaImmBankEnd = matching(crossing, 0x5000, COLUMN, HALF);
    dmaImmKeep = matching(crossing, 0x6000, COLUMN, WORDS);

    dmaQueueCross = matching(crossing, 0x7000, COLUMN, WORDS);
    dmaQueueStray = written(0x7000 + HALF * 2);
    dmaQueueStep2 = matching(crossing, 0x8000, 2, WORDS);
    dmaQueueInBank = matching(inside, 0x9000, COLUMN, WORDS);
    dmaQueueBankEnd = matching(crossing, 0xA000, COLUMN, HALF);
}

int main(bool hardReset)
{
    SYS_disableInts();
    VDP_setEnable(FALSE);
    runTransfers();
    VDP_setAutoInc(2);

    // on screen for runs where the RAM cannot be read; the transfers wrote over
    // the font tiles
    char result[40];

    VDP_loadDefaultFont(CPU);
    sprintf(result, "IMM %u %u %u %u %u %u", dmaImmCross, dmaImmStray, dmaImmStep2,
            dmaImmInBank, dmaImmBankEnd, dmaImmKeep);
    VDP_drawText(result, 2, 12);
    sprintf(result, "QUEUE %u %u %u %u %u", dmaQueueCross, dmaQueueStray, dmaQueueStep2,
            dmaQueueInBank, dmaQueueBankEnd);
    VDP_drawText(result, 2, 14);
    VDP_setEnable(TRUE);
    SYS_enableInts();

    while (TRUE)
    {
        fixtureFrames++;
        SYS_doVBlankProcess();
    }

    return 0;
}
