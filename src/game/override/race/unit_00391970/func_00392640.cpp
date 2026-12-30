/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
typedef int s32;
typedef short s16;
typedef float f32;

struct Vec { f32 x, y, z, w; };
struct Listener { unsigned char flipx, flipy; short pad; f32 x, y, z; f32 w; };
struct Voice { char pad0[0x3C]; s32 volume; s32 pitch; char pad44[4]; s32 f48; s16 panL; s16 panR; s32 key; };
struct SePlayer { char b[0x20]; };
struct VoiceParam { f32 volume; f32 pitch; f32 f8; };
struct PlayerParam { f32 volume; f32 pitch; };
struct GroupParam { Vec pos; char pad10[0x14]; PlayerParam players[11]; char pad7C[4]; };
struct Info {
    char pad0[4];
    s32 key;
    f32 scale;
    char padC[4];
    Vec pos[3];
    s32 posIndex[3];
    VoiceParam voices[2];
    PlayerParam players[2];
    VoiceParam voice2;
    PlayerParam smooth[3];
    char pad98[8];
    GroupParam groups[4];
    f32 levels[11];
};
struct Group { Listener listener; SePlayer players[11]; f32 level[11]; };
struct Self {
    char pad0[0x14];
    Listener listener0;
    Voice *voices[2];
    char pad30[0x278 - 0x30];
    SePlayer players[2];
    Listener listener2;
    Voice *voice2;
    char pad2D0[0x3F4 - 0x2D0];
    Listener listener1;
    SePlayer smooth[3];
    f32 smoothLevel[3];
    Group groups[4];
};
struct Trigger { s32 id; s32 channel; };

extern "C" f32 RaceCarSound__getMasterVolume(...);
extern "C" f32 func_00391AF0(Vec *, Listener *, f32 *, f32 *, s32);
extern "C" void SePlayer__Stop(SePlayer *, s32);
extern "C" void SePlayer__Play(SePlayer *, s32, s32, s32, f32, f32, f32);
extern "C" void func_00392EB8(void *, s32, f32, f32, f32, f32);
extern f32 RaceCarSound__external_volume_;
extern f32 D_006213E4;
extern signed char D_0088F2C0[];
extern Trigger D_00621418[];

/* Volume helpers shared with func_00392EB8: a gain in [-1, 1] becomes a 31-bit volume. */
static inline s32 clampMax(s32 x, s32 limit) { return limit < x ? limit : x; }
static inline s32 volume(f32 p) {
    if (p < 0.0f) p = -p;
    f32 magnitude = p;
    if (magnitude >= 1.0f) return 0x7FFFFFFE;
    return clampMax((s32)(magnitude * 2147483520.0f), 0x7FFFFFFE);
}
static inline s32 toVolume(f32 gain) { return clampMax(volume(gain), 0x7FFFFFFE); }
/* Hardware voice pan, 14 bits signed. */
static inline s32 pan(f32 f) {
    s32 v = (s32)(f * 16383.0f);
    if (v >= 0x3FFF) return 0x3FFE;
    if (v < -0x3FFF) return -0x3FFF;
    return v;
}
/* Hardware voice pitch, 4.12 fixed point clamped to [0, 0x3FFF]. */
static inline s32 pitch(f32 f) {
    s32 v = (s32)(f * 4096.0f);
    if (v < 0) return 0;
    if (v < 0x4000) return v;
    return 0x3FFF;
}
static inline f32 clamp1(f32 v) { return v < -1.0f ? -1.0f : (1.0f < v ? 1.0f : v); }


/* GT4 port: grid > 6 cars. GT4's engine playback pool holds 24 entries, three per car, two hardware voices
 * an entry; a race of six takes 18 of them, which leaves SPU2 voices for everything else (the pause and
 * menu sounds, the crowd). With a bigger grid the entries go to the six cars heard loudest, as in a race
 * of six: every frame each car reports its engine channel's distance gain, cars ranked in the top six on
 * the last frame take entries when they have none and fewer than six cars hold them, and a car gives its
 * entries back when it falls two places below that, or one place when more than six hold them or a car in
 * the top six found the pool empty and is heard half as loud again. (Eight cars holding all 24 take all
 * 48 voices.) Entries go out and come back the way RaceCarSound::playStart and ::playStop take and free
 * them. */
extern "C" void *func_00559808(...);                 /* take a pool entry (0: all 24 busy) */
extern "C" void func_00559470(void *, s32, s32, s32); /* set it up from the car's sound table */
extern "C" void func_00559330(void *);               /* start it */
extern "C" void func_00559378(void *);               /* stop its voices, free it */

#define SND_CARS 6   /* cars with engine voices, as in a race of six */
#define SND_MAX GT4_GRID_MAX
static const void *g_curSelf[SND_MAX], *g_lastSelf[SND_MAX];
static f32 g_curScore[SND_MAX], g_lastScore[SND_MAX];
static f32 g_lastSorted[SND_MAX]; /* the last frame's, the loudest first */
static int g_curN, g_lastN;
static bool g_asLast = true; /* this frame's cars so far are the last one's, in its order: none of them needs looking for */
static f32 g_curWant, g_lastWant; /* the loudest car that found the pool empty (0: none) */
static int g_curHeld, g_lastHeld; /* cars holding engine entries, counted as the frame goes */
static int g_change; /* takes less gives back this frame */

static void **engineHandle(Self *self, int i) /* the car's three pool entries */
{
    return i < 2 ? (void **)&self->voices[i] : (void **)&self->voice2;
}
static s32 engineSource(Self *self, int i) /* each entry's sound table (RaceCarSound::playStart) */
{
    return i < 2 ? *(s32 *)((char *)self + 0x34 + i * 0x124) : *(s32 *)((char *)self + 0x2D4);
}
static void engineRelease(Self *self)
{
    for (int i = 0; i < 3; i++) {
        void **h = engineHandle(self, i);
        if (*h) { func_00559378(*h); *h = 0; }
    }
}
static int engineTake(Self *self)
{
    void *got[3];
    for (int i = 0; i < 3; i++) {
        got[i] = func_00559808(self);
        if (!got[i]) { /* not three free: give back what was taken */
            while (i--) func_00559378(got[i]);
            return 0;
        }
    }
    for (int i = 0; i < 3; i++) {
        func_00559470(got[i], engineSource(self, i), 0, 0);
        func_00559330(got[i]);
        *engineHandle(self, i) = got[i];
    }
    return 1;
}
/* false: one of the cars past the loudest 16 in a field of more than 64. All a car's other sounds (tyres, wind, exhaust: some twenty)
   share 48 records with every other car's, so six cars' are more than there is room for; asking for all of 128 cars' every frame
   only had them push each other out. */
static bool engineArbitrate(Self *self, f32 score)
{
    int i, rank;
    if (!gt4_grid_on() || gt4_grid_cars() <= GT4_GRID_GAME)
        return true;
    if (!*(s32 *)((char *)self + 0xB38)) /* not playing (RaceCarSound::playStart not run, or stopped) */
        return true;
    /* a car twice: a new frame */
    if (g_curN && g_curSelf[0] == self)
        i = 0;
    else if (g_asLast && g_curN < g_lastN && g_lastSelf[g_curN] == self)
        i = g_curN;
    else
        for (i = 0; i < g_curN; i++)
            if (g_curSelf[i] == self) break;
    if (i < g_curN || g_curN == SND_MAX) {
        for (i = 0; i < g_curN; i++) {
            const f32 loud = g_curScore[i];
            int k = i;
            g_lastSelf[i] = g_curSelf[i]; g_lastScore[i] = loud;
            for (; k > 0 && g_lastSorted[k - 1] < loud; k--) g_lastSorted[k] = g_lastSorted[k - 1];
            g_lastSorted[k] = loud;
        }
        g_asLast = true;
        g_lastN = g_curN; g_lastWant = g_curWant; g_lastHeld = g_curHeld;
        g_curN = 0; g_curWant = 0.0f; g_curHeld = 0; g_change = 0;
    }
    i = g_curN;
    g_curSelf[g_curN] = self; g_curScore[g_curN++] = score;
    if (i >= g_lastN || g_lastSelf[i] != self) {
        g_asLast = false;
        for (i = 0; i < g_lastN; i++)
            if (g_lastSelf[i] == self) break;
    }
    if (i == g_lastN) /* not heard last frame: wait for a ranking */
        return gt4_grid_cars() <= 64;
    rank = 0;
    while (rank < g_lastN && rank < 32 && g_lastSorted[rank] > score) rank++; /* (past 32: what comes after makes no difference) */
    if (rank < g_lastN && rank < 32 && g_lastSorted[rank] == score)
        for (int j = 0; j < i; j++)
            if (g_lastScore[j] == score) rank++;
    int held = self->voices[0] || self->voices[1] || self->voice2;
    if (held) {
        if (rank >= SND_CARS + 2 || (rank >= SND_CARS && (g_lastHeld > SND_CARS || score * 1.5f < g_lastWant)))
            { engineRelease(self); held = 0; g_change--; }
    } else if (rank < SND_CARS && g_lastHeld + g_change < SND_CARS) {
        if (engineTake(self)) { held = 1; g_change++; }
        else if (score > g_curWant) g_curWant = score;
    }
    if (held) g_curHeld++;
    return held || rank < 16 || gt4_grid_cars() <= 64;
}

/* Ends a sound that a car had while it was near: its record plays on as it was last told. Not one that has gone to another car since
   (as SePlayer__Play looks) */
static void hush(SePlayer &player)
{
    s32 *p = (s32 *)&player;
    const s32 record = p[1] ? p[5] : p[6], serial = record ? *(s32 *)(record + (p[1] ? 0x5C : 0x18)) : 0;
    if (!record) return;
    if (serial != p[7]) p[p[1] ? 5 : 6] = 0;
    else SePlayer__Stop(&player, 0);
}

/*
 * Car sound mixer, run once per frame (inferred). Positions the three source points of the car
 * (info->pos picked by posIndex) against their listeners to get a gain and a left/right pan per
 * channel; channel 0 drives the two hardware voices and two sound players, channel 2 a third
 * hardware voice, channel 1 three players whose level eases toward the target (up 0.025, down
 * 0.05 per frame). Then each of four extra groups is positioned the same way and its enabled
 * players (D_0088F2C0) are played, the ones from index 3 on with the same smoothing. Last, every
 * trigger whose level reaches the threshold D_006213E4 fires func_00392EB8 on its channel.
 */
extern "C" void gt4_backfire_play(void *self, f32 gain, f32 x, f32 y, int simulated); /* src/game/runtime/backfire.c */
extern "C" void gt4_engine_voices(void *first, void *second, void *exhaust, const f32 *gain); /* src/game/runtime/engine_synth.c */
extern "C" int gt4_engine_simulated(void);
extern "C" void gt4_engine_bang(int size);
extern "C" f32 gt4_gearbox_play(f32 gain, f32 x, f32 y); /* src/game/runtime/gearbox.c: how much of the engine is heard */
extern "C" void func_00392640(Self *self, Info *info) {
    const int simulated = gt4_engine_simulated(); /* GT4 port: this car's engine is */
    f32 px[3], py[3], atten[3], gain[4];
    f32 amp;
    s32 key = info->key;
    f32 master = RaceCarSound__getMasterVolume(self, info) * RaceCarSound__external_volume_;
    f32 scale = master * info->scale;
    Vec *pos = info->pos;
    s32 src0 = info->posIndex[0], src1 = info->posIndex[1], src2 = info->posIndex[2];
    atten[0] = func_00391AF0(&pos[src0], &self->listener0, &px[0], &py[0], 0);
    atten[1] = func_00391AF0(&pos[src1], &self->listener1, &px[1], &py[1], 2);
    atten[2] = func_00391AF0(&pos[src2], &self->listener2, &px[2], &py[2], 1);
    for (int i = 0; i < 3; i++) gain[i] = clamp1(atten[i] * scale);
    bool near; /* GT4 port: near enough for its other sounds */
    { /* GT4 port: grid > 6 cars: the engine pool goes to the cars heard loudest */
        f32 heard = atten[0] < 0.0f ? -atten[0] : atten[0];
        near = engineArbitrate(self, heard);
    }
    f32 chanGain = gain[0], chanX = px[0], chanY = py[0];
    const f32 alive = gt4_gearbox_play(gain[0], px[0], py[0]); /* GT4 port: Rygar Edition's real gearboxes: 0 once it has stalled */
    for (int i = 0; i < 2; i++) {
        const VoiceParam &param = info->voices[i];
        amp = chanGain * param.volume * alive;
        s32 vol = toVolume(amp);
        Voice *v = self->voices[i];
        if (!v) continue; /* GT4 port: grid > 6 cars: no engine pool entry this frame (engineArbitrate) */
        s32 l = pan(chanX * amp);
        s32 r = pan(chanY * amp);
        v->panL = l;
        v->panR = r;
        v->pitch = pitch(param.pitch);
        v->f48 = (s16)(s32)param.f8;
        v->volume = vol;
        v->key = key;
    }
    if (!near && !simulated) { /* (the simulated engine is one car's, and hears of its place from here) */
        for (int i = 0; i < 2; i++) hush(self->players[i]);
        for (int i = 0; i < 3; i++) hush(self->smooth[i]), self->smoothLevel[i] = 0.0f;
        for (int n = 0; n < 4; n++)
            for (int j = 0; j < 11; j++) hush(self->groups[n].players[j]), self->groups[n].level[j] = 0.0f;
        gt4_backfire_play(self, gain[2], px[2], py[2], 0);
        return;
    }
    for (int i = 0; i < 2; i++) {
        const PlayerParam &param = info->players[i];
        SePlayer &player = self->players[i];
        amp = simulated ? 0.0f : chanGain * param.volume * alive; /* (the turbo's and the supercharger's loops; the simulated engine has its own) */
        SePlayer__Play(&player, toVolume(amp), key, 0x40, chanX * amp, chanY * amp, param.pitch);
    }
    chanGain = gain[2]; chanX = px[2]; chanY = py[2];
    if (self->voice2) { /* GT4 port: grid > 6 cars: no engine pool entry this frame */
        const VoiceParam &param = info->voice2;
        amp = chanGain * param.volume * alive;
        s32 vol = toVolume(amp);
        Voice *v = self->voice2;
        s32 l = pan(chanX * amp);
        s32 r = pan(chanY * amp);
        v->panL = l;
        v->panR = r;
        v->pitch = pitch(param.pitch);
        v->f48 = (s16)(s32)param.f8;
        v->volume = vol;
        v->key = key;
    }
    chanGain = gain[1]; chanX = px[1]; chanY = py[1];
    for (int i = 0; i < 3; i++) {
        const PlayerParam &param = info->smooth[i];
        SePlayer &player = self->smooth[i];
        f32 &level = self->smoothLevel[i];
        f32 target = chanGain * param.volume;
        if (level < target) level += 0.025f;
        else level -= 0.05f;
        if (level < target) level = target;
        amp = level;
        SePlayer__Play(&player, toVolume(amp), key, 0x40, chanX * level, chanY * level, param.pitch);
    }
    const signed char *flags = D_0088F2C0;
    for (int n = 0; n < 4; n++) {
        f32 groupX, groupY;
        GroupParam &groupParam = info->groups[n];
        f32 groupGain = clamp1(func_00391AF0(&groupParam.pos, &self->groups[n].listener, &groupX, &groupY, 2) * scale) * master;
        for (int j = 0; j < 11; j++) {
            if (!flags[j]) continue;
            const PlayerParam &param = groupParam.players[j];
            SePlayer &player = self->groups[n].players[j];
            if ((unsigned)j >= 3) {
                f32 &level = self->groups[n].level[j];
                f32 target = groupGain * param.volume;
                if (level < target) level += 0.025f;
                else level -= 0.05f;
                if (level < target) level = target;
                amp = level;
            } else {
                amp = groupGain * param.volume;
            }
            SePlayer__Play(&player, toVolume(amp), key, 0x40, groupX * amp, groupY * amp, param.pitch);
        }
    }
    for (int i = 0; i < 11; i++) {
        f32 level = info->levels[i];
        Trigger *t = &D_00621418[i];
        s32 c = t->channel;
        chanGain = gain[c]; chanX = px[c]; chanY = py[c];
        s32 fire = D_006213E4 <= level;
        if (fire && simulated && (t->id == 49 || t->id == 68)) { gt4_engine_bang((int)(level * 1000)); continue; } /* (GT4's backfires) */
        if (fire) func_00392EB8(self, t->id, level, chanGain, chanX, chanY);
    }
    gain[3] = __builtin_sqrtf(pos[src0].x * pos[src0].x + pos[src0].y * pos[src0].y + pos[src0].z * pos[src0].z);
    const f32 running[4] = {gain[0] * alive, gain[1], gain[2] * alive, gain[3]};
    gt4_engine_voices(self->voices[0], self->voices[1], self->voice2, running); /* GT4 port: the simulated engine */
    gt4_backfire_play(self, gain[2], px[2], py[2], simulated); /* GT4 port: Z-tune's, at the exhaust */
}
