/* A campaign's dealers, the game's side (include/campaign.h, src/hal/campaign/dealers.cpp): what its own used cars cost. */
#include "../include/campaign.h"

typedef int s32;
typedef unsigned int u32;
typedef long long s64;

s32 func_00441248(s32 car);                           /* the car's setup */
s64 func_004454C0(s32 setup);                         /* its model */

/* A car is known by its model and mileage: the purchase pages copy the lot's car (as used_lots.c) */
enum { kNotes = 256 };
static struct
{
    s64 id;
    u32 odometer;
    s32 price;
} g_notes[kNotes];
static s32 g_next;

static s32 note_of(void *car)
{
    const s64 id = func_004454C0(func_00441248((s32)car));
    const u32 run = *(u32 *)((char *)car + 0x4A0);
    s32 i;
    for (i = 0; i < kNotes; i++)
        if (g_notes[i].id == id && g_notes[i].odometer == run && g_notes[i].price)
            return i;
    return -1;
}

void gt4_campaign_used_note(void *car, int price)
{
    s32 i = note_of(car);
    if (price < 0)
    {
        if (i >= 0)
            g_notes[i].price = 0;
        return;
    }
    if (i < 0)
    {
        i = g_next;
        g_next = (g_next + 1) % kNotes;
    }
    g_notes[i].id = func_004454C0(func_00441248((s32)car));
    g_notes[i].odometer = *(u32 *)((char *)car + 0x4A0);
    g_notes[i].price = price + 1; /* 0 is an empty note */
}

int gt4_campaign_used_price(void *car, int price)
{
    const s32 i = car ? note_of(car) : -1;
    return i < 0 ? price : g_notes[i].price - 1;
}
