/* compiler: ee-gcc2.96-no-strict-aliasing */
/**
 * Updates arcade / link-battle race result presentation.
 * Sorts race entries by finishing rank and populates the display slots
 * with car icon numbers, car names, and the player rank.
 */
typedef int s32;
#include "grid_ext.h"
/* GT4 port: grid > 6 cars: per-car flag slot of the 6-entry arrays at +0x14 / +0x2C (ids >= 6 live in overflow storage) */
static inline s32 *gt4_res_slot(void *self, unsigned off, int id) { return id < 6 ? (s32 *)((char *)self + off) + id : (s32 *)gt4_grid_slot((void *)((unsigned)self - 0x40000000u), 0x40000000u | off, 4, id); }

struct RaceEntryItem {
    char headerPadding[0x10];
    RaceEntryItem *nextEntry;
    s32 entryIndex;
};

struct RaceEntryList {
    char listPadding[0x14];
    RaceEntryItem *headEntry;
};

extern "C" void RaceEntryBase__sortByRank(RaceEntryList *entryList);
extern "C" void ResultArcade__setPlayerRank(void *resultDisplay, s32 rank) throw();
extern "C" void ResultArcade__setCarName(void *resultDisplay, s32 rank, RaceEntryItem *entryItem);
extern "C" void ResultArcade__setCarIconNumber(void *resultDisplay, s32 rank, s32 iconNum);

extern "C" void func_003DFAE0(void *resultDisplay, void *raceContext) {
    char *displayBase = (char *)resultDisplay;
    s32 currentRank;
    RaceEntryItem *currentEntry = (RaceEntryItem *)raceContext;
    char *slotPtr;
    if (*(s32 *)(displayBase + 0x48) == 0) {
        if (*(s32 *)displayBase != 0) {
            currentRank = 0;
            RaceEntryBase__sortByRank(*(RaceEntryList **)((char *)currentEntry + 0x60));
            currentEntry = (*(RaceEntryList **)((char *)currentEntry + 0x60))->headEntry;
            if (currentEntry != 0) {
                s32 *playerIndexPtr = (s32 *)(displayBase + 4);
                s32 playerRank = -1; /* GT4 port: grid > 6 cars: the player's rank while unfinished (-1: none) */
                if (gt4_grid_on()) {
                    RaceEntryItem *p = currentEntry;
                    s32 r = 0;
                    for (; p != 0; p = p->nextEntry, r++)
                        if (p->entryIndex == *playerIndexPtr) {
                            if (*gt4_res_slot(displayBase, 0x14, p->entryIndex) == 0)
                                playerRank = r;
                            break;
                        }
                }
                slotPtr = displayBase + 0x68;
                do {
                    s32 carIndex = currentEntry->entryIndex;
                    if ((gt4_grid_on() ? *gt4_res_slot(displayBase, 0x14, carIndex) : *(s32 *)((char *)(playerIndexPtr + carIndex) + 0x10)) == 0) {
                        s32 row = currentRank;
                        if (gt4_grid_on()) {
                            /* GT4 port: grid > 6 cars: 6 result rows; the player below 6th takes the last row, others below 6th are not listed */
                            if (currentRank >= 6) {
                                if (carIndex != *playerIndexPtr) goto next;
                                row = 5;
                            } else if (currentRank == 5 && playerRank >= 6 && carIndex != *playerIndexPtr) goto next;
                            slotPtr = displayBase + 0x68 + row * 0xC0;
                        }
                        if (*(s32 *)slotPtr != carIndex) {
                            ResultArcade__setCarIconNumber(resultDisplay, row, carIndex);
                            ResultArcade__setCarName(resultDisplay, row, currentEntry);
                        }
                        if (currentEntry->entryIndex == *playerIndexPtr) {
                            ResultArcade__setPlayerRank(resultDisplay, row);
                        }
                    }
                next:
                    currentEntry = currentEntry->nextEntry;
                    if (!gt4_grid_on())
                        slotPtr += 0xC0;
                    currentRank += 1;
                } while (currentEntry != 0);
            }
        }
    }
}
