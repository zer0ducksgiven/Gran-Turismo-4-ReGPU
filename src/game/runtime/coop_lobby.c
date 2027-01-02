/* GT Mode co-op in GT4's own menus: the Co-op place on the world map, its lobby page (CoopRoot) and keyboard
   (CoopKeyRoot), and what is drawn over every page: the other players' pointers, where they are, and notices. The
   widgets are written into the menu projects by src/hal/coop_lobby.cpp and have no script: they are worked from here,
   as the ReGPU option pages are (regpu_options.c). The words come from the link, src/hal/coop_net.cpp. */
#include "../include/script_ui.h"

#define I32(p, o) (*(int *)((char *)(p) + (o)))
#define WORDS 128

extern void cl_set_text(char *face, char **str) __asm__("_func_00245270");
extern void cl_text_size(char *face, float *w, float *h) __asm__("_func_00245408"); /* as it is drawn */
extern void cl_input_set(char *face, char **str) __asm__("_func_002A7F40");         /* InputTextFace.value = */
extern void cl_x(char *widget, float v) __asm__("_mWidget__setWindowX");
extern void cl_y(char *widget, float v) __asm__("_mWidget__setWindowY");
extern char *cl_window(void *context, int i) __asm__("_func_00251BD8");
extern char *cl_page(void *win) __asm__("_func_002319C0"); /* the page on top */
extern char *cl_prelight(char *context) __asm__("_func_0022F350"); /* the widget the pointer is on */
extern void cl_tip(char *widget, char **str) __asm__("_func_00267DE8");      /* its tooltip_key */
extern void cl_tip_shown(char *face, char **str) __asm__("_func_00249EE8"); /* ToolTipFace.value = */
extern char *cl_focused(void *win) __asm__("_func_0022F0F8");
extern void cl_turn_get(int *out, char *widget) __asm__("_func_00267808"); /* how a widget is turned, as ui_rootwindow.c's pointer */
extern void cl_turn_none(char *m) __asm__("_func_0024C060");
extern void cl_turn_z(char *m, float degrees) __asm__("_func_0024BEF8");
extern void cl_turn_move(char *m, float x, float y) __asm__("_func_0024BEB0");
extern void cl_turn_set(char *widget, int *m) __asm__("_func_00267930");
extern void cl_turn_over(int *m, int how) __asm__("_func_0024B248");
extern void cl_w(char *widget, float v) __asm__("_mWidget__setWindowW");

/* the link's side */
extern void gt4_coop_lobby(int what, char *out, int n);
extern int gt4_coop_lobby_player(int i, int what, char *out, int n); /* 0 name, 1 where, 2 ping; nonzero: somebody is there */
extern int gt4_coop_lobby_press(int second);
extern int gt4_coop_lobby_free(void);
extern void gt4_coop_lobby_typed(int mode);
extern int gt4_coop_option(int which);
extern void gt4_coop_option_set(int which, int v);
extern void gt4_coop_drawn(char *line, char *notice, int n);
extern int gt4_coop_pointer(int row, char *name, int n, float *x, float *y); /* of the player in that row of the list: nonzero to be shown */
extern int gt4_coop_ask(char *text, int n);
extern int gt4_coop_asking(void);
extern void gt4_coop_answer(int yes);
extern int gt4_coop_asked(char *race, char *course, int n);
extern void gt4_coop_picking(int how);
extern int gt4_coop_may_enter(const char *race, const char *course, char *why, int n); /* coop_menu.c */
extern int gt4_envflag(const char *);
extern char *D_00622F4C; /* the save's contents; +0xBC30 the garage, its +0x7D08 the car in use, +0x81C8 which it is */
extern char *cl_car_spec(void *record) __asm__("_func_00441248");
extern const char *cl_car_name(void *spec) __asm__("_func_00445450");
#include "coop_fmt.h"
/* the keyboard's (coop_lobby.cpp) */
extern void gt4_coop_keys_open(int mode, const char *text);
extern int gt4_coop_key(int c);
extern int gt4_coop_keys_typed(void);
extern int gt4_coop_keys_full(void);
extern void gt4_coop_keys_text(char *out, int n);

enum { HEADLINE, DETAIL, LINK, FIRST, SECOND, CODE, NAME, FIRST_TIP, SECOND_TIP, SURE };
enum { BY_CODE = 1, BY_NAME };
enum { ROWS = 6 }; /* of the player list (kRows in coop_lobby.cpp) */

static int same(const char *a, const char *b)
{
    while (*a && *a == *b) a++, b++;
    return *a == *b;
}

static void set_text(char *face, const char *words)
{
    char *s;
    if (!face) return;
    str_init(&s, *words ? words : " ");
    cl_set_text(face, &s);
    str_release(&s);
}

/* kept: what a face shows, so that its text is only made anew when it changes */
static int changed(char *kept, const char *now)
{
    int i = 0;
    if (same(kept, now)) return 0;
    for (; now[i] && i < WORDS - 1; i++) kept[i] = now[i];
    kept[i] = 0;
    return 1;
}

static void show(char *widget, int on)
{
    if (widget && (I32(widget, 0x98) >> 14 & 1) != on) g_ro_265E50(widget, on);
}

/* ---- the lobby page ---- */
static char shown[SECOND_TIP + 1][WORDS];
static char *lobby;     /* the page while it is open */
static int keys, caps;  /* what the keyboard is for; which letters it shows */
static int join_next;   /* the code being typed is to be joined with at once */

static char *part(char *root, int what)
{
    char *pane;
    switch (what) {
    case HEADLINE: return member(member(root, "Message"), "line1");
    case LINK: return member(member(root, "Players"), "linked");
    default: break;
    }
    pane = member(root, "Session");
    switch (what) {
    case FIRST: return member(member(pane, "First"), "label");
    case SECOND: return member(member(pane, "Second"), "label");
    case CODE: return member(member(member(pane, "Code"), "Box"), "typed");
    default: return member(member(member(pane, "Name"), "Box"), "typed");
    }
}

static char *option(char *root, int which) { return member(member(member(root, "Session"), which == 2 ? "Names" : which ? "Pointer" : "Invites"), "OptionMenu"); }

/* the help line of a button, and the line itself if it is that button's that shows */
static void button_tip(char *root, char *button, const char *words, char *win)
{
    char *s;
    if (!button) return;
    str_init(&s, words), cl_tip(button, &s), str_release(&s);
    if (win && cl_focused(win) == button) str_init(&s, words), cl_tip_shown(member(member(root, "ToolTip"), "tip"), &s), str_release(&s);
}

/* a name too wide for its place is cut, with dots */
static void set_name(char *face, char *words)
{
    float w, h;
    int n = 0;
    set_text(face, words);
    if (!face) return;
    while (words[n]) n++;
    for (cl_text_size(face, &w, &h); w > 146.0f && n > 4; n--) {
        words[n - 4] = words[n - 3] = words[n - 2] = '.', words[n - 1] = 0;
        set_text(face, words);
        cl_text_size(face, &w, &h);
    }
}

/* the status pane's smaller words, on one line or two */
static void set_lines(char *pane, char *words)
{
    int i = 0;
    while (words[i] && words[i] != '\n') i++;
    set_text(member(pane, "line3"), words[i] ? words + i + 1 : "");
    words[i] = 0;
    set_text(member(pane, "line2"), words);
}

static void player_list(char *root, int all)
{
    static const char *const parts[] = { "who", "doing", "ping" };
    static char was[ROWS][3][WORDS];
    char now[WORDS], name[3] = "P0";
    char *list = member(root, "Players"), *row;
    int i, k, here = 0;
    for (i = 0; i < ROWS; i++) {
        name[1] = (char)('0' + i);
        if (!(row = member(list, name))) continue;
        for (k = 0; k < 3; k++) {
            here = gt4_coop_lobby_player(i, k, now, sizeof now);
            if (changed(was[i][k], now) || all) {
                if (k) set_text(member(row, parts[k]), now);
                else set_name(member(row, parts[k]), now);
            }
        }
        show(member(row, "icon"), here), show(member(row, "nobody"), !here);
    }
}

static void lobby_words(char *root, int all, char *win)
{
    char now[WORDS];
    int i;
    player_list(root, all);
    for (i = FIRST_TIP; i <= SECOND_TIP; i++) {
        gt4_coop_lobby(i, now, sizeof now);
        if (changed(shown[i], now) || all) button_tip(root, member(member(root, "Session"), i == FIRST_TIP ? "First" : "Second"), now, win);
    }
    for (i = 0; i <= NAME; i++) {
        gt4_coop_lobby(i, now, sizeof now);
        if (!changed(shown[i], now) && !all) continue;
        if (i == DETAIL) set_lines(member(root, "Message"), now);
        else set_text(part(root, i), now);
        if (i == FIRST) { /* (no words: no button) */
            char *pane = member(root, "Session"), *first = member(pane, "First");
            if (!*now && first && I32(first, 0x98) >> 14 & 1 && !all) g_ro_235C80(root, member(pane, "Second"));
            show(first, *now != 0);
        }
    }
}

/* ---- the keyboard ---- */
static void letters(char *root)
{
    char *board = member(root, "Keyboard");
    show(member(board, "LowerCase"), !caps);
    show(member(board, "UpperCase"), caps);
}

static void key_text(char *root)
{
    char text[WORDS], *s;
    char *input = member(member(root, "Keyboard"), "input");
    if (!input) return;
    gt4_coop_keys_text(text, sizeof text);
    str_init(&s, text);
    cl_input_set(input, &s);
    str_release(&s);
}

static void keyboard_for(char *from, char *context, int what)
{
    char text[WORDS];
    keys = what;
    gt4_coop_lobby(what == BY_CODE ? CODE : NAME, text, sizeof text);
    gt4_coop_keys_open(what, what == BY_NAME ? text : "");
    start_page(context, from, "CoopKeyRoot");
}

static void keys_done(char *root, char *context, int take)
{
    if (take && !gt4_coop_keys_full()) {
        sound("disable");
        return;
    }
    sound(take ? "ok" : "cancel");
    if (take) {
        gt4_coop_lobby_typed(keys);
        if (keys == BY_CODE && join_next) gt4_coop_lobby_press(1);
    }
    join_next = 0;
    gt4_coop_keys_open(0, "");
    start_page(context, root, "CoopRoot");
}

/* a key of the page's by its name: "key_a", "key_space" */
static void press_key(char *root, char *context, const char *name)
{
    static const struct { const char *name; char c; } words[] = {
        { "space", ' ' }, { "backspace", 8 }, { "dot", '.' }, { "comma", ',' }, { "slash", '/' }, { "colon", ':' }, { "semicolon", ';' },
    };
    int i;
    char c = name[1] ? 0 : name[0];
    if (same(name, "enter")) {
        keys_done(root, context, 1);
        return;
    }
    if (same(name, "capslock") && keys == BY_NAME) {
        caps = !caps;
        letters(root);
        sound("ok");
        return;
    }
    for (i = 0; i < (int)(sizeof words / sizeof words[0]); i++)
        if (same(name, words[i].name)) c = words[i].c;
    if (c && gt4_coop_key(c)) {
        sound(c == 8 ? "cancel" : "ok");
        key_text(root);
    } else
        sound("disable");
}

static int question(char *context, char *page, const char *title, const char *words);

static char *page_at(char *widget, const char *name)
{
    int d;
    for (d = 0; d < 16 && widget; d++, widget = *(char **)(widget + 0x54))
        if (named(widget, name)) return widget;
    return 0;
}

/* ---- the hooks, beside the ReGPU pages' ---- */

/* a page has opened */
void gt4_coop_page_init(char *root, char *context)
{
    int i;
    if (root == lobby || named(root, "TopRoot")) lobby = 0;
    if (named(root, "CoopRoot")) {
        lobby = root;
        lobby_words(root, 1, 0);
        for (i = 0; i < 3; i++) {
            char *menu = option(root, i);
            if (menu) g_ro_2C9898(menu, context, gt4_coop_option(i));
        }
        g_ro_235C80(root, member(member(root, "Session"), gt4_coop_lobby_free() ? "First" : "Second"));
    } else if (named(root, "CoopKeyRoot")) {
        char *board = member(root, "Keyboard");
        lobby = 0;
        caps = keys == BY_CODE;
        letters(root);
        set_text(member(board, "what"), keys == BY_CODE ? "Session Code" : "Your Name");
        set_text(member(root, "tip"), keys == BY_CODE ? "Enter the six letters and numbers of your friend's code." : "Up to 12 letters. This is the name your friends see.");
        key_text(root);
        g_ro_235C80(root, member(member(board, caps ? "UpperCase" : "LowerCase"), caps ? "key_Q" : "key_q"));
    }
}

/* a widget is activated: 1 if it is one of these */
int gt4_coop_activate(char *widget, char *context)
{
    char *root = page_at(widget, "CoopKeyRoot");
    if (root) {
        const char *name = I32(widget, 0x10) ? g_ro_GetName(I32(widget, 0x10)) : 0;
        if (!name || name[0] != 'k' || name[1] != 'e' || name[2] != 'y' || name[3] != '_') return 0;
        press_key(root, context, name + 4);
        return 1;
    }
    root = page_at(widget, "CoopRoot");
    if (root) {
        char *row = *(char **)(widget + 0x54);
        const int first = named(widget, "First");
        if (named(widget, "Box")) {
            if (!gt4_coop_lobby_free()) {
                sound("disable");
                return 1;
            }
            sound("ok");
            join_next = 0;
            keyboard_for(root, context, named(row, "Code") ? BY_CODE : BY_NAME);
            return 1;
        }
        if (!first && !named(widget, "Second")) return 0;
        sound("ok");
        if (!first) {
            char sure[WORDS];
            gt4_coop_lobby(SURE, sure, sizeof sure);
            if (*sure && !question(context, root, "Co-op", sure)) return 1;
        }
        if (gt4_coop_lobby_press(!first) == 2) {
            join_next = 1;
            keyboard_for(root, context, BY_CODE);
        }
        return 1;
    }
    if (!named(widget, "Coop") || !(root = page_at(widget, "TopRoot"))) return 0;
    sound("ok");
    start_page(context, root, "CoopRoot");
    return 1;
}

/* A key on the map's page: its script sees Enter (the cross button) first, and calls the handler of the place the pointer
   is on. This one has none: 1 if it was pressed. */
int gt4_coop_map_key(char *root, char *context, char *event)
{
    char *widget;
    if (I32(event, 0x20) != 0xFF0D || !named(root, "TopRoot")) return 0;
    widget = cl_prelight(context);
    return widget && named(widget, "Coop") && gt4_coop_activate(widget, context);
}

/* the cancel button, at widget (then at what holds it) */
int gt4_coop_cancel(char *widget, char *context)
{
    if (named(widget, "CoopKeyRoot")) {
        keys_done(widget, context, 0);
        return 1;
    }
    if (!named(widget, "CoopRoot")) return 0;
    sound("cancel");
    start_page(context, widget, "TopRoot");
    return 1;
}

/* the pointer comes to a widget or goes: the map's own places have a script for it (TopRoot's on_enter and on_leave,
   which turn their models) */
void gt4_coop_hover(char *widget, char *context, int on)
{
    char *root;
    int fn[4], ret[4], args[2], sym;
    if (!named(widget, "Coop") || !(root = page_at(widget, "TopRoot"))) return;
    g_ro_30BB18(fn);
    sym = symbol(on ? "on_enter" : "on_leave");
    g_ro_3069F8(root, fn, &sym);
    if (fn[0]) {
        g_ro_309348(&args[0], &context);
        g_ro_309348(&args[1], &widget);
        call((char *)fn[0], ret, 2, args);
        g_ro_309378(ret, 2);
        g_ro_309378(&args[1], 2);
        g_ro_309378(&args[0], 2);
    } else
        gt4_dbg("co-op: the map has no %s", on ? "on_enter" : "on_leave");
    g_ro_309378(fn, 2);
}

/* GT4's own question, over the page that is open: 1 yes */
static int question(char *context, char *page, const char *title, const char *words)
{
    char *project = g_ro_25C110(page), *s;
    int fn[4], ret[4], args[4], sym, yes = 0, i;
    g_ro_30BB18(fn);
    sym = symbol("openConfirmDialog");
    if (project) g_ro_3069F8(project, fn, &sym);
    if (fn[0]) {
        g_ro_309348(&args[0], &context);
        g_ro_2FE278(&args[1], 1); /* yes and no */
        str_init(&s, words), g_ro_314B20(&args[2], &s), str_release(&s);
        str_init(&s, title), g_ro_314B20(&args[3], &s), str_release(&s);
        call((char *)fn[0], ret, 4, args);
        if (ret[0]) {
            char *o = (char *)ret[0];
            VEntry *e = (VEntry *)(*(char **)(o + 4) + 0x58); /* toInt */
            yes = ((int (*)(void *))e->fn)(o + e->delta);
        }
        g_ro_309378(ret, 2);
        for (i = 3; i >= 0; i--) g_ro_309378(&args[i], 2);
    }
    g_ro_309378(fn, 2);
    return yes;
}

static void question_over(char *context, char *page)
{
    char *project = g_ro_25C110(page);
    int fn[4], ret[4], args[1], sym;
    g_ro_30BB18(fn);
    sym = symbol("cancelConfirmDialog");
    if (project) g_ro_3069F8(project, fn, &sym);
    if (fn[0]) {
        g_ro_309348(&args[0], &context);
        call((char *)fn[0], ret, 1, args);
        g_ro_309378(ret, 2);
        g_ro_309378(&args[0], 2);
    }
    g_ro_309378(fn, 2);
}

/* ---- the car for another player's race ---- */

/* obj's script function, called: its answer as a number, -1 it has none of that name */
static int run(char *obj, const char *name, int n, int *args)
{
    int fn[4], ret[4], sym = symbol(name), r = -1;
    if (!obj) return -1;
    g_ro_30BB18(fn);
    g_ro_3069F8(obj, fn, &sym);
    if (fn[0]) {
        r = 0;
        call((char *)fn[0], ret, n, args);
        if (ret[0]) {
            char *o = (char *)ret[0];
            VEntry *e = (VEntry *)(*(char **)(o + 4) + 0x58); /* toInt */
            r = ((int (*)(void *))e->fn)(o + e->delta);
        }
        g_ro_309378(ret, 2);
    } else
        gt4_dbg("co-op: the menus have no %s", name);
    g_ro_309378(fn, 2);
    return r;
}

/* The tyres the race or its track asks for, put on the car if it has them, and the player told so: as at the events' own
   buttons (checkEntryTire) */
void gt4_coop_tyres(char *context, char *page, const char *race, const char *course)
{
    char *s;
    int args[3], i;
    if (gt4_envflag("GT4_COOP_ANYCAR")) return; /* test runs */
    g_ro_309348(&args[0], &context);
    str_init(&s, race), g_ro_314B20(&args[1], &s), str_release(&s);
    if (*course) str_init(&s, course), g_ro_314B20(&args[2], &s), str_release(&s);
    else g_ro_30BB18(&args[2]);
    run(g_ro_25C110(page), "checkEntryTire", 3, args);
    for (i = 2; i >= 0; i--) g_ro_309378(&args[i], 2);
}

static int picking;    /* 1 the garage is to open, 2 it has */
static int pick_from;  /* the car in use before */

static int car_in_use(void) { return I32(D_00622F4C + 0xBC30, 0x81C8); }

/* GT4's garage, as its button at home opens it. 0: a championship is under way, and its car stays (the game says so) */
static int garage(char *context, char *page)
{
    char *project = g_ro_25C110(page), *root = member(project, "GarageRoot");
    int args[2], ok;
    g_ro_309348(&args[0], &context);
    g_ro_2FE278(&args[1], 0);
    ok = run(project, "sureNoSuspended", 2, args) != 0;
    if (ok) {
        run(root, "resetCondition", 0, args);
        run(root, "open", 1, args);
        picking = 1, pick_from = car_in_use();
        gt4_coop_picking(1);
    }
    g_ro_309378(&args[1], 2);
    g_ro_309378(&args[0], 2);
    return ok;
}

/* The player said yes to an invitation: in this car, or in another? picked: they have just picked it */
static void which_car(char *context, char *page, int picked)
{
    char race[40], course[40], why[64], words[512];
    const char *car;
    int may, yes;
    picking = 0;
    if (!gt4_coop_asked(race, course, sizeof race)) {
        gt4_coop_picking(-1);
        return;
    }
    may = gt4_coop_may_enter(race, course, why, sizeof why);
    if (may < 0 || (may && picked)) { /* (or join says why no car can) */
        gt4_coop_answer(1);
        return;
    }
    car = cl_car_name(cl_car_spec(D_00622F4C + 0xBC30 + 0x7D08));
    if (may) snprintf(words, sizeof words, "Race in your %s?\nCancel to choose another car.", car);
    else snprintf(words, sizeof words, "Your %s cannot enter:\n%s. Choose another car?", car, why);
    yes = question(context, page, "Your Car", words);
    if (!gt4_coop_asking()) gt4_coop_picking(-1);
    else if (may && yes) gt4_coop_answer(1);
    else if (may == 0 && !yes) gt4_coop_answer(0);
    else if (picked) picking = 2, pick_from = car_in_use(); /* (the garage is open) */
    else if (!garage(context, page)) gt4_coop_answer(0);
}

/* in the garage: its list comes back once the player is in another car and the game has saved */
static void pick_turn(char *context, char *page)
{
    const char *name = I32(page, 0x10) ? g_ro_GetName(I32(page, 0x10)) : "";
    const char *end = name;
    while (*end) end++;
    if (end - name >= 6 && same(end - 6, "Dialog")) return;
    if (!gt4_coop_asking()) picking = 0, gt4_coop_picking(-1);
    else if (same(name, "GarageRoot")) {
        picking = 2;
        if (car_in_use() >= 0 && car_in_use() != pick_from) which_car(context, page, 1);
    } else if (picking == 2 && !same(name, "CarViewRoot"))
        picking = 0, gt4_coop_picking(0);
}

/* each turn of the menus' event loop, where their scripts can be called */
void gt4_coop_lobby_turn(char *context)
{
    static char *asked; /* the page the question is over */
    char words[WORDS], *at_page, *at_win;
    at_win = cl_window(context, 0);
    if (!at_win) return;
    if (asked) {
        if (!gt4_coop_asking()) question_over(at_win, asked), asked = 0;
        return;
    }
    at_page = cl_page(at_win); /* (asked for each time: a menu that ends takes its pages along) */
    if (!at_page) return;
    if (picking) {
        asked = at_page;
        pick_turn(at_win, at_page);
        asked = 0;
        return;
    }
    if (named(at_page, "CoopKeyRoot")) {
        char *page = at_page;
        const int enter = gt4_coop_keys_typed();
        key_text(page);
        if (enter) keys_done(page, at_win, 1);
        return;
    }
    if (gt4_coop_ask(words, sizeof words)) {
        int yes;
        asked = at_page;
        sound("ok");
        yes = question(at_win, at_page, "Invitation", words);
        if (yes) which_car(at_win, at_page, 0);
        else gt4_coop_answer(0);
        asked = 0;
    }
}

/* the pointer of the player in a row of the list: 0 the arrow, 1 the name's pane, 2 the name */
static char *pointer_part(char *root, int what, int row)
{
    static const char *const parts[] = { "CoopPointer", "CoopTag", "CoopTagText" };
    char name[16];
    int n = 0;
    while (parts[what][n]) name[n] = parts[what][n], n++;
    name[n] = (char)('0' + row), name[n + 1] = 0;
    return member(root, name);
}

/* what lies over the pages, drawn by the window's frame (ui_rootwindow.c) before its own pointer: of the pointer's page
   the game draws the pointer alone */
void gt4_coop_overlay(char *win, void (*draw)(char *win, char *widget))
{
    static const char *const parts[] = { "CoopStrip", "CoopDot", "CoopWhere", "CoopToast", "CoopToastText" };
    char *root = *(char **)(win + 0x1D08), *w, *turn;
    int i, k, held[4];
    if (!root || !named(root, "CursorRoot")) return;
    for (i = 0; i < (int)(sizeof parts / sizeof parts[0]); i++)
        if ((w = member(root, parts[i])) && I32(w, 0x98) >> 14 & 1) draw(win, w);
    for (i = 1; i < ROWS; i++)
        for (k = 0; k < 3; k++) {
            if (!(w = pointer_part(root, k, i)) || !(I32(w, 0x98) >> 14 & 1)) continue;
            if (!k) { /* (turned as the pointer rests) */
                cl_turn_get(held, w);
                turn = (char *)held[0];
                cl_turn_none(turn), cl_turn_z(turn, -22.5f), cl_turn_move(turn, -16.0f, 0.0f);
                cl_turn_set(w, held);
                cl_turn_over(held, 2);
            }
            draw(win, w);
        }
}

/* each frame, with the window the pointer lives on, its page, and where that is */
void gt4_coop_lobby_frame(char *win, char *page, const float *bounds)
{
    static char line[WORDS], notice[WORDS], name[ROWS][WORDS];
    static char *was;
    static int was_up;
    char l[WORDS], t[WORDS], n[WORDS];
    char *root = *(char **)(win + 0x1D08), *face;
    float x, y, w, h;
    int i, all, up;

    if (lobby && page == lobby) {
        lobby_words(lobby, 0, win);
        for (i = 0; i < 3; i++) {
            char *menu = option(lobby, i);
            if (menu) gt4_coop_option_set(i, I32(menu, 0xD8));
        }
    }
    gt4_coop_drawn(l, t, sizeof l);
    if (page && (named(page, "CarViewRoot") || named(page, "BuyCarRoot"))) *l = 0; /* (the car's figures, the showroom's keys are there) */
    if (!root || !named(root, "CursorRoot") || !member(root, "CoopStrip")) return;
    all = root != was; /* (the pointer's project was read anew) */
    was = root;
    up = page && (named(page, "RaceEventRoot") || named(page, "PracticeRoot") || named(page, "ChampionshipRoot") || named(page, "AfterRoot"));
    if (up != was_up || all) { /* (before a race the icons are down there, and the band at the top is free) */
        was_up = up;
        cl_y(member(root, "CoopStrip"), up ? 4.0f : 404.0f), cl_y(member(root, "CoopDot"), up ? 11.0f : 411.0f), cl_y(member(root, "CoopWhere"), up ? 5.0f : 405.0f);
    }
    if (changed(line, l) || all) {
        if (*l) {
            set_text(face = member(root, "CoopWhere"), l);
            cl_text_size(face, &w, &h);
            cl_w(member(root, "CoopStrip"), w + 37.0f);
        }
        show(member(root, "CoopStrip"), *l != 0), show(member(root, "CoopDot"), *l != 0), show(member(root, "CoopWhere"), *l != 0);
    }
    if (changed(notice, t) || all) {
        if (*t) {
            set_text(face = member(root, "CoopToastText"), t);
            cl_text_size(face, &w, &h);
            w += 36.0f;
            cl_w(member(root, "CoopToast"), w), cl_x(member(root, "CoopToast"), 320.0f - w * 0.5f);
        }
        show(member(root, "CoopToast"), *t != 0), show(member(root, "CoopToastText"), *t != 0);
    }
    for (i = 1; i < ROWS; i++) {
        char *arrow = pointer_part(root, 0, i), *pane = pointer_part(root, 1, i);
        const int on = gt4_coop_pointer(i, n, sizeof n, &x, &y);
        face = pointer_part(root, 2, i);
        if (on && arrow && pane && face) {
            if (changed(name[i], n) || all) {
                set_text(face, n);
                cl_text_size(face, &w, &h);
                cl_w(pane, w + 12.0f), cl_w(face, w + 12.0f);
            }
            x = x * bounds[2], y = y * bounds[3];
            cl_x(arrow, x), cl_y(arrow, y);
            cl_x(pane, x + 12.0f), cl_y(pane, y + 28.0f);
            cl_x(face, x + 12.0f), cl_y(face, y + 28.0f);
        }
        show(arrow, on), show(pane, on), show(face, on);
    }
}
