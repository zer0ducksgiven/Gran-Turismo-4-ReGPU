/* Counts the rivals (driver slots from +0x480, 0x188 apart) with at least the player's points (+0x2F8).
 * GT4 port: grid > 6 cars: every rival in the championship (the entry count at +0x118 less the player;
 * 5 in the game) */
#include "types.h"
#include "grid_ext.h"
struct Obj003EF2D8 {
    char pad[0x2F8];
    s32 unk2F8;
};
extern "C" s32 func_003EF298(char *info);
extern "C" int gt4_coop_series_friend(void *info);
extern "C" s32 func_003EF2D8(struct Obj003EF2D8 *self)
{
    s32 *record = (s32 *)((char *)self + 0x480);
    s32 count = 0;
    s32 n = *(s32 *)((char *)self + 0x118);
    s32 i;
    if (gt4_coop_series_friend(self) && func_003EF298((char *)self)) return 0; /* GT4 port: co-op: won by both */
    if (n > gt4_champ_slots) n = gt4_champ_slots;
    if (n < 6) n = 6;
    for (i = 0; i < n - 1; i++) {
        s32 recordValue = *record;
        record = (s32 *)((char *)record + 0x188);
        if (recordValue >= self->unk2F8) {
            count = count + 1;
        }
    }
    return count;
}
