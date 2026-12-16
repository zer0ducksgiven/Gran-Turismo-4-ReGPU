/* GT4's menu scripts and widgets from C: the port's own pages (regpu_options.c, coop_lobby.c) find widgets by name,
   call the scripts' functions and set values through these. */
#ifndef GT4_SCRIPT_UI_H
#define GT4_SCRIPT_UI_H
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
float g_ro_25B3D0(char *widget) __asm__("_mWidget__getWindowH");
void g_ro_25B400(char *widget, float h) __asm__("_mWidget__setWindowH");
void g_ro_265E50(char *widget, int visible) __asm__("_func_00265E50");      /* MWidget.visible = */
char *g_ro_25C110(char *widget) __asm__("_func_0025C110");               /* its project */
void g_ro_235C80(char *root, char *widget) __asm__("_func_00235C80");    /* MRootWindow.setFocus */
void g_ro_2C9898(char *menu, char *context, int index) __asm__("_func_002C9898"); /* MOptionMenu.setIndex */

extern void gt4_dbg(const char *, ...);

static __inline__ void str_init(char **s, const char *lit)
{
    Rep *r = &g_ro_empty_rep;
    if (r->sel) *s = g_ro_5C2560(r);
    else { r->ref++; *s = (char *)(r + 1); }
    g_ro_5C2630(s, 0, -1, lit, g_ro_57F260(lit));
}

static __inline__ void str_release(char **s)
{
    Rep *q = (Rep *)(*s - 0x10);
    if (--q->ref == 0) g_ro_326798(q, q->cap + 0x10, 4, g_ro_5C11A8()->name);
}

static __inline__ int symbol(const char *name)
{
    char *s;
    int id;
    str_init(&s, name);
    id = g_ro_GetID(&s);
    str_release(&s);
    return id;
}

static __inline__ int named(char *obj, const char *name)
{
    int id = obj ? *(int *)(obj + 0x10) : 0;
    const char *n = id ? g_ro_GetName(id) : 0;
    if (!n) return 0;
    while (*n && *n == *name) n++, name++;
    return *n == *name;
}

/* obj.name (obj holds it) */
static __inline__ char *member(char *obj, const char *name)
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
static __inline__ void set_int(char *obj, const char *name, int v)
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

static __inline__ void sound(const char *name)
{
    int h[8];
    g_ro_23FB80(h);
    g_ro_23F8C8(h[0], name);
    g_ro_23DDF0(h, 2);
}

/* fn(args). ret: an hValue, made here */
static __inline__ void call(char *fn, int *ret, int n, int *args)
{
    VEntry *e = (VEntry *)(*(char **)(fn + 4) + 0xA8);
    g_ro_30BB18(ret);
    ((void (*)(void *, int *, int, int *))e->fn)(fn + e->delta, ret, n, args);
}

/* obj's number (an hInt member) */
static __inline__ int number(char *obj, const char *name)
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

/* the script's start_page(context, page) */
static __inline__ void start_page(char *context, char *from, const char *name)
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
        gt4_dbg("menus: no page %s", name);
    g_ro_309378(fn, 2);
}
#endif
