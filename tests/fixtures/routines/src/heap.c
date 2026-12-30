/*
 * The dynamic memory allocator, object pools and objects.
 */
#include "checks.h"

#define BLOCKS      16

/* free and allocated bytes with nothing of these checks allocated */
static u16 total;
static u16 initialFree;

static bool intact(void)
{
    return (u16) (MEM_getFree() + MEM_getAllocated()) == total;
}

static void fill(u8 *block, u16 size, u8 value)
{
    for (u16 i = 0; i < size; i++)
        block[i] = value + i;
}

static bool filled(const u8 *block, u16 size, u8 value)
{
    for (u16 i = 0; i < size; i++)
        if (block[i] != (u8) (value + i))
            return FALSE;
    return TRUE;
}

static void allocate(void)
{
    static u8 *block[BLOCKS];
    static u16 size[BLOCKS];

    begin(13000);
    check(MEM_alloc(0) == NULL);

    /* random allocations and releases: blocks keep their content */
    for (u16 n = 0; n < 600; n++)
    {
        const u16 slot = value32() % BLOCKS;

        begin(13100);
        if (block[slot])
        {
            check(filled(block[slot], size[slot], slot * 17));
            MEM_free(block[slot]);
            block[slot] = NULL;
        }
        else
        {
            size[slot] = 1 + value32() % ((n % 7) ? 200 : 3000);
            block[slot] = MEM_alloc(size[slot]);
            check(block[slot] && !((u32) block[slot] & 1));
            if (block[slot])
                fill(block[slot], size[slot], slot * 17);
        }
        check(intact());
    }

    for (u16 slot = 0; slot < BLOCKS; slot++)
    {
        MEM_free(block[slot]);
        block[slot] = NULL;
    }

    /* everything is one block again */
    begin(13200);
    MEM_pack();
    check(MEM_getFree() == initialFree);
    check(MEM_getLargestFreeBlock() == initialFree);

    /* sizes which do not fit with the 2 bytes of the block header */
    begin(13300);
    const u16 huge[] = { 0xFFFF, 0xFFFE, 0xFFFD, 0xFFFC, initialFree };
    for (u16 i = 0; i < 5; i++)
    {
        void *p = MEM_alloc(huge[i]);

        check(p == NULL);
        check(intact() && (MEM_getFree() == initialFree));
    }
}

/* allocates a block at a given offset in the hole left before a used block */
static void allocateAt(u16 offset, u16 size)
{
    u8 *hole = MEM_alloc(200);
    u8 *after = MEM_alloc(50);

    fill(after, 50, 0x40);
    MEM_free(hole);

    const u32 address = (u32) hole - 2 + offset;
    u8 *p = MEM_allocAt(address, size);

    /* the address is that of the block header */
    check((u32) p == address + 2);
    check(intact());
    if (p)
        fill(p, size, 0x80);

    /* the rest of the hole can be used without reaching the block after it */
    u8 *rest = NULL;
    const u16 left = 202 - offset - (size + 2);

    if (left > 2)
    {
        rest = MEM_alloc(left - 2);
        check(rest != NULL);
        if (rest)
            fill(rest, left - 2, 0x10);
    }

    check(filled(after, 50, 0x40));
    check(intact());

    MEM_free(rest);
    MEM_free(p);
    MEM_free(after);
    MEM_pack();
    check(MEM_getFree() == initialFree);
}

static void allocateFixed(void)
{
    begin(14000);
    allocateAt(0, 40);
    begin(14100);
    allocateAt(20, 40);
    begin(14200);
    allocateAt(100, 100);

    /* in the last free block, and in a used block */
    begin(14300);
    u8 *used = MEM_alloc(100);
    u8 *end = MEM_alloc(10);
    const u32 address = (u32) end + 100;

    MEM_free(end);
    u8 *p = MEM_allocAt(address, 30);
    check((u32) p == address + 2);
    check(intact());
    MEM_free(p);

    check(MEM_allocAt((u32) used + 10, 20) == NULL);
    check(intact());
    check(MEM_allocAt((u32) used + 200, 0xFFFF) == NULL);
    check(intact());
    MEM_free(used);
    MEM_pack();
    check(MEM_getFree() == initialFree);
}

#define OBJECTS     10

static u16 updates[OBJECTS];

typedef struct
{
    Object;
    u16 id;
} Item;

static Pool *items;

static void countUpdate(Object *object)
{
    updates[((Item *) object)->id]++;
}

static void releaseSelf(Object *object)
{
    updates[((Item *) object)->id]++;
    OBJ_release(items, object, TRUE);
}

/* the allocated part of the stack holds exactly the objects of the set */
static bool stackHolds(Pool *pool, void **object, u16 num)
{
    void **first = POOL_getFirst(pool);
    u16 count = 0;

    for (u16 i = 0; i < num; i++)
    {
        u16 found = 0;

        if (!object[i]) continue;
        count++;
        for (u16 j = 0; j < POOL_getNumAllocated(pool); j++)
            found += first[j] == object[i];
        if (found != 1)
            return FALSE;
    }

    return count == POOL_getNumAllocated(pool);
}

static void pools(void)
{
    void *object[OBJECTS];

    begin(15000);
    Pool *pool = POOL_create(OBJECTS, 7);
    check(pool && (pool->objectSize == 8) && (POOL_getFree(pool) == OBJECTS));

    for (u16 i = 0; i < OBJECTS; i++)
    {
        object[i] = POOL_allocate(pool);
        fill(object[i], 7, i * 16);
    }
    check(POOL_allocate(pool) == NULL);
    check(POOL_getNumAllocated(pool) == OBJECTS);
    check(stackHolds(pool, object, OBJECTS));

    for (u16 n = 0; n < 200; n++)
    {
        const u16 i = value32() % OBJECTS;

        begin(15100);
        if (object[i])
        {
            check(filled(object[i], 7, i * 16));
            check(POOL_find(pool, object[i]) >= 0);
            POOL_release(pool, object[i], TRUE);
            object[i] = NULL;
        }
        else
        {
            object[i] = POOL_allocate(pool);
            check(object[i] != NULL);
            fill(object[i], 7, i * 16);
        }
        check(stackHolds(pool, object, OBJECTS));
    }

    begin(15200);
    POOL_destroy(pool);
    MEM_pack();
    check(MEM_getFree() == initialFree);

    /* a bank or a stack of more than 64 KB cannot be allocated */
    begin(15300);
    check(POOL_create(1000, 100) == NULL);
    check(POOL_create(20000, 2) == NULL);
    check(POOL_create(1, 0xFFFF) == NULL);
    MEM_pack();
    check(intact() && (MEM_getFree() == initialFree));
}

static void objects(void)
{
    Item *item[OBJECTS];

    begin(16000);
    items = OBJ_createObjectPool(OBJECTS, sizeof(Item));

    for (u16 i = 0; i < OBJECTS; i++)
    {
        item[i] = (Item *) OBJ_create(items);
        item[i]->id = i;
        OBJ_setUpdateMethod((Object *) item[i], (i & 1) ? releaseSelf : countUpdate);
    }
    check(OBJ_create(items) == NULL);

    /* every object is updated once, also when some release themselves */
    OBJ_updateAll(items);
    for (u16 i = 0; i < OBJECTS; i++)
        check(updates[i] == 1);
    check(POOL_getNumAllocated(items) == OBJECTS / 2);

    OBJ_updateAll(items);
    for (u16 i = 0; i < OBJECTS; i++)
        check(updates[i] == ((i & 1) ? 1 : 2));

    POOL_destroy(items);
    MEM_pack();
    check(MEM_getFree() == initialFree);
}

void heapChecks(void)
{
    MEM_pack();
    initialFree = MEM_getFree();
    total = initialFree + MEM_getAllocated();

    allocate();
    allocateFixed();
    pools();
    objects();
}
