/* The ReGPU section of GT4's Options screen (the PC port's settings; src/hal/regpu_menu.cpp has the pages).

   The screen is the script page OptionRoot (_tmp_option.ad): its onInitialize makes a tile of each
   OptionPage in the list options, under the headers of the 'Group' ones. Before that runs
   (gt4_regpu_init, from mRootWindow__virtual_89) a ReGPU group goes in after the General one, made as the
   script makes its own. The pages they open have no script: their tiles, OK and Cancel are activated here
   (mWidget__onActivate), the cancel button comes here (mWidget__onCancel), and their pull-downs are set
   as they open. OK applies and saves the settings. */
typedef struct { int len, cap, ref, sel; } Rep;
typedef struct { const char *name; } Alloc;
typedef struct { short delta, index; void (*fn)(); } VEntry;

extern Rep g_ro_empty_rep __asm__("_D_00659FA8");
char *g_ro_5C2560(Rep *r) __asm__("_func_005C2560");
int g_ro_57F260(const char *s) __asm__("_func_0057F260");
void *g_ro_5C2630(void *s, int pos, int n, const char *lit, int len) __asm__("_func_005C2630");
Alloc *g_ro_5C11A8(void) __asm__("_func_005C11A8");
void g_ro_326798(void *p, int size, int align, const char *name) __asm__("_func_00326798");
int g_ro_GetID(void *str) __asm__("_HSymID__GetID");
const char *g_ro_GetName(int id) __asm__("_HSymID__GetName");
void g_ro_30BB18(void *value) __asm__("_func_0030BB18");            /* hValue ctor (nil) */
void g_ro_309348(void *value, void *obj) __asm__("_func_00309348"); /* hValue ctor (an object) */
void g_ro_309378(void *value, int flags) __asm__("_func_00309378"); /* hValue dtor */
void g_ro_2FE278(void *value, int v) __asm__("_func_002FE278");     /* hValue of an hInt */
void g_ro_314B20(void *value, char **str) __asm__("_func_00314B20"); /* hValue of an hString */
void g_ro_3069F8(void *obj, int *out, int *sym) __asm__("_func_003069F8"); /* obj's named value */
void g_ro_323D08(void *handle) __asm__("_func_00323D08");           /* hVariable handle ctor */
void g_ro_323B60(void *handle, int flags) __asm__("_func_00323B60");
int *g_ro_2EEEB0(int *out, char *array, int *value) __asm__("_func_002EEEB0"); /* Array.push */
int g_ro_array_size(char *array) __asm__("_hArray__size");
void g_ro_23FB80(void *handle) __asm__("_func_0023FB80");           /* main::sound */
void g_ro_23F8C8(int sound, const char *name) __asm__("_func_0023F8C8"); /* play */
void g_ro_23DDF0(void *handle, int flags) __asm__("_func_0023DDF0");
void g_ro_2F2ED8(int *ret, char **cls, int n, int *args) __asm__("_func_002F2ED8"); /* a class called: a new object */
char *g_ro_25C110(char *widget) __asm__("_func_0025C110");               /* its project */
void g_ro_235C80(char *root, char *widget) __asm__("_func_00235C80");    /* MRootWindow.setFocus */
void g_ro_2C9898(char *menu, char *context, int index) __asm__("_func_002C9898"); /* MOptionMenu.setIndex */

extern int gt4_regpu_rows(int page);           /* -1: no such page */
extern const char *gt4_regpu_page(int page);   /* its name */
extern const char *gt4_regpu_title(int page);
extern const char *gt4_regpu_tile(int page);
extern int gt4_regpu_get(int page, int row);
extern void gt4_regpu_apply(int page, const int *index, int n);
extern void gt4_dbg(const char *, ...);

#define ROWS 10      /* at most, a page */
#define PER_ROW 5    /* tiles */
#define GENERAL 6    /* the General group: its header and five tiles */

static void str_init(char **s, const char *lit)
{
    Rep *r = &g_ro_empty_rep;
    if (r->sel) *s = g_ro_5C2560(r);
    else { r->ref++; *s = (char *)(r + 1); }
    g_ro_5C2630(s, 0, -1, lit, g_ro_57F260(lit));
}

static void str_release(char **s)
{
    Rep *q = (Rep *)(*s - 0x10);
    if (--q->ref == 0) g_ro_326798(q, q->cap + 0x10, 4, g_ro_5C11A8()->name);
}

static int symbol(const char *name)
{
    char *s;
    int id;
    str_init(&s, name);
    id = g_ro_GetID(&s);
    str_release(&s);
    return id;
}

static int named(char *obj, const char *name)
{
    int id = obj ? *(int *)(obj + 0x10) : 0;
    const char *n = id ? g_ro_GetName(id) : 0;
    if (!n) return 0;
    while (*n && *n == *name) n++, name++;
    return *n == *name;
}

/* obj.name (obj holds it) */
static char *member(char *obj, const char *name)
{
    int sym, v[4];
    char *r;
    if (!obj) return 0;
    sym = symbol(name);
    g_ro_30BB18(v);
    g_ro_3069F8(obj, v, &sym);
    r = (char *)v[0];
    g_ro_309378(v, 2);
    return r;
}

/* the page's script variable = v */
static void set_int(char *obj, const char *name, int v)
{
    int sym = symbol(name), var[4], value[4];
    VEntry *e = (VEntry *)(*(char **)(obj + 4) + 0x198); /* find the variable */
    g_ro_323D08(var);
    ((void (*)(void *, void *, int *))e->fn)(obj + e->delta, var, &sym);
    if (var[0]) {
        char *o = (char *)var[0];
        e = (VEntry *)(*(char **)(o + 4) + 0x50); /* hStaticValue: assign(scope, value) */
        g_ro_2FE278(value, v);
        ((void (*)(void *, void *, void *))e->fn)(o + e->delta, 0, value);
        g_ro_309378(value, 2);
    }
    g_ro_323B60(var, 2);
}

static void sound(const char *name)
{
    int h[8];
    g_ro_23FB80(h);
    g_ro_23F8C8(h[0], name);
    g_ro_23DDF0(h, 2);
}

/* fn(args). ret: an hValue, made here */
static void call(char *fn, int *ret, int n, int *args)
{
    VEntry *e = (VEntry *)(*(char **)(fn + 4) + 0xA8);
    g_ro_30BB18(ret);
    ((void (*)(void *, int *, int, int *))e->fn)(fn + e->delta, ret, n, args);
}

/* obj's number (an hInt member) */
static int number(char *obj, const char *name)
{
    int sym = symbol(name), v[4], n = 0;
    g_ro_30BB18(v);
    g_ro_3069F8(obj, v, &sym);
    if (v[0]) {
        char *o = (char *)v[0];
        VEntry *e = (VEntry *)(*(char **)(o + 4) + 0x58); /* toInt */
        n = ((int (*)(void *))e->fn)(o + e->delta);
    }
    g_ro_309378(v, 2);
    return n;
}

/* which of the ReGPU pages root is, or -1 */
static int page_of(char *root)
{
    int p;
    for (p = 0; gt4_regpu_rows(p) >= 0; p++)
        if (named(root, gt4_regpu_page(p))) return p;
    return -1;
}

/* the page a widget is on */
static char *root_of(char *widget)
{
    int d;
    for (d = 0; d < 16 && widget; d++, widget = *(char **)(widget + 0x54))
        if (page_of(widget) >= 0) return widget;
    return 0;
}

static char *menu_of(char *root, int row)
{
    char r[3] = { 'R', (char)('0' + row), 0 };
    return member(member(member(root, "Pane"), r), "OptionMenu");
}

/* the script's start_page(context, page) */
static void start_page(char *context, char *from, const char *name)
{
    char *project = g_ro_25C110(from), *page = member(project, name);
    int args[2], ret[4], fn[4], sym;
    g_ro_30BB18(fn); /* (held over the call: the lookup makes it) */
    if (project) {
        sym = symbol("start_page");
        g_ro_3069F8(project, fn, &sym);
    }
    if (fn[0] && page) {
        g_ro_309348(&args[0], &context);
        g_ro_309348(&args[1], &page);
        call((char *)fn[0], ret, 2, args);
        g_ro_309378(ret, 2);
        g_ro_309378(&args[1], 2);
        g_ro_309378(&args[0], 2);
    } else
        gt4_dbg("regpu options: no page %s", name);
    g_ro_309378(fn, 2);
}

/* list.push(OptionPage(title, root, nil, path)): root a page, or words */
static void push(char *cls, char *list, const char *title, char *page, const char *words, const char *path)
{
    char *s;
    int args[4], made[4], ret[4], i;
    for (i = 0; i < 4; i++) g_ro_30BB18(&args[i]);
    str_init(&s, title), g_ro_309378(&args[0], 2), g_ro_314B20(&args[0], &s), str_release(&s);
    if (page) g_ro_309378(&args[1], 2), g_ro_309348(&args[1], &page);
    else if (words) str_init(&s, words), g_ro_309378(&args[1], 2), g_ro_314B20(&args[1], &s), str_release(&s);
    if (path) str_init(&s, path), g_ro_309378(&args[3], 2), g_ro_314B20(&args[3], &s), str_release(&s);
    g_ro_30BB18(made);
    g_ro_2F2ED8(made, &cls, 4, args);
    if (made[0]) {
        g_ro_2EEEB0(ret, list, made);
        g_ro_309378(ret, 2);
    }
    g_ro_309378(made, 2);
    for (i = 3; i >= 0; i--) g_ro_309378(&args[i], 2);
}

/* A page is about to run its onInitialize. */
void gt4_regpu_init(char *root)
{
    char *list, *cls, *project;
    int p, n, had, i, k, *v;
    if (!named(root, "OptionRoot")) return;
    list = member(root, "options");
    cls = member(root, "OptionPage");
    project = g_ro_25C110(root);
    if (!list || !cls || !member(project, gt4_regpu_page(0))) {
        gt4_dbg("regpu options: the option screen is not as expected");
        return;
    }
    had = g_ro_array_size(list);
    /* (the list lasts as long as the script: once is enough. 33 is GT4's own) */
    if (had != 33) return;
    push(cls, list, "Group", 0, "ReGPU", 0);
    for (p = 0; gt4_regpu_rows(p) >= 0; p++)
        push(cls, list, gt4_regpu_title(p), member(project, gt4_regpu_page(p)), 0, gt4_regpu_tile(p));
    for (; p < PER_ROW; p++) /* (the next group starts a row when this one is full) */
        push(cls, list, "Dummy", 0, 0, 0);
    /* the new ones, from the end to after the General group */
    n = g_ro_array_size(list);
    v = *(int **)(list + 0x14);
    for (k = had; k < n; k++) {
        int x = v[k], to = GENERAL + (k - had);
        for (i = k; i > to; i--) v[i] = v[i - 1];
        v[to] = x;
    }
}

/* ... and has run it */
void gt4_regpu_page_init(char *root, char *context)
{
    int p = page_of(root), r, n;
    char *first;
    if (p < 0) return;
    n = gt4_regpu_rows(p);
    for (r = 0; r < n; r++) {
        char *menu = menu_of(root, r);
        if (menu) g_ro_2C9898(menu, context, gt4_regpu_get(p, r));
    }
    first = menu_of(root, 0);
    if (first) g_ro_235C80(root, first);
}

/* A widget is activated (its page's script handler would run next): 1 if it was one of ours. */
int gt4_regpu_activate(char *widget, char *context)
{
    char *root, *page;
    int p, r, n, index[ROWS];
    for (root = widget; root && !named(root, "OptionRoot"); root = *(char **)(root + 0x54)) {}
    if (root) { /* one of its tiles */
        page = root == widget ? 0 : member(widget, "page");
        p = page ? page_of(page) : -1;
        if (p < 0) return 0;
        sound("ok");
        set_int(root, "last_focused_number", number(widget, "number"));
        start_page(context, root, gt4_regpu_page(p));
        return 1;
    }
    if (!named(widget, "OK") && !named(widget, "Cancel")) return 0;
    root = root_of(widget);
    if (!root) return 0;
    sound("ok");
    p = page_of(root);
    if (named(widget, "OK")) {
        n = gt4_regpu_rows(p);
        for (r = 0; r < n && r < ROWS; r++) {
            char *menu = menu_of(root, r);
            index[r] = menu ? *(int *)(menu + 0xD8) : -1;
        }
        gt4_regpu_apply(p, index, r);
    }
    start_page(context, root, "OptionRoot");
    return 1;
}

/* The cancel button, at widget (then at what holds it) */
int gt4_regpu_cancel(char *widget, char *context)
{
    if (page_of(widget) < 0) return 0;
    sound("cancel");
    start_page(context, widget, "OptionRoot");
    return 1;
}
