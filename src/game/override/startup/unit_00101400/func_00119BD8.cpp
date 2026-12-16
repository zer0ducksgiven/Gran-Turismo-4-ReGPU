#include "types.h"
#include "grid_ext.h"
struct Src { char pad[0x170]; s32 f170, f174, f178; };
struct Sx { char pad[0x130]; char p130[0x40]; s32 f170, f174; };
struct Ent { s64 a; s32 b; s32 c; };
struct Blk { char pad[0x28]; s8 f28, f29, f2a; };
extern "C" {
Src *func_003EEC70(void *, s32);
void func_0042F860(void *, void *);
s64 func_004454C0(void *);
s64 func_004454C8(void *);
s8 SPEC_DATABASE__CarEquipments__getVariationOrder(void *);
}
extern char *D_00622F4C;
extern "C" int gt4_coop_series_seat(void *info); /* GT4 port: runtime/coop_menu.c */
/* GT4 port: grid > 6 cars: the drivers past the sixth, kept for a resume in this session (func_00119AE8) */
struct ChampExtra { s64 key; s32 id; s32 val; };
extern "C" {
extern char g_champ_name[0x20];
extern s32 g_champ_extra;
extern ChampExtra g_champ_extras[GT4_GRID_MAX];
}
extern "C" void func_00119BD8(Sx *selfp, s32 a1) {
    char *self = (char *)selfp;
    char *g = D_00622F4C;
    Blk *blk = (Blk *)(g + 0x38BF8);
    blk->f28 = a1;
    if (a1 != 0) {
        Ent *e = (Ent *)(g + 0x38C28);
        s32 v1 = selfp->f170;
        blk->f29 = v1;
        s32 i = 0;
        s32 v2 = selfp->f174;
        blk->f2a = v2;
        func_0042F860(blk, self + 0x130);
        do {
            Src *s = func_003EEC70(self, i);
            if (i == 0) e->a = func_004454C0(s);
            else e->a = func_004454C8(s);
            i++;
            e->b = SPEC_DATABASE__CarEquipments__getVariationOrder(s);
            e->c = s->f178;
            e++;
        } while (i < 6);
        s32 n = *(s32 *)(self + 0x118) - gt4_coop_series_seat(self); /* (not the other player of a shared series, the last) */
        g_champ_extra = 0;
        if (n > 6 && n <= gt4_champ_slots) {
            for (i = 6; i < n; i++) {
                Src *s = func_003EEC70(self, i);
                g_champ_extras[i].key = func_004454C8(s);
                g_champ_extras[i].id = SPEC_DATABASE__CarEquipments__getVariationOrder(s);
                g_champ_extras[i].val = s->f178;
            }
            for (i = 0; i < 0x20; i++) g_champ_name[i] = (g + 0x38C00)[i];
            g_champ_extra = n;
        }
    } else {
        g_champ_extra = 0;
    }
}
