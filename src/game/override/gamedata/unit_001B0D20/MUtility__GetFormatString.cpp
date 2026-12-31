#include "campaign.h"
#include "types.h"
#include "vspec.h"
#include "rygar.h"
extern "C" int strcmp(const char *, const char *);

struct Rep {
    s32 len;
    s32 cap;
    s32 ref;
    s32 sel;
};

struct Str {
    char *p;
    char pad[0xC];
};

struct S00659988 {
    const char *name;
};

extern s32 D_00624984;
extern Rep D_00659FA8;
extern "C" void func_00312370(void *, s32);
extern "C" s32 func_00314AD8(s32);
extern "C" void func_00312318(void *, s32);
extern "C" void func_002FC8C8(void *, s32);
extern "C" s32 func_002FE250(s32);
extern "C" void func_002FC870(void *, s32);
extern "C" void func_00490A40(s32, void *, s32, s32);
extern "C" char * func_005C2560(Rep *);
extern "C" s32 func_0057F260(void *);
extern "C" void func_005C2630(void *, s32, s32, void *, s32);
extern "C" void func_00314B20(void *, void *);
extern "C" void func_003285A8(s32);
extern "C" void func_003285F8(s32);
extern "C" struct S00659988 * func_005C11A8(...);
extern "C" void func_00326798(void *, s32, s32, const char *);

/* GT4 port: an event's possible opponents by name, one a line (as many as fit; "" when it has no list) */
extern "C" void func_00448280(const char *, char *); /* a car's short name by its label */
static const char *rivals(const char *race) {
    static char text[2048];
    s32 at = 0;
    const char *label;
    for (s32 n = 0; (label = gt4_vspec_rival(race, n)) != 0 && at < (s32)sizeof text - 258; n++) {
        char name[256];
        name[0] = 0;
        func_00448280(label, name);
        name[255] = 0;
        if (name[0] == 0)
            continue;
        if (at != 0)
            text[at++] = '\n';
        for (const char *c = name; *c; c++)
            text[at++] = *c;
    }
    text[at] = 0;
    return text;
}

static inline void str_release(Str *s) {
    Rep *q = (Rep *)(s->p - 0x10);
    if (--q->ref == 0) {
        s32 size = q->cap + 0x10;
        func_00326798(q, size, 4, func_005C11A8(s)->name);
    }
}

extern "C" void MUtility__GetFormatString(s32 *arg0, void *arg1, s32 arg2) {
    s32 buf0[4];
    s32 buf1[4 * 9]; /* one buffer: the decomp split it into 9 pieces */
    Str s10;
    s32 v_s1;
    s32 v_s0;
    s32 *p_s2;
    Str *p_s1;
    s32 newVal;
    s32 oldVal;
    if (!(((s32)arg1 < 0x2))) {
        func_00312370(buf0, arg2);
        v_s1 = func_00314AD8(buf0[0]);
        func_00312318(buf0, 0x2);
        p_s2 = buf1;
        /* GT4 port: "@owned", "@engine", "@about" or "@aboutlines" with a car's label, "@rivals" or "@event" with a race's, "@number" with a text, from Vspec's scripts (src/hal/vspec_script.cpp) */
        const char *owned = 0;
        s32 lines = !strcmp((const char *)v_s1, "@aboutlines");
        s32 about = lines || !strcmp((const char *)v_s1, "@about");
        s32 engine = !strcmp((const char *)v_s1, "@engine");
        s32 rival = !strcmp((const char *)v_s1, "@rivals");
        s32 number = !strcmp((const char *)v_s1, "@number");
        s32 oil = !strcmp((const char *)v_s1, "@oil");
        s32 awd = !strcmp((const char *)v_s1, "@awd");
        s32 event = !strcmp((const char *)v_s1, "@event");
        s32 wheel = ((const char *)v_s1)[0] == '@' && ((const char *)v_s1)[1] == 'w'; /* "@wheellogo", "@wheelmaker" or "@wheels" with a maker's number, "@wheelcar" or "@wheelname" with a wheel */
        s32 paint = !strcmp((const char *)v_s1, "@paint"); /* with a number: paints the car you are in */
        s32 restore = !strcmp((const char *)v_s1, "@restore");
        s32 sale = !strcmp((const char *)v_s1, "@sale");
        s32 eligible = !strcmp((const char *)v_s1, "@eligible");
        s32 menu = !strcmp((const char *)v_s1, "@menu");
        s32 synth = !strcmp((const char *)v_s1, "@synth"); /* the Event Synthesizer's page (src/hal/vspec_synth.cpp) */
        s32 rygar = !strcmp((const char *)v_s1, "@rygar"); /* Rygar Edition's texts for the menus (src/hal/rygar/scripts.cpp) */
        s32 debug = !strcmp((const char *)v_s1, "@debug"); /* the F8 debug panel's gold cheats (src/hal/debug_panel.cpp) */
        s32 usedparts = !strcmp((const char *)v_s1, "@usedparts"); /* with "used:" and the label: the parts the lot's car comes with */
        s32 usedrare = !strcmp((const char *)v_s1, "@usedrare"), usedtuned = !strcmp((const char *)v_s1, "@usedtuned"); /* "1" or "" for a lot car's badges */
        s32 usedtorque = !strcmp((const char *)v_s1, "@usedtorque"), usedspec = usedtorque || !strcmp((const char *)v_s1, "@usedpower"); /* a tuned lot car's own */
        s32 usedtag = usedrare || usedtuned; /* Z-tune's random used car lots (src/game/runtime/used_lots.c) */
        s32 campaign = !strcmp((const char *)v_s1, "@campaign"); /* a campaign being played (src/hal/campaign) */
        if (campaign || debug || rygar || usedparts || usedtag || usedspec || synth || awd || oil || menu || eligible || restore || sale || about || engine || rival || number || event || paint || wheel || !strcmp((const char *)v_s1, "@owned")) {
            const char *label;
            func_00312370(buf0, arg2 + 0x4);
            label = (const char *)func_00314AD8(buf0[0]);
            owned = campaign ? gt4_campaign_menu(label) : debug ? gt4_debug_text(label) : rygar ? gt4_rygar_text(label) : usedparts ? gt4_used_parts(label) : usedtag ? gt4_used_badge(label, usedrare) : usedspec ? gt4_used_spec(label, usedtorque) : synth ? gt4_vspec_synth(label) : awd ? gt4_vspec_awd(label) : oil ? gt4_vspec_oil(label) : menu ? gt4_vspec_menu(label) : eligible ? gt4_vspec_eligible(label) : restore ? gt4_vspec_restore(label) : sale ? gt4_vspec_sale(label) : rival ? rivals(label) : number ? gt4_vspec_number(label) : event ? gt4_vspec_event(label) : paint ? gt4_vspec_paint(label) : wheel ? gt4_vspec_wheel((const char *)v_s1 + 6, label) : about ? gt4_vspec_about(label, lines) : engine ? gt4_vspec_engine(label) : gt4_vspec_owned(label);
            func_00312318(buf0, 0x2);
        } else {
            func_002FC8C8(buf0, arg2 + 0x4);
            v_s0 = func_002FE250(buf0[0]);
            func_002FC870(buf0, 0x2);
            func_00490A40(D_00624984, p_s2, v_s1, v_s0);
        }
        p_s1 = &s10;
        {
            Rep *r = &D_00659FA8;
            char *d;
            if (r->sel != 0) {
                d = func_005C2560(r);
            } else {
                d = (char *)(r + 1);
                r->ref++;
            }
            p_s1->p = d;
        }
        func_005C2630(p_s1, 0, -0x1, owned ? (void *)owned : (void *)p_s2, func_0057F260(owned ? (void *)owned : (void *)p_s2));
        func_00314B20(buf0, p_s1);
        if (arg0 != buf0) {
            newVal = buf0[0];
            if (newVal != 0) {
                func_003285A8(newVal);
            }
            oldVal = *arg0;
            if (oldVal != 0) {
                func_003285F8(oldVal);
            }
            *arg0 = newVal;
        }
        func_00312318(buf0, 0x2);
        str_release(p_s1);
    }
}
