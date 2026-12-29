#include "types.h"
#include "gt4/DynamicsConductorBattle2P.h"
void *memcpy(void *, const void *, unsigned int);

s32 func_0034C210(void *);                          /* extern */
s32 func_003C0E78(s32);                             /* extern */
s32 func_003F12A0(void *);                          /* extern */

/* GT4 port: a rolling practice run (runtime/solo_start.c) is handed over after its three seconds, as a time trial's is
   (DynamicsConductorFreeRun__ProcessLapTimeCommonPre) */
extern char DynamicsConductorFreePractice__vtable[];
extern int gt4port_start_used;
extern void *func_0034C190(void *, s32);
extern s32 Automobile__CountDownRollingStartTimer(void *);
extern s32 func_00345228(void *);
extern s32 func_0035DF80(s32, s32, s32, s32);
static void gt4_hand_over(void *conductor) {
    void *car;
    if (gt4port_start_used != 1 || *(char **)((char *)conductor + 0x10140) != DynamicsConductorFreePractice__vtable)
        return;
    car = func_0034C190(conductor, 0);
    if (Automobile__CountDownRollingStartTimer(car) != 0) {
        func_00345228(car);
        func_0035DF80(*(s32 *)conductor, 4, 0, 0);
    }
}
void DynamicsConductor__ProcessLapTimeCommonPre(struct DynamicsConductorBattle2P *arg0) {
    s32 temp_s1;
    gt4_hand_over(arg0); /* GT4 port */

    if (func_003C0E78(arg0->unk0) != 0) {
        temp_s1 = func_003F12A0(arg0);
        if (func_0034C210(arg0) != 0) {
            arg0->unkF8C0 = temp_s1;
        }
        arg0->unkF898 = (s32) (temp_s1 - arg0->unkF8C0);
    }
}
