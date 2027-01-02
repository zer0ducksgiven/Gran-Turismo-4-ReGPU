/* GT Mode co-op in the menus (docs/COOP-PLAN.md): tells the other copy which page this one shows and where its
   pointer is (what is shown of the other player is coop_lobby.c's). Also the used car dealers' week, the starter's for both while connected.

   A page is its root window's name (the GT Mode script's TopRoot, the world map, HomeRoot, UsedCarRoot...). The
   pointer goes as a part of the picture; on the world map, which scrolls, as a part of the map. */

#include "../include/grid_ext.h"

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

#include "coop_fmt.h"

static int same(const char *a, const char *b) {
    while (*a && *a == *b) a++, b++;
    return *a == *b;
}

static int dialog(const char *name) {
    const char *end = name;
    while (*end) end++;
    return end - name >= 6 && same(end - 6, "Dialog");
}

/* The pages that are the same for everybody, where a friend's pointer says something: not the showrooms, the garage, the
   shops and the lists, where each player has another car, maker or place in the list before them and the pointer and its
   name lay over what they were not meant for (the Purchase key). Where the friend is, the line at the bottom still says. */
static int pointers_meet(const char *name) {
    static const char *const pages[] = { "TopRoot", "HomeRoot", "CoopRoot", "RaceEventRoot", "PracticeRoot", "ChampionshipRoot", "PrizeRoot", "AfterRoot" };
    for (int i = 0; i < (int)(sizeof pages / sizeof pages[0]); i++)
        if (same(name, pages[i])) return 1;
    return 0;
}

static char *map; /* the scrolling content seen since the last look, and its root window */
static void *map_root;

/* every frame a scroll window follows its focus or the mouse (func_002D3610) */
void gt4_coop_scroll(void *content, void *root) {
    map = (char *)content, map_root = root;
}

/* ---- An event both race ---- (the lobby is hal/coop_net.cpp) */
extern int *hud __asm__("_D_006187A8"); /* the event's page: [0] what it ended with (1 Start, 14 B-spec's Start, 2 back), +0x480 the race is over */
extern int race_seed __asm__("_RaceInformation__random"); /* what an event's field is picked with */
extern void cm_finish(void *context) __asm__("_func_00251C08"); /* ends the menu project */
extern void func_0042FBB0(void *sequence, const char *name);
extern void func_0042FBF0(void *sequence, const char *project);
extern void func_0042FC10(void *sequence, const char *page);
extern void func_0043A220(void *block, const char *race);
extern void func_004452F8(void *to, const void *from); /* a car's whole set-up, 0x178 bytes */
extern void func_003C0700(void *course);               /* the paint of every car's model */
extern void gt4_dbg(const char *, ...);
extern int gt4_coop_shared(void);
extern int gt4_coop_race_role(void);
extern int gt4_envflag(const char *);
extern void gt4_part_test(void);
extern void gt4_part_hurt(char *record);
extern int gt4_coop_event_open(void);
extern int gt4_coop_event_gone(void);
extern int gt4_coop_guests(void);             /* the players in the race besides its starter: the last cars of its field */
extern int gt4_coop_own_id(int cars);         /* this player's car in the starter's numbers */
extern int gt4_coop_player_in(int id);        /* that car's player is still in the event */
extern int gt4_coop_grid_limit(void);
extern int gt4_coop_event_start(void);
extern int gt4_coop_join(char *race, char *course, int n);
extern void func_004307D0(long long *rec, const char *code); /* a car's key and code */
extern long long cm_row_id(void *db, const char *label, int table) __asm__("_func_00443E00");
extern char D_006235A8[];
extern int gt4_coop_test_event(char *race, int n);
extern void gt4_coop_joining(const char *why_not, int another);
extern long long cm_car_id(const char *code) __asm__("_func_00447BB8"); /* -1 none */
extern void gt4_coop_event_field_put(int seed, int rivals, int i, const char *car, int colour);
extern int gt4_coop_event_field_get(int *seed, int *rivals, int i, char *car, int n, int *colour);
extern int gt4_coop_invited(char *race, char *course, int n);
extern void gt4_coop_event_name(const char *race, const char *name);
extern int gt4_coop_car_fits(const char *race, const char *course, char *why, int n); /* coop_rules.c */
extern const char *cm_words(void *dictionary, const char *page, const char *key) __asm__("_func_00486028");
extern void gt4_coop_entry_put(int index, int count, int laps, int start, int kind, int points, const void *spec);
extern int gt4_coop_entry_get(int index, int *count, int *laps, int *start, int *kind, int *points, void *spec);

extern void gt4_coop_entry_bad(int index);
extern int gt4_coop_spec_good(void *spec, int kind); /* coop_rules.c */

static int came; /* the points of the last car taken */
static int take_entry(int index, int *count, int *laps, int *start, int *kind, void *spec) {
    if (!gt4_coop_entry_get(index, count, laps, start, kind, &came, spec)) return 0;
    if (gt4_coop_spec_good(spec, *kind)) return 1;
    gt4_coop_entry_bad(index);
    return 0;
}

static int ending; /* the menus are to end */
extern void gt4_coop_lobby_turn(void *context);
extern void gt4_coop_tyres(char *context, char *page, const char *race, const char *course);
extern void gt4_coop_lobby_frame(void *win, char *page, const float *bounds);
extern char *cm_window(void *context, int i) __asm__("_func_00251BD8");
static void *held; /* the menu project that ended with Start, kept on (its page has faded out) until the race begins */

static int event_answer(void) {
    const int r = gt4_coop_event_start();
    if (r == 3) hud[0] = 2;
    return r;
}

/* MRenderContext.finish: nonzero keeps the project running */
int gt4_coop_finish(void *context) {
    if (!gt4_coop_role() || !gt4_coop_event_open() || !hud || (hud[0] != 1 && hud[0] != 14) || hud[0x120]) return 0;
    if (hud[0] == 14) gt4_dbg("co-op: started in B-spec");
    if (event_answer()) return 0;
    held = context;
    return 1;
}

static void event_poll(void) {
    void *c = held;
    if (c && event_answer()) {
        held = 0;
        ending = 3; /* (faded out already) */
    }
}

static void join(const char *race, const char *course);
int gt4_coop_may_enter(const char *race, const char *course, char *why, int n);
/* a yes to an invitation, where the menus' scripts can be called */
static void join_turn(void *context) {
    static int busy; /* (its dialog has turns of its own) */
    char race[40], course[40], why[64], *win = cm_window(context, 0), *page = win ? cm_page(win) : 0, *project;
    const char *name = page && I32(page, 0x10) ? cm_sym_name(I32(page, 0x10)) : 0;
    if (busy || ending || !name || dialog(name) || !(project = cm_project(page)) || !same(cm_module_name(project), "GTmodeProject")) return;
    if (!gt4_coop_join(race, course, sizeof race)) return;
    busy = 1;
    if (gt4_coop_may_enter(race, course, why, sizeof why) > 0) gt4_coop_tyres(win, page, race, course);
    busy = 0;
    join(race, course); /* (which says so if the race is gone) */
}

/* each turn of the menus' event loop (func_00251EC8). As the menus' own way out: the page fades out, then they end */
void gt4_coop_menu_end(void *context) {
    static int frames;
    char *win, *fade;
    gt4_coop_lobby_turn(context); /* coop_lobby.c */
    join_turn(context);
    if (!ending) return;
    win = cm_window(context, 0);
    fade = win ? *(char **)(win + 0x6D8) : 0; /* mTransition: +0x18 nonzero once it is out */
    if (ending == 1) {
        ending = 2;
        frames = 0;
        if (fade) {
            const struct { short delta, index; void (*fn)(void *, void *); } *e = (void *)(*(char **)(fade + 4) + 0x190); /* panOut */
            e->fn(fade + e->delta, win);
            return;
        }
    }
    if (ending == 2 && fade && !I32(fade, 0x18) && ++frames < 120) return;
    ending = 0;
    cm_finish(context);
}

/* a championship's own label ends in its number of rounds and 00, each round's in the round's number */
static int rounds_of(const char *race) {
    int n = 0;
    while (race[n]) n++;
    if (n < 6 || race[n - 5] != '_' || race[n - 1] != '0' || race[n - 2] != '0') return 0;
    return (race[n - 4] - '0') * 10 + race[n - 3] - '0';
}

/* The question was answered with yes: what the race's own button does (gtmode's EventCourseRoot), licence aside. The
   Family Cup is one race for all the tracks (CourseEntryRoot): the track picked goes along, "" the race's own. Its
   rivals, which that menu picks too, are set by the caller. */
static void open_event(const char *race, const char *course) {
    char *b = D_00622F4C, *sequence = b + 0x3A368;
    int i;
    gt4_dbg("co-op: opening event %s%s%s", race, *course ? " on " : "", course);
    for (i = 0; i < 0x3F && course[i]; i++) b[4 + i] = course[i];
    b[4 + i] = 0;
    I32(b, 0xD4) = 0;         /* nor rivals */
    func_0043A220(b + 4, race);
    func_0042FBF0(sequence, "gtmode");
    func_0042FC10(sequence, "TopRoot");
    func_0042FBB0(sequence, same(race, "practice") ? "practice" : rounds_of(race) ? "championship" : "solo_event"); /* (a Track Meet, a series) */
    ending = 1;
}

extern void gt4_coop_weigh(int on);
extern const char *gt4_coop_event_known(const char *label, const char *course, int rounds); /* coop_rules.c */
/* may the car in use enter: 1, 0 not this car, -1 no car can; and why not */
int gt4_coop_may_enter(const char *race, const char *course, char *why, int n) {
    if (*course && cm_row_id(D_006235A8, course, 0x22) == -1) { /* (a track from a mod) */
        snprintf(why, n, "this game does not have the track");
        return -1;
    }
    if (I32(D_00622F4C + 0xBC30, 0x81C8) < 0) {
        snprintf(why, n, "you need a car");
        return -1;
    }
    gt4_coop_weigh(1); /* (by the friend's rules for it) */
    if (!same(race, "practice") && gt4_coop_event_known(race, course, rounds_of(race))) {
        gt4_coop_weigh(0);
        snprintf(why, n, "this game does not have the event");
        return -1;
    }
    n = gt4_coop_car_fits(race, course, why, n);
    gt4_coop_weigh(0);
    return n;
}

static void join(const char *race, const char *course) {
    char why[64];
    const int may = gt4_coop_may_enter(race, course, why, sizeof why), fits = may > 0;
    gt4_coop_joining(fits ? 0 : why, may == 0);
    if (fits) {
        char car[40], *b = D_00622F4C;
        int i, seed_, n = 0, colour;
        open_event(race, course);
        for (i = 0; gt4_coop_event_field_get(&seed_, &n, i, car, sizeof car, &colour) && i < n; i++) {
            char *e = b + 0xD8 + (i + 1) * 0x68;
            if (cm_car_id(car) == -1) break;
            func_004307D0((long long *)e, car);
            I32(e, 0x48) = colour;
        }
        I32(b, 0xD4) = i == n ? n : 0;
        if (same(race, "practice")) I32(b, 0xC4) = n + 1; /* (its field's size) */
    }
}

static void code_end(char **s) { while (**s && **s != '+') ++*s; }

extern const char *gt4_vspec_synth(const char *what);
/* a test's event (GT4_COOP_OPEN): the Family Cup's menu leaves a track and five rivals */
static void test_event(char *what) {
    char *course = what, *cars, *b = D_00622F4C;
    int i = 0;
    while (*course && *course != '@') course++;
    if (*course) *course++ = 0;
    cars = course;
    while (*cars && *cars != '@') cars++;
    if (*cars) *cars++ = 0;
    if (same(what, "synth") || same(what, "champ")) { /* Z-tune's own, as its page starts it with its last choices */
        const char *no;
        if (*what == 'c') { /* (two rounds of one short course, so that a test sees the end of one) */
            static const char *const rounds[] = { "Round1", "Round2" };
            char say[40];
            int r, k;
            gt4_vspec_synth("cb:pick|Rounds|0");
            for (r = 0; r < 2; r++)
                for (k = 0; k < 80; k++) {
                    snprintf(say, sizeof say, "cb:pick|%s|%d", rounds[r], k);
                    gt4_vspec_synth(say);
                    snprintf(say, sizeof say, "cb:logo|%s", rounds[r]);
                    if (same(gt4_vspec_synth(say), "tsukuba")) break;
                }
        }
        gt4_vspec_synth(*what == 's' ? "car|ka_01|68|900" : "cb:car|ka_01|68|900");
        no = gt4_vspec_synth(*what == 's' ? "start" : "cb:start");
        gt4_dbg("co-op: a test's %s: %s", what, *no ? no : "made");
        what = *what == 's' ? "am_zzsynthx_0001" : (char *)gt4_vspec_synth("cb:code");
    }
    open_event(what, course);
    while (*cars && i < 5) {
        char *end = cars;
        const int more = (code_end(&end), *end == '+');
        *end = 0;
        i++;
        func_004307D0((long long *)(b + 0xD8 + i * 0x68), cars);
        I32(b, 0xD8 + i * 0x68 + 0x48) = 0;
        cars = more ? end + 1 : end;
    }
    I32(b, 0xD4) = i;
    if (same(what, "practice")) I32(b, 0xC4) = i + 1;
}

/* The event's course is built twice when its race is shared: for the page with the event's own field, and before the
   race with a car more for each guest. The starter's field comes out the same from the same seed; a guest's is the starter's. */
extern void gt4_coop_cars_set(int cars); /* coop.c */
static int seed, seeded, guest_count, guest_laps;

void gt4_coop_event_begin(void) {
    char spec[0x178];
    char *b = D_00622F4C;
    int start, kind, i, n, s;
    guest_count = 0;
    if (gt4_coop_race_role() == 1 && seeded) race_seed = seed;
    else if (gt4_coop_event_field_get(&s, &n, -1, 0, 0, 0)) race_seed = s; /* (so the page lists the starter's cars) */
    else if (gt4_coop_role()) {
        seed = race_seed, seeded = 1;
        n = I32(b, 0xD4) > 5 ? 5 : I32(b, 0xD4);
        gt4_coop_event_field_put(seed, n, -1, 0, 0);
        for (i = 0; i < n; i++) gt4_coop_event_field_put(seed, n, i, b + 0xD8 + (i + 1) * 0x68 + 8, I32(b, 0xD8 + (i + 1) * 0x68 + 0x48));
    }
    if (gt4_coop_race_role() == 2 && !take_entry(0, &guest_count, &guest_laps, &start, &kind, spec)) guest_count = 0;
}

int gt4_coop_event_cars(int own) {
    if (!gt4_coop_shared()) return own;
    if (guest_count) return guest_count;
    if (own > gt4_coop_grid_limit()) own = gt4_coop_grid_limit(); /* (a friend's PC may have room for less) */
    own += gt4_coop_guests();
    return own < 32 ? own : 32; /* (the messages are for 32 cars: hal/coop_net.cpp) */
}

/* A championship (func_00118EF0): its information, with a driver slot a car (0x188 apart: the car's set-up at +0x180,
   its points at +0x2F8, its grid place at +0x2FC). seats: the last slots are the other players' */
static char *series;
static int seats, later;
extern void gt4_coop_series_goes(int on); /* host: from now on it goes on without those who leave */
void gt4_coop_series(char *info) {
    series = info;
    if (!info) seats = 0, gt4_coop_series_goes(0);
}
void gt4_coop_series_runs(void) { if (!seats) seats = gt4_coop_guests(); gt4_coop_series_goes(1); }
int gt4_coop_series_seat(void *info) { return info == series ? seats : 0; } /* how many */
/* driver slot i is another player's who is still in it */
int gt4_coop_series_slot(void *info, int i) {
    const int n = info ? I32(info, 0x118) : 0, own = gt4_coop_own_id(n);
    return info && info == series && i < n && i >= n - seats && gt4_coop_player_in(i == own ? 0 : i);
}
int gt4_coop_series_friend(void *info) { /* any is */
    int i;
    for (i = info && info == series ? I32(info, 0x118) - seats : 0; seats && info == series && i < I32(info, 0x118); i++)
        if (gt4_coop_series_slot(info, i)) return 1;
    return 0;
}
#define SLOT(i) (series + 0x180 + (i) * 0x188)
#define POINTS(i) (series ? I32(SLOT(i), 0x178) : 0)
static void slot_put(int i, char *car, int points) {
    if (!series) return;
    if (i) func_004452F8(SLOT(i), car + 0x20);
    I32(SLOT(i), 0x178) = points;
    I32(SLOT(i), 0x17C) = I32(car, 0x3444);
}

void gt4_coop_event_field(char *course) {
    int *list = *(int **)(course + 0x60);
    char **car = (char **)list[2];
    const int n = list[0], role = gt4_coop_race_role(), guests = role ? gt4_coop_guests() : 0, own = role ? gt4_coop_own_id(n) : 0;
    int i, count, laps, start, kind;
    char spec[0x178];
    gt4_coop_cars_set(role ? n : 0);
    if (!role) return;
    /* +0x198, where a car's input comes from: 0x100 this copy's wheel and pad, 0 nobody here. Only car[0] has 0x100, as in
       GT4's own network race (RaceNetBattleInformation__virtual_12): another car with it gives the wheel its forces too. */
    for (i = n - guests; n - guests > 1 && i < n && !later; i++) { /* (the added cars are some car, whatever comes) */
        func_004452F8(car[i] + 0x20, car[1] + 0x20);
        I32(car[i], 0x198) = 0;
    }
    if (role == 2) {
        if (!guest_count) return; /* nothing came: this race is its own */
        gt4_coop_entry_put(-1, n, I32(course, 0), I32(car[0], 0x3444), 0, 0, car[0] + 0x20);
        I32(course, 0) = guest_laps;
        for (i = 0; i < n; i++) {
            const int at = i == 0 ? own : i == own ? 0 : i;
            char *c = car[at];
            if (!take_entry(i, &count, &laps, &start, &kind, spec)) return;
            I32(c, 0x3444) = start;
            if (c != car[0]) { /* (its own car as it is) */
                func_004452F8(c + 0x20, spec);
                I32(c, 0x198) = 0;
            }
            slot_put(at, c, came);
        }
    } else {
        for (i = 0; i < n; i++) {
            const int guest = i - (n - guests) + 1; /* (the first is 1) */
            if (i && guest > 0 && take_entry(-guest, &count, &laps, &start, &kind, spec)) {
                func_004452F8(car[i] + 0x20, spec);
                I32(car[i], 0x198) = 0;
                slot_put(i, car[i], POINTS(i));
            }
            gt4_coop_entry_put(i, n, I32(course, 0), I32(car[i], 0x3444), 0, POINTS(i), car[i] + 0x20);
        }
    }
    func_003C0700(course);
    for (i = 0; i < n; i++) gt4_dbg("co-op: car %d starts %d", i, I32(car[i], 0x3444));
}

/* a championship's next round: the same cars, the grid and the points anew */
void gt4_coop_event_again(char *course) {
    int i, k, start, kind;
    char spec[0x178];
    if (gt4_coop_race_role() == 2 && !take_entry(0, &guest_count, &guest_laps, &start, &kind, spec)) guest_count = 0;
    if (gt4_coop_race_role() == 1) { /* GT4 grids the rivals by power and the player last: the other players next to him */
        int *list = *(int **)(course + 0x60), n = list[0];
        char **car = (char **)list[2];
        for (k = n - gt4_coop_guests(); k > 0 && k < n && I32(car[0], 0x3444) == n - 1; k++) {
            const int at = I32(car[k], 0x3444);
            for (i = 1; i < n; i++)
                if (I32(car[i], 0x3444) > at) I32(car[i], 0x3444)--;
            I32(car[k], 0x3444) = n - 2;
        }
        for (i = 0; series && i < n; i++) I32(SLOT(i), 0x17C) = I32(car[i], 0x3444);
        if (series && gt4_envflag("GT4_COOP_POINTS")) I32(SLOT(0), 0x178) = 50; /* a test: the starter leads */
    }
    later = 1;
    gt4_coop_event_field(course);
    later = 0;
    for (i = 0; series && i < I32(series, 0x118); i++) gt4_dbg("co-op: driver %d has %d points", i, POINTS(i));
}

extern void gt4_coop_weigh(int on);
extern void gt4_coop_cannot(const char *why);
extern const char *gt4_coop_event_known(const char *label, const char *course, int rounds); /* coop_rules.c */
/* The invitation's event in words, as the GT Mode script has it: by its label without the race's number */
static void event_words(char *project) {
    static char last[40], last_course[40];
    char race[40], course[40], both[96];
    const char *words, *track;
    int n;
    if (!gt4_coop_invited(race, course, sizeof race) || (same(race, last) && same(course, last_course))) return;
    if (!same(race, "practice")) {
        const char *no;
        gt4_coop_weigh(1);
        no = gt4_coop_event_known(race, course, rounds_of(race));
        gt4_coop_weigh(0);
        if (no) { gt4_coop_cannot(no); return; }
    }
    for (n = 0; race[n]; n++) last[n] = race[n];
    last[n] = 0;
    for (n = 0; course[n]; n++) last_course[n] = course[n];
    last_course[n] = 0;
    if (*course) {
        words = same(race, "family") ? "Family Car Cup" : same(race, "practice") ? "Track Meet" : 0; /* (its name is not in the menu's own words) */
        track = cm_words(project + 0xB0, "CourseNameCaption", course);
        snprintf(both, sizeof both, "%s, %s", words ? words : race, track ? track : course);
        gt4_coop_event_name(last, both);
        return;
    }
    for (n = 0; race[n]; n++) {}
    if (n < 6) return;
    race[n - 5] = 0;
    words = cm_words(project + 0xB0, "EventName", race);
    if (words) gt4_coop_event_name(last, words);
}

/* An event's page is about to show: its races go along with the invitation, as this game has them (Z-tune's random tracks
   and own events, mods' events and patches make them differ from one game to another) */
extern void gt4_coop_event_row(int i, unsigned key, const void *row, const unsigned *pool);
extern int cm_row(void *db, int key, int table, void *to) __asm__("_SPEC_DATABASE__DatabaseStorage__getRow_2");
extern int gt4_modevent_pool(unsigned key, void *to);
void gt4_coop_event_rows(const char *label) {
    static unsigned pool[2 + 256 * 4];
    char row[0x200] __attribute__((aligned(16))), round[40];
    int i, k, len = 0, sent = 0;
    const int n = rounds_of(label);
    if (same(label, "practice")) return;
    while (label[len] && len < 39) round[len] = label[len], len++;
    round[len] = 0;
    for (i = 0; i <= n; i++) {
        long long id;
        int size;
        if (n) round[len - 2] = (char)('0' + i / 10), round[len - 1] = (char)('0' + i % 10);
        id = cm_row_id(D_006235A8, round, 35);
        if (id == -1) continue;
        for (k = 0; k < (int)sizeof row; k++) row[k] = 0;
        if (!cm_row(D_006235A8, (int)id, 35, row)) continue;
        size = gt4_modevent_pool((unsigned)id, 0);
        pool[0] = 0;
        if (size > 0 && size <= (int)sizeof pool) gt4_modevent_pool((unsigned)id, pool);
        gt4_coop_event_row(sent++, (unsigned)id, row, pool);
    }
}

/* each frame, with the window the pointer lives on (input_natives.c) */
void gt4_coop_menu(void *win) {
    static int frame, tested;
    const float *b;
    const char *name;
    char *page, *content = map, *f;
    float x, y, w, h, fx, fy;
    int gtmode;
    char what[200];
    int where = 1; /* 0 no pointer to show, 1 a part of the picture, 2 a part of the map */

    if (!tested) {
        tested = 1;
        if (gt4_envflag("GT4_PART_TEST")) gt4_part_test(); /* part_test.c */
    }
    map = 0;
    event_poll(); /* (without co-op as well: the world map has the lobby) */
    page = cm_page(win);
    name = page && I32(page, 0x10) ? cm_sym_name(I32(page, 0x10)) : 0;
    /* (other projects have pages of the same names: the title's is a TopRoot as well) */
    f = name ? cm_project(page) : 0;
    gtmode = f && same(cm_module_name(f), "GTmodeProject");
    if (name && (same(name, "RaceEventRoot") || same(name, "PracticeRoot") || same(name, "ChampionshipRoot")) && !held && !ending && hud && !hud[0x120] && gt4_coop_event_gone()) { /* the starter left */
        hud[0] = 2;
        ending = 1;
    }
    if (gtmode && tested == 1) {
        tested = 2;
        if (gt4_envflag("GT4_PART_HURT") && D_00622F4C) gt4_part_hurt(D_00622F4C + 0xBC30 + 0x7D08); /* (the car in use) */
    }
    if (gtmode) event_words(f);
    gt4_coop_lobby_frame(win, page, cm_bounds(win));
    if (gtmode && same(name, "TopRoot") && gt4_coop_test_event(what, sizeof what)) test_event(what);
    if (!name) name = "";
    else if (!gtmode && !same(name, "RaceEventRoot") && !same(name, "PracticeRoot") && !same(name, "ChampionshipRoot") && !same(name, "PrizeRoot") && !same(name, "AfterRoot")) {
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
    gt4_coop_place(name, x, y, pointers_meet(name) ? where : 0);

    if (gtmode && frame++ % 60 == 0 && gt4_coop_role() == 1 && D_00622F4C)
        gt4_coop_own_week(cm_elapsed_week(D_00622F4C + 0x568) % 100);
}

/* The dealers' week. The menu script asks MCalendar.getElapsedWeek(100), shows that week's list and names the
   week with every sold mark it reads or sets. The save keeps the marks of one week and forgets them when
   another is named (func_0043B608), so a week that is not the save's own has a record of its own here, gone
   when the game closes. */
static int own_week = -1, other_week = -1;
static int other[10]; /* as the save's: +4 the marks, +0x24 the week */

/* what this copy's own lots are drawn by (used_lots.c): its week, or the one shown in its place */
int gt4_coop_lot_week(int own) { return other_week >= 0 ? other_week : own; }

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
