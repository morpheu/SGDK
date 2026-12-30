#include "config.h"
#include "types.h"
#include "sys.h"

#include "ym2612.h"

#include "vdp.h"
#include "z80_ctrl.h"


// register and value: global ones, then for each slot and for each channel
static const u8 globalReset[][2] =
{
    {0x22, 0x00},   // LFO off
    {0x27, 0x00},   // timers off, channel 3 normal mode
    {0x2B, 0x00}    // DAC off
};

static const u8 slotReset[][2] =
{
    {0x30, 0x00},   // DT1 - MUL
    {0x40, 0x7F},   // TL set to max (silent)
    {0x50, 0x00},   // RS - AR
    {0x60, 0x00},   // AM - D1R
    {0x70, 0x00},   // D2R
    {0x80, 0xFF},   // D1L - RR set to max
    {0x90, 0x00}    // SSG-EG
};

static const u8 channelReset[][2] =
{
    {0xA0, 0x00},   // Freq LSB
    {0xA4, 0x00},   // Block - Freq MSB
    {0xA8, 0x00},   // Freq LSB - CH3 spe
    {0xAC, 0x00},   // Block - Freq MSB - CH3 spe
    {0xB0, 0x00},   // Feedback - Algo
    {0xB4, 0xC0}    // enable LR output
};


// Writes a list of registers of one channel or slot. Not inlined, so there is only
// one copy of the writes, and called once per list to keep its cost low.
static NO_INLINE __attribute__((noclone)) void writeRegisters(u16 port, u8 offset, const u8 (*regs)[2], u16 num)
{
    do
    {
        YM2612_write((port * 2) + 0, (*regs)[0] | offset);
        YM2612_write((port * 2) + 1, (*regs)[1]);
        regs++;
    }
    while (--num);
}

NO_INLINE void YM2612_reset()
{
    u16 p, ch, sl;
    u16 busTaken;

    busTaken = Z80_getAndRequestBus(TRUE);

    // disable LFO, disable timer & set channel 6 to normal mode, disable DAC
    writeRegisters(0, 0, globalReset, sizeof(globalReset) / sizeof(globalReset[0]));

    for(p = 0; p < 2; p++)
        for(ch = 0; ch < 3; ch++)
            for(sl = 0; sl < 4; sl++)
                writeRegisters(p, (sl * 4) | ch, slotReset, sizeof(slotReset) / sizeof(slotReset[0]));

    for(p = 0; p < 2; p++)
        for(ch = 0; ch < 3; ch++)
            writeRegisters(p, ch, channelReset, sizeof(channelReset) / sizeof(channelReset[0]));

    // ALL KEY OFF
    YM2612_write(0, 0x28);
    for (ch = 0; ch < 3; ch++)
    {
        YM2612_write(1, 0x00 | ch);
        YM2612_write(1, 0x04 | ch);
    }

    if (!busTaken)
        Z80_releaseBus();
}


u8 YM2612_read(const u16 port)
{
    vu8 *pb;

    pb = (u8*) YM2612_BASEPORT;

    return pb[port & 3];
}

u8 YM2612_readStatus()
{
    vu8 *pb;

    // status is on port #0 for YM3438 (all ports for YM2612)
    pb = (u8*) YM2612_BASEPORT;

    return *pb;
}


void YM2612_write(const u16 port, const u8 data)
{
    vs8 *pb;

    pb = (s8*) YM2612_BASEPORT;

    // wait while YM2612 busy
    while (*pb < 0);
    // write data
    pb[port & 3] = data;

    // busy flag is not updated immediatly, force wait (needed on MD2)
    asm volatile ("nop");
    asm volatile ("nop");
    asm volatile ("nop");
    asm volatile ("nop");
    asm volatile ("nop");
}

void YM2612_writeReg(const u16 part, const u8 reg, const u8 data)
{
    vs8 *pb;
    u16 port;

    pb = (s8*) YM2612_BASEPORT;
    port = (part << 1) & 2;

    // wait while YM2612 busy
    while (*pb < 0);
    // set reg
    pb[port + 0] = reg;

    // need a minimum of 12 cycles between address and data write
    asm volatile ("nop");

    // set data
    pb[port + 1] = data;

    // busy flag is not updated immediatly, force wait (needed on MD2)
    asm volatile ("nop");
    asm volatile ("nop");
    asm volatile ("nop");
    asm volatile ("nop");
    asm volatile ("nop");
}


void YM2612_enableDAC()
{
    // enable DAC
    YM2612_writeReg(0, 0x2B, 0x80);
}

void YM2612_disableDAC()
{
    // disable DAC
    YM2612_writeReg(0, 0x2B, 0x00);
}
