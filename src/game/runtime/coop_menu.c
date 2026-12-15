/* GT Mode co-op in the menus (docs/COOP-PLAN.md): tells the other copy which page this one shows and where its
   pointer is, and draws nothing itself: the host shows the other player's pointer over the picture
   (src/host/coop_screen.cpp). Also the used car dealers' week, the starter's for both while connected.

   A page is its root window's name (the GT Mode script's TopRoot, the world map, HomeRoot, UsedCarRoot...). The
   pointer goes as a part of the picture; on the world map, which scrolls, as a part of the map. */

#define I32(p, o) (*(int *)((char *)(p) + (o)))
#define F32(p, o) (*(float *)((char *)(p) + (o)))

extern const char *cm_sym_name(int id) __asm__("_HSymID__GetName");
extern char *cm_page(void *win) __asm__("_func_002319C0");             /* the page on top */
extern char *cm_focused(void *win) __asm__("_func_0022F0F8");          /* the focused widget */
extern const float *cm_bounds(void *win) __asm__("_func_002314A8");    /* {x, y, w, h} */
extern void cm_rect(void *w, float *x, float *y, float *cw, float *ch) __asm__("_func_0025BAA0");
extern char *D_00622F4C; /* the game data: the save's contents (+0x568 its calendar) */
extern int cm_elapsed_week(void *calendar) __asm__("_func_0042F530");
extern int gt4_coop_role(void);
extern void gt4_coop_place(const char *page, float x, float y, int where);
extern void gt4_coop_map(float x, float y, float w, float h); /* host: where the map is in the picture */
extern void gt4_coop_own_week(int week);
extern int gt4_coop_week(void); /* host: the starter's dealer week on the guest's copy while connected, else -1 */
extern char *cm_project(char *widget) __asm__("_func_0025C110");
extern const char *cm_module_name(char *module) __asm__("_hModule__getName");

static int same(const char *a, const char *b) {
    while (*a && *a == *b) a++, b++;
    return *a == *b;
}

static int dialog(const char *name) {
    const char *end = name;
    while (*end) end++;
    return end - name >= 6 && same(end - 6, "Dialog");
}

static char *map; /* the scrolling content seen since the last look, and its root window */
static void *map_root;

/* every frame a scroll window follows its focus or the mouse (func_002D3610) */
void gt4_coop_scroll(void *content, void *root) {
    map = (char *)content, map_root = root;
}

/* each frame, with the window the pointer lives on (input_natives.c) */
void gt4_coop_menu(void *win) {
    static int frame;
    const float *b;
    const char *name;
    char *page, *content = map, *f;
    float x, y, w, h, fx, fy;
    int gtmode;
    int where = 1; /* 0 no pointer to show, 1 a part of the picture, 2 a part of the map */

    map = 0;
    if (!gt4_coop_role()) return;
    page = cm_page(win);
    name = page && I32(page, 0x10) ? cm_sym_name(I32(page, 0x10)) : 0;
    /* (other projects have pages of the same names: the title's is a TopRoot as well) */
    f = name ? cm_project(page) : 0;
    gtmode = f && same(cm_module_name(f), "GTmodeProject");
    if (!name) name = "";
    else if (!gtmode && !same(name, "RaceEventRoot") && !same(name, "AfterRoot")) {
        gt4_coop_place(dialog(name) ? "Dialog" : "title", 0.0f, 0.0f, 0); /* (a dialog is over some page) */
        return;
    }
    x = F32(win, 0x6F4), y = F32(win, 0x700);
    if (!I32(win, 0x1D48)) { /* the page hides the pointer: where its focus is */
        f = cm_focused(win);
        if (f) {
            cm_rect(f, &fx, &fy, &w, &h);
            x = fx + w * 0.5f, y = fy + h * 0.5f;
        } else
            where = 0;
    }
    b = cm_bounds(win);
    if (same(name, "TopRoot") && content && I32(win, 0x1D48)) {
        cm_rect(content, &fx, &fy, &w, &h);
        if (map_root && map_root != win) {
            const float *r = cm_bounds(map_root);
            fx += r[0], fy += r[1];
        }
        if (w > 1.0f && h > 1.0f) {
            gt4_coop_map((fx - b[0]) / b[2], (fy - b[1]) / b[3], w / b[2], h / b[3]);
            x = (x - fx) / w, y = (y - fy) / h;
            where = 2;
        }
    }
    if (where == 1) x = (x - b[0]) / b[2], y = (y - b[1]) / b[3];
    gt4_coop_place(name, x, y, where);

    if (gtmode && frame++ % 60 == 0 && gt4_coop_role() == 1 && D_00622F4C)
        gt4_coop_own_week(cm_elapsed_week(D_00622F4C + 0x568) % 100);
}

/* The dealers' week. The menu script asks MCalendar.getElapsedWeek(100), shows that week's list and names the
   week with every sold mark it reads or sets. The save keeps the marks of one week and forgets them when
   another is named (func_0043B608), so a week that is not the save's own has a record of its own here, gone
   when the game closes. */
static int own_week = -1, other_week = -1;
static int other[10]; /* as the save's: +4 the marks, +0x24 the week */

int gt4_coop_dealer_week(int own) {
    const int shared = gt4_coop_week();
    own_week = own;
    other_week = shared >= 0 && shared != own ? shared : -1;
    return other_week >= 0 ? other_week : own;
}

/* the record for `week` (-1: the one now shown) */
void *gt4_coop_dealer_record(void *save, int week) {
    static int once;
    if (own_week < 0 || (week < 0 ? other_week < 0 : week == own_week)) return save;
    if (!once) once = 1, other[9] = -1;
    return other;
}
