/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
extern "C" void *func_00391970(void *, void *) throw();
extern "C" void func_0044CD10(void *, void *);
extern "C" int func_0057DA20(void *, const char *, ...);
extern "C" void func_004627E8();
extern "C" int gt4_grid_bank(void *self, int base, int *owner);
extern char D_006A02D8[], D_006A02F0[], D_00623A50[];
extern char *D_006213F8[];
struct Engine { char pad[4]; char *table; char pad1[4]; int room; int sample; char pad2[4]; int size; char pad3[4]; Engine *link; char inside[0x100]; };
struct Pair { void (*fn)(); void *obj; };

/* GT4 port: grid > 6 cars: the sound files each of the first six banks holds; a car sharing a bank
 * (func_003923A0) loads the same files, so the bank is unchanged and the car sounds like that one */
/* GT4 port: the exhaust's sound is in a folder for its kind: normal0 to 3 for the mufflers (0: the car's own), turbo0 to 3
 * with a turbo kit. The disc has a turbo one only for the engines that GT4 sells a kit for; loading one that is not there
 * crashed. Vspec sells kits for more: they get the nearest sound their engine does have. */
extern "C" int gt4_disc_has(const char *path);
extern "C" int gt4_envint(const char *name);
extern "C" void gt4_dbg(const char *, ...);
static int gt4_exhaust_sound(char *path, int type, int id) {
    int k, muffler = type & 3, turbo = type & 4;
    for (k = 0; k < 8; k++) {
        /* its own; the same with the other mufflers; then the same without the turbo */
        int t = (k < 4 ? turbo : turbo ^ 4) | ((muffler - k) & 3);
        func_0057DA20(path, D_006A02F0, D_006213F8[t], id);
        if (gt4_disc_has(path)) return t;
    }
    return type;
}

/* GT4 port: a mod's engine can have more recordings than the disc's (thirteen at most: the 0x100 bytes of a car's Engine) and
 * bigger ones than a bank's 0x25800 bytes of sound RAM. Its table went over what follows in the car, whose next table's address
 * was then the file's bytes: a crash as the race started. Its recordings went over the next cars' and the course's. Such a table
 * is kept here, and the recordings in the megabyte of the bank past the PS2's 2 MB (src/hal/spu2.cpp). Cars that share a bank
 * have the same files, so the same tables. */
extern "C" int gt4_engine_bank(const char *path, unsigned *table, unsigned *samples); /* hal/disc_volume.cpp */
#define TABLE_MOST 0x1000 /* hal/engine_bank.h */
static char g_tables[GT4_GRID_GAME][2][TABLE_MOST] __attribute__((aligned(16)));
static unsigned bigBank(Engine *engine, const char *path, int bank, int which) /* how much sound RAM the file takes */
{
    unsigned table = 0, samples = 0;
    engine->table = engine->inside;
    engine->room = sizeof engine->inside;
    if (bank < 0 || !gt4_engine_bank(path, &table, &samples)) return 0;
    if (table > sizeof engine->inside) {
        engine->table = g_tables[bank][which];
        engine->room = TABLE_MOST;
    }
    return samples;
}

static int g_donorId[GT4_GRID_GAME], g_donorType[GT4_GRID_GAME];

extern "C" void func_003923D0(char *self, int id, int type) {
    Engine *second = (Engine *)(self + 0x2d0);
    char *buf1 = self + 0xaf8;
    Engine *first = (Engine *)(self + 0x30);
    int sample = *(int *)(self + 0xaf4);
    int owner = 0, k = gt4_grid_bank(self, sample, &owner);
    if (k >= 0 && owner)
        g_donorId[k] = id, g_donorType[k] = type;
    else if (k >= 0)
        id = g_donorId[k], type = g_donorType[k];
    const int bank = k;
    int room = 0x25800;
    func_0057DA20(buf1, D_006A02D8, id);
    char *buf2 = self + 0xb18;
    { /* test runs: GT4_EXHAUST_TYPE=0..7 gives every car that muffler (4..7: with a turbo kit) */
        int force = gt4_envint("GT4_EXHAUST_TYPE");
        if (force >= 0 && force <= 7) type = force;
    }
    k = gt4_exhaust_sound(buf2, type, id);
    if (k != type) gt4_dbg("sound: engine %d has no %s, plays %s", id, D_006213F8[type], D_006213F8[k]);
    func_0057DA20(buf2, D_006A02F0, D_006213F8[k], id);
    if (bigBank(first, buf1, bank, 0) + bigBank(second, buf2, bank, 1) > 0x25800) {
        room = 0x100000;
        sample = 0x200000 + bank * room;
        gt4_dbg("sound: engine %d is a big one: in sound RAM at %06X", id, sample);
    }
    first->sample = sample;
    first->size = room;
    first->link = second;
    second->sample = sample;
    second->size = room;
    Pair pair;
    pair.fn = func_004627E8;
    pair.obj = first;
    func_0044CD10(buf1, &pair);
    pair.fn = func_004627E8;
    pair.obj = second;
    func_0044CD10(buf2, &pair);
    func_00391970(self + 0x154, D_00623A50);
}
