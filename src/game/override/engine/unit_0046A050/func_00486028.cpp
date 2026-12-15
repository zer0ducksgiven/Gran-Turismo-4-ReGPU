#include "mod_events.h"
struct Obj {
    void *data;
};

extern "C" int func_00485F48(Obj *o, void *key);
extern "C" int func_00485FF0(Obj *o, int index, void *value);

/* GT4 port: a text the language files do not have may be a mod event's title (src/hal/mod_events.cpp) */
extern "C" int func_00486028(Obj *o, void *key, void *value) {
    int r = 0;
    if (o->data != 0)
        r = func_00485FF0(o, func_00485F48(o, key), value);
    return r ? r : (int)gt4_modevent_text((const char *)key, (const char *)value);
}
