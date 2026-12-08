/* Race debug switches the retail build has as decomp overrides, here as wrappers around the
 * translated Spec II functions. Spec II addresses. */
#include "../ee_ctx.h"

extern int gt4_envflag(const char *name);

/* 0x0020F8B0 DynamicsConductor::getEachEntrantInfo_TypicalRace(self, index, a*, b*, kind*, c*)
   (retail 0x0034CE48). GT4_AUTODRIVE=1 hands the player's car to the B-spec driver: a player kind 0
   becomes 1, which takes the same "typical" tail. */
void f_0020F8B0_t(EeCtx *c);
void f_0020F8B0(EeCtx *c)
{
    static int autodrive = -1;
    const uint32_t kind = G32(8);
    f_0020F8B0_t(c);
    if (autodrive < 0)
        autodrive = gt4_envflag("GT4_AUTODRIVE");
    if (autodrive && *(uint32_t *)E_PTR(kind) == 0)
        *(uint32_t *)E_PTR(kind) = 1;
}

/* 0x0026CF58 RaceBase::updateRace (retail 0x00389B08), once a race step. Retail's race loop override
   tells the renderer a race is on; Spec II runs the game's own loop, so without this the renderer's
   menu in-between pictures blended across the race's camera cuts (a red frame at the start). */
extern void gt4_race_step_mark(void);
extern void gt4_pad_race_step(int mode);
extern void gt4s_camera_step(void);
extern int gt4s_hfr_steps;        /* rt/hfr.c */
extern unsigned gt4s_hfr_serial;
void f_0026CF58_t(EeCtx *c);
void f_0026CF58(EeCtx *c)
{
    gt4_race_step_mark();
    gt4s_camera_step(); /* rt/camera.c: Ultracam's springs step once a step */
    /* the PC driving keys (hal/iop_pad.cpp), as retail's updateRace override: the race's mode while
       it runs, -1 while it stands still. Beta offsets: retail 0xCC8 / 0xD48 are 0xD8C / 0xE0C here. */
    {
        const uint32_t self = G32(4);
        const int running = *(int32_t *)E_PTR(self + 0xE0C) == 0;
        gt4_pad_race_step(running ? *(int32_t *)E_PTR(self + 0xD8C) : -1);
        /* the race steps (rt/hfr.c draws in between only then; a paused race has nothing between two
           steps), as retail's updateRace override counts them */
        if (running)
            gt4s_hfr_steps++, gt4s_hfr_serial++;
    }
    f_0026CF58_t(c);
}
