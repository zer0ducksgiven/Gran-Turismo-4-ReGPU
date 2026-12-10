#include "types.h"

struct Mgr {
    char pad[0x1E0];
    s32 f1E0;
};

struct Rec {
    s32 a;
    s32 b;
    s32 name;
    s32 pad[5];
};

extern Mgr D_006235A8;
extern char D_006A6FA8[];
/* GT4 port: func_00447F48 takes a 64-bit id (two stack words natively); an int id made it read the row pointer as the high word and write the row through a stray pointer */
extern "C" s32 func_00447F48(unsigned long long, Rec *);
extern "C" const char *func_00449CD8(s32, s32);

/* GT4 port: the key is the whole 64-bit id too (the EE passes $a0 straight through); an s32 here dropped
   the table word, so course names and attributes came from table 0 (a nil widget actor on a pre-race page) */
extern "C" const char *func_00447F08(long long key) {
    struct { Rec v; char pad[64]; } rec__gt4buf; /* GT4 port: room past the row */
    Rec &rec = rec__gt4buf.v;
    const char *r;
    if (func_00447F48((unsigned long long)key, &rec) == 0)
        r = D_006A6FA8;
    else
        r = func_00449CD8(D_006235A8.f1E0, rec.name);
    return r;
}
