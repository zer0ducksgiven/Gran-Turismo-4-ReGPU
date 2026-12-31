/* GT4 port: the end of a championship's last round, in C in place of the recompiled code (as func_00119CB8 for the
   others) so that co-op can share it: the round's credits as an event's, and the championship is won by both when
   either player has most points (func_003EF298, func_003EF2D8). Here and not among the overrides: the decomp has no source
   for it, and an override of a function it does not have is not built. */
typedef unsigned char u8;
typedef int s32;
typedef unsigned int u32;
typedef long long s64;
typedef struct Cfg { char pad[0x5B6]; u8 b5B6; } Cfg;
typedef struct C0 { char pad[0x18]; Cfg *p18; } C0;
typedef struct B8 { C0 *p0; } B8;
typedef struct A60 { char pad[8]; B8 *p8; } A60;
typedef struct Row { char pad[0x2C]; short f2C; } Row;
typedef struct S1 { char pad[0x60]; A60 *p60; char pad64[0xC]; Row *p70; } S1;
typedef struct Arg1 { char pad[0x6C]; S1 *p6C; } Arg1;
typedef struct Arg1b { char pad[0xCC8]; s32 fCC8; } Arg1b;
typedef struct Arg0 { char pad[0x4A4]; s32 f4A4, f4A8, f4AC; } Arg0; /* the round's prize, the championship's, the place in it */
typedef struct Rec { char pad[0x48]; s64 f48; } Rec;
extern char *D_00622F4C;
s32 func_00110570(S1 *, s32);
void func_0011A168(Arg0 *, s32, Arg1 *);
s32 func_0035E3F0(Cfg *);
void RaceEntryBase__sortByRank(A60 *);
u8 RaceOrganization__getScore(S1 *, s32);
s32 RaceOrganization__getPreScore(S1 *, s32);
void func_003EEFE0(s32, S1 *);
void func_003EF1E8(s32, S1 *);
s32 func_003EF298(s32);
s32 func_003EF2D8(s32);
void func_0042F270(void *, s32, u8, u8, s32);
s32 func_00430A20(void *, s32);
void func_00430A58(void *, s32, u8);
void *func_00430D20(void *, s32);
void func_0043AFF0(void *, u32);
s32 SPEC_DATABASE__RaceSpec__getRaceLabel(void *);
s32 func_004475A8(void *, u32);
int gt4_coop_friend_won(int place);
int gt4_rygar_bonus(const char *race, int credits); /* src/hal/rygar/rygar.cpp */
void func_00119F28(Arg0 *screen, s32 info, Arg1 *session) {
    const s32 mode = ((Arg1b *)session)->fCC8;
    S1 *state = session->p6C;
    const s32 name = SPEC_DATABASE__RaceSpec__getRaceLabel(state->p70);
    char *globals = D_00622F4C;
    char *result = globals + 0x348;
    void *round = func_00430D20(globals + 0x13E28, name);
    void *series = func_00430D20(globals + 0x13E28, info + 0x130);
    s32 rank = -1, amount = 0, grand = 0, time;
    u8 what = 14;
    RaceEntryBase__sortByRank(state->p60);
    if (state->p60->p8->p0->p18->b5B6 == 0) {
        func_003EF1E8(info, state);
        func_0043AFF0(result, 0);
    } else {
        func_003EEFE0(info, state);
        rank = func_00110570(state, 0);
        const int shared = gt4_coop_friend_won(rank);
        if (shared) rank = 0;
        amount = func_004475A8(state->p70, rank);
        func_0043AFF0(result, rank + 1);
        if (mode == 0 || mode == 2) func_00430A20(round, shared ? (u8)RaceOrganization__getPreScore(state, 0) : RaceOrganization__getScore(state, 0));
    }
    time = func_0035E3F0(state->p60->p8->p0->p18);
    if (func_003EF298(info) != 0) {
        what = 0;
        grand = gt4_rygar_bonus((const char *)name, state->p70->f2C * 100);
        func_00430A58(series, 2, 0);
    }
    ((Rec *)result)->f48 += amount + grand;
    func_0042F270(globals + 0x568, name, rank < 0 ? 15 : (u8)rank, what, time);
    func_00430A58(round, 2, (u8)rank);
    screen->f4A8 = grand;
    screen->f4A4 = amount;
    screen->f4AC = func_003EF2D8(info);
    func_0011A168(screen, info, session);
}
