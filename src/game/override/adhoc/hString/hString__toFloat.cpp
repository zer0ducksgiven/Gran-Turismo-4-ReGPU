#include "types.h"
extern char D_0069E1B0[];
#define EMPTY D_0069E1B0

struct String {
    struct Rep { u32 len, res, ref, selfish; char *data() { return (char *)(this + 1); } };
    char *dat;
    Rep *rep() const { return (Rep *)dat - 1; }
    u32 length() const { return rep()->len; }
    const char *data() const { return dat; }
    void terminate() const { rep()->data()[length()] = 0; }
};

static inline const char *c_str(const String &s) {
    if (s.length() == 0)
        return EMPTY;
    s.terminate();
    return s.data();
}

struct Obj { char pad[0x10]; String name; };
extern "C" double func_005A2F70(const char *);

/* port: the decomp was void and handed atof's double on as an int, so a script string read as a
   number came out as garbage (the garage car's tz became -inf and the car vanished). */
extern "C" f32 hString__toFloat(Obj *o) {
    return (f32)func_005A2F70(c_str(o->name));
}
