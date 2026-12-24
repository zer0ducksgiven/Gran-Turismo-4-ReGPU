/* A car's code, from the number of its label at +0x14.
 * GT4 port: "" for a car that isn't in the tables (one of Spec II's, without its data): its callers measure the text. */
typedef int s32;

extern s32 func_00441248(s32 a);
extern s32 func_00445350(s32 a);

struct func_00145AB8_arg0 {
    char pad0[0x14];
    s32 unk14;
};

static const char kNone[] = "";

s32 func_00145AB8(void *self) {
    s32 code = func_00445350(func_00441248(((struct func_00145AB8_arg0 *)self)->unk14));
    return code ? code : (s32)kNone;
}
