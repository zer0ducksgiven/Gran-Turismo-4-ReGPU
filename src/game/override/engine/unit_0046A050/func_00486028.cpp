/* GT4 port: a text the disc doesn't have may be a mod event's (src/hal/mod_events.cpp) or a mod car's (src/hal/mod_cars.cpp). */
#include "campaign.h"
#include "mod_events.h"
struct Obj {
    void *data;
};

extern "C" int func_00485F48(Obj *o, void *key);
extern "C" int func_00485FF0(Obj *o, int index, void *value);
extern "C" const char *gt4_mod_text(const char *table, const char *key);

extern "C" int func_00486028(Obj *o, void *key, void *value) {
    int text = 0;
    if (o->data != 0)
        text = func_00485FF0(o, func_00485F48(o, key), value);
    if (!text) /* GT4 port: a mod event's title (src/hal/mod_events.cpp) */
        text = (int)gt4_modevent_text((const char *)key, (const char *)value);
    if (!text && o->data != 0) /* GT4 port: a campaign's event made from one of the disc's has its texts */
        if (const char *alias = gt4_campaign_alias((const char *)value))
            text = func_00485FF0(o, func_00485F48(o, key), (void *)alias);
    if (!text)
        text = (int)gt4_mod_text((const char *)key, (const char *)value);
    return text;
}
