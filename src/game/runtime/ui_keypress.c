/* 0x00251EF0: the UI root's per-frame key input of one pad, from the R5900 disassembly (no decomp
 * source; the symbol table calls it mKeyPressEvent__structor_1). Lives here rather than under
 * src/game/override, which only replaces files that exist upstream. */

struct VEntry { short delta, index; void *fn; }; /* gcc 2.96 vtable entry */
struct KeyMap { int mask, id; };                  /* button bit(s) -> key id */

#define KEYS_DIR ((const struct KeyMap *)0x006192A0u) /* 8 entries: 4 single directions, 4 diagonals */
#define KEYS_BTN ((const struct KeyMap *)0x006192E0u) /* ends at id 0xFFFFFF */

float *func_0057AF30(float *v, float d);
void *func_0057AFF0(void *v, float limit);
void func_00230EC0(void *win, float *x, float *y);
void func_00250FC0(char *self, int idx);
int func_0022F1F0(void *win);
int func_0022F350(void *win);
void *func_00326750(unsigned int size, int align, const char *name);
void func_0026BB40(void *ev, void *win, void *target); /* event base ctor */
void func_002A95E0(void *h, void *pp);                /* handle ctor (takes *pp) */
void func_00250CE0(void *root, void *h);              /* post event */
void func_002AA7B0(void *h, int);                     /* press handle dtor */
void func_002AB508(void *h, int);                     /* release handle dtor */
void func_00251EA0(void *self, int id);
int func_00251880(void *self, int idx);
int func_00233E08(void *target);
int func_00251860(void *self, int idx);
void func_00251838(void *self, int idx);
void func_00251890(void *self, int idx, int bits);
int func_002517E0(void *self, int idx);
int game_251300(int, int, int, int, int, int, int, int) __asm__("_mKeyPressEvent__structor_0");

static int VCallI(char *o, int slot, int a)
{
    const struct VEntry *e = (const struct VEntry *)(*(char **)(o + 4) + slot);
    return ((int (*)(void *, int))e->fn)(o + e->delta, a);
}

static float VCallF(char *o, int slot, int a, int b)
{
    const struct VEntry *e = (const struct VEntry *)(*(char **)(o + 4) + slot);
    return ((float (*)(void *, int, int))e->fn)(o + e->delta, a, b);
}

/* 0x34-byte key press event (vtable 0x66D768; +0x30 = auto-repeat) */
static void PostPress(char *self, void *win, void *target, int id, int stamp, float x, float y, int repeat)
{
    char h[16];
    void *p;
    char *ev = (char *)func_00326750(0x34, 4, (const char *)0x006997D8u);
    func_0026BB40(ev, win, target);
    *(int *)(ev + 0x20) = id;
    *(int *)(ev + 0x24) = stamp;
    *(float *)(ev + 0x28) = x;
    *(float *)(ev + 0x2C) = y;
    *(unsigned *)(ev + 0x4) = 0x0066D768u;
    *(int *)(ev + 0x30) = repeat;
    p = ev;
    func_002A95E0(h, &p);
    func_00250CE0(self, h);
    func_002AA7B0(h, 2);
}

/* 0x30-byte key release event (vtable 0x66D910) */
static void PostRelease(char *self, void *win, void *target, int id, int stamp, float x, float y)
{
    char h[16];
    void *p;
    char *ev = (char *)func_00326750(0x30, 4, (const char *)0x006997D8u);
    func_0026BB40(ev, win, target);
    *(int *)(ev + 0x20) = id;
    *(int *)(ev + 0x24) = stamp;
    *(float *)(ev + 0x28) = x;
    *(float *)(ev + 0x2C) = y;
    *(unsigned *)(ev + 0x4) = 0x0066D910u;
    p = ev;
    func_002A95E0(h, &p);
    func_00250CE0(self, h);
    func_002AB508(h, 2);
}

static float Bits(unsigned u)
{
    union { unsigned u; float f; } c;
    c.u = u;
    return c.f;
}

/* (self = UI root, pad idx, window, target widget), called from func_002531D8. Unless the window
 * is grabbed (+0x1D50), moves its cursor (+0x6EC / +0x6F8) by the pad's left stick (dead zone
 * 0.5) and d-pad / diagonals, scaled by self+0xAC and limited by self+0xB0. Then posts key press /
 * release events for the edges of the pad's button word against the copy func_00250FC0 keeps,
 * directional keys either per edge or (when the target wants it, func_00233E08) as one repeating
 * direction, and an auto-repeat press when nothing changed. Returns 1 when anything was posted. */
int game_251EF0(char *self, int idx, char *win, void *target) __asm__("_mKeyPressEvent__structor_1");
int game_251EF0(char *self, int idx, char *win, void *target)
{
    float x, y;
    int buttons, cur, diff, pressed, released, last, ret, stamp, i, n;

    buttons = VCallI(self, 0x1D8, idx);
    if (*(int *)(win + 0x1D50) == 0)
    {
        float scale = (float)*(int *)(self + 0xAC);
        float *px = (float *)(win + 0x6EC), *py = (float *)(win + 0x6F8);
        float ax = VCallF(self, 0x1E0, idx, 2);
        float ay = VCallF(self, 0x1E0, idx, 3);
        float k = Bits(0x3F34FDF3u), lim;
        if (0.0f <= ax) { if (ax < 0.5f) ax = 0.0f; }
        else if (-0.5f < ax) ax = 0.0f;
        if (0.0f <= ay) { if (ay < 0.5f) ay = 0.0f; }
        else if (-0.5f < ay) ay = 0.0f;
        func_0057AF30(px, ax * scale);
        func_0057AF30(py, ay * scale);
        if ((buttons & 5) == 5)
        {
            float d = -scale * k;
            func_0057AF30(px, d);
            func_0057AF30(py, d);
        }
        else if ((buttons & 9) == 9)
        {
            func_0057AF30(px, scale * k);
            func_0057AF30(py, -scale * k);
        }
        else if ((buttons & 6) == 6)
        {
            func_0057AF30(px, -scale * k);
            func_0057AF30(py, scale * k);
        }
        else if ((buttons & 0xA) == 0xA)
        {
            float d = scale * k;
            func_0057AF30(px, d);
            func_0057AF30(py, d);
        }
        else if (buttons & 1)
            func_0057AF30(py, -scale);
        else if (buttons & 2)
            func_0057AF30(py, scale);
        else if (buttons & 4)
            func_0057AF30(px, -scale);
        else if (buttons & 8)
            func_0057AF30(px, scale);
        lim = (float)*(int *)(self + 0xB0);
        func_0057AFF0(px, lim);
        func_0057AFF0(py, lim);
    }
    func_00230EC0(win, &x, &y);
    {
        extern int gt4_scripted_char(void);
        const int ch = gt4_scripted_char();
        if (ch)
        {
            PostPress(self, win, target, ch, idx | 0x10, x, y, 0);
            PostRelease(self, win, target, ch, idx | 0x10, x, y);
        }
    }
    ret = game_251300((int)self, idx, 0, (int)win, 0, 0, 0, 0) != 0;
    func_00250FC0(self, idx); /* returns (in v0) the slot it refreshes */
    cur = *(int *)(self + 0x24 + idx * 4);
    stamp = idx | 0x10;
    diff = cur ^ buttons;

    if (diff == 0)
    {
        if (func_002517E0(self, idx) == 0)
            return ret;
        n = func_00233E08(target) ? 8 : 4;
        for (i = 0; i < n; i++)
        {
            if ((buttons & 0xF) == KEYS_DIR[i].mask)
            {
                PostPress(self, win, target, KEYS_DIR[i].id, stamp, x, y, 1);
                return 1;
            }
        }
        return ret;
    }

    if (func_0022F1F0(win) == 0)
        func_0022F350(win);
    released = diff & ~buttons;
    pressed = diff & buttons;
    for (i = 0; KEYS_BTN[i].id != 0xFFFFFF; i++)
    {
        if (pressed & KEYS_BTN[i].mask)
        {
            ret = 1;
            PostPress(self, win, target, KEYS_BTN[i].id, stamp, x, y, 0);
            func_00251EA0(self, KEYS_BTN[i].id);
        }
        if (released & KEYS_BTN[i].mask)
        {
            ret = 1;
            PostRelease(self, win, target, KEYS_BTN[i].id, stamp, x, y);
        }
    }

    last = func_00251880(self, idx);
    if (func_00233E08(target))
    {
        /* one direction at a time: release the first released one (a tap that never repeated
         * gets its press too), then press the diagonal the d-pad now holds */
        for (i = 0; i < 4; i++)
        {
            if (released & KEYS_DIR[i].mask)
            {
                ret = 1;
                if (last == KEYS_DIR[i].mask && func_00251860(self, idx) == 0)
                    PostPress(self, win, target, KEYS_DIR[i].id, stamp, x, y, 0);
                PostRelease(self, win, target, KEYS_DIR[i].id, stamp, x, y);
                break;
            }
        }
        func_00251838(self, idx);
        if (released)
            last = 0;
        if (pressed & 0xF)
        {
            last |= pressed & 0xF;
            for (i = 4; i < 8; i++)
            {
                if ((buttons & 0xF) == KEYS_DIR[i].mask)
                {
                    ret = 1;
                    PostPress(self, win, target, KEYS_DIR[i].id, stamp, x, y, 0);
                    break;
                }
            }
        }
        func_00251890(self, idx, last);
        return ret;
    }

    for (i = 0; i < 4; i++)
    {
        if (pressed & KEYS_DIR[i].mask)
        {
            ret = 1;
            PostPress(self, win, target, KEYS_DIR[i].id, stamp, x, y, 0);
        }
        if (released & KEYS_DIR[i].mask)
        {
            ret = 1;
            PostRelease(self, win, target, KEYS_DIR[i].id, stamp, x, y);
        }
    }
    func_00251838(self, idx);
    if (released)
        last = 0;
    func_00251890(self, idx, last | (pressed & 0xF));
    return ret;
}
