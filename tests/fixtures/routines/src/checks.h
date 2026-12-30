/* Shared by the files of the routines fixture. */
#include <genesis.h>

extern volatile u32 fixtureFrames;

void begin(u16 base);
void check(bool ok);
u32 value32(void);

void heapChecks(void);
void textChecks(void);
void extraChecks(void);
