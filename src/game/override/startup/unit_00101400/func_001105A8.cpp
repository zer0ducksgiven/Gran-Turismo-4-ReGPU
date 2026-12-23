/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "rygar.h"
extern "C" void gt4_dtor_func_003647A0(void *, int) __asm__("_func_003647A0");
typedef int s32;
typedef unsigned int u32;
typedef unsigned char u8;
typedef long long s64;

struct Entry { char pad[0x20]; s64 key; };
struct Grid { char pad[8]; Entry **entries; };
struct Result { s32 mode; u32 time; };
struct Course {
    char pad0[0x60];
    Grid *grid;
    char pad64[0xC];
    void *spec;
    char pad74[0x88 - 0x74];
    Result result;
};

/* GT4 port: the race is a PS2 (gcc 2.96) object: its virtual table pointer is at 0x64 and each
   entry is {short delta, short index, fn}; getRank is the entry at 0x300. Called as a C++ virtual,
   clang read the table pointer at offset 0, got 0 and crashed after a licence test that awarded a
   trophy (the only path here). */
struct VEntryR { short delta; short index; s32 (*fn)(void *, s32 *); };
class RaceB {
public:
    char pad0[0x64];
    char *vtbl;
    s32 getRank(s32 *count) { VEntryR *e = (VEntryR *)(vtbl + 0x300); return e->fn((char *)this + e->delta, count); }
};
class Race : public RaceB {
public:
    char pad1[0x6C - 0x68];
    Course *course;
};

struct ShowRoomCar {
    s32 f0;
    char f4;
    void *f8;
    ShowRoomCar() __asm__("_func_00364760");
    ShowRoomCar(const ShowRoomCar &);
    ~ShowRoomCar() { gt4_dtor_func_003647A0(this, 2); } /* GT4 port: gcc 2.96 in-charge flag */
    void set(s64 *key, s32 flag) __asm__("_func_00364868");
    s32 getParam(s32 *out, s32 id, s32 flag) __asm__("_func_00364E90");
    s32 getValue(s32 id) __asm__("_func_00364FA8");
};

struct Record {
    s32 date;
    s32 car;
    s32 course;
    s32 f0C;
    s32 f10;
    s32 f14;
    s32 f18;
    u32 time;
    s32 rank;
    s32 count;
    const char *name;
    s32 f2C;
};

extern char *D_00622F4C;
extern char D_0068D308[];

extern "C" void func_0010F718(Record *, char *) throw();
extern "C" void func_0043AFB0(char *, s64);
extern "C" void func_00430A58(void *, s32, s32);
extern "C" void *func_00430D20(void *, s32);
extern "C" void func_004320B8(void *, u32, s32, char *);
extern "C" void *func_004323D0(void *, s32);
extern "C" s64 func_004454C0(s64 *);
extern "C" s32 SPEC_DATABASE__RaceSpec__getRaceLabel(void *);
extern "C" s32 func_004472A0(void *);
extern "C" s32 func_004482C0(unsigned long long);
extern "C" s32 func_00448398(s32);
extern "C" s32 func_0044AC20(...);

extern "C" void func_001105A8(Race *self, s32 *bestKind, u32 *bestTime) {
    s32 kind = 13;
    Course *course = self->course;
    Result *res = &course->result;
    u32 time = res->time;
    s32 label = SPEC_DATABASE__RaceSpec__getRaceLabel(course->spec);
    s32 name = func_004472A0(course->spec);
    switch (res->mode) {
    case 2:
        kind = 9;
        break;
    case 3:
        kind = 10;
        break;
    case 4:
        kind = 11;
        break;
    }
    if (kind == 13) return;
    if (time < *bestTime) {
        *bestKind = kind;
        *bestTime = time;
    }
    char **g = &D_00622F4C;
    func_00430A58(func_00430D20(*g + 0x13E28, label), 1, (u8)kind);
    struct { s32 v; char pad[60]; } count__gt4buf; /* GT4 port: the callee fills a stack buffer here, not one word */
    s32 &count = count__gt4buf.v;
    s32 rank = self->getRank(&count);
    s64 *key = &course->grid->entries[0]->key;
    ShowRoomCar car;
    car.set(key, 0);
    count -= 1;
    rank -= 4;
    char blk[0x20];
    Record rec;
    struct { s32 v; char pad[60]; } out__gt4buf; /* GT4 port: the callee fills a stack buffer here, not one word */
    s32 &out = out__gt4buf.v;
    rec.date = func_0044AC20(self, bestKind, bestTime);
    rec.car = func_004482C0(func_004454C0(key));
    rec.course = func_00448398(name);
    rec.f0C = 0;
    rec.f10 = car.getParam(&out, 0x7073, 0);
    rec.f14 = car.getValue(0x6B67);
    rec.f18 = 2;
    rec.time = time;
    rec.rank = rank;
    rec.count = count;
    rec.name = D_0068D308;
    func_0010F718(&rec, blk);
    func_004320B8(func_004323D0(*g + 0x26F30, label + 2), time, (u8)kind, blk);
    /* GT4 port (Rygar Edition): a Circuit Experience trial pays its cups once: into the career's credits
       (MGame::incMoney) and its total of prize money (func_0011C328) */
    if (int credits = gt4_rygar_ce_paid((const char *)label, time, kind)) {
        func_0043AFB0(*g + 0x348, credits);
        *(s64 *)(*g + 0x390) += credits;
    }
}
