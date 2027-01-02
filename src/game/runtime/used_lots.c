/* Z-tune's random used car lots (src/hal/used_lots.cpp, docs/USED-CARS.md): the true week, and what the lot's makeUsed
 * did to each car it showed (src/game/override/gamedata/unit_0013B5F8/MCarGarage__makeUsed.cpp), for the car's price
 * (func_00441128, which getUsedPrice gives the list and the purchase) and for its tag in the list. */
#include "../include/cheats.h"
#include "../include/vspec.h"

typedef int s32;
typedef unsigned int u32;
typedef long long s64;
typedef unsigned long long u64;

s32 func_0042F530(void *calendar);                   /* weeks since the first day */
s64 func_00443E00(void *database, const char *label, s32 table);
void *func_00441248(void *car);                      /* the car's setup */
s64 func_004454C0(void *setup);                      /* its row's id */
const char *func_004726B8(char *units);              /* the options' power unit's name */
void func_00145FE8(void *spec, const char *format, char *to, s32 power);  /* a power as getCatPs and getCurrentPs write it: with the list's rpm */
void func_00146198(void *spec, const char *format, char *to, s32 torque); /* and a torque, in hundredths */
extern char PDISTD__UNIT_MANAGER[];
extern char g_ul_database[] __asm__("_D_006235A8");
extern char *g_ul_game __asm__("_D_00622F4C");

extern int gt4_coop_lot_week(int own); /* coop_menu.c */
int gt4_used_week(void)
{
    gt4_debug_game_tick(); /* (the debug panel's next week first) */
    return g_ul_game ? gt4_coop_lot_week(func_0042F530(g_ul_game + 0x568)) : -1;
}

/* The debug panel (src/hal/debug_panel.cpp), on the game's thread whenever a page reads the credits (func_0043AF68) or a
 * lot its week: credits through the game's own add (as prize money is), days through its own empty day (as func_00110800
 * passes one), so the diary keeps a record for each. */
s32 func_0042F4F0(void *calendar);                   /* days since the first day */
void func_0042F198(char *calendar);                  /* an empty day */
void func_0043AFB0(char *profile, s64 amount);       /* adds to the credits */
s64 func_004359E0(char *credits);

void gt4_debug_game_tick(void)
{
    s32 add, days;
    s64 credits;
    if (!g_ul_game)
        return;
    credits = func_004359E0(g_ul_game + 0x348 + 0xB8E8);
    add = gt4_debug_take(0);
    if (add > 0) {
        if (credits + add > 99999999)
            add = (s32)(99999999 - credits);
        if (add > 0)
            func_0043AFB0(g_ul_game + 0x348, add);
    }
    for (days = gt4_debug_take(1); days > 0 && days <= 366; days--)
        func_0042F198(g_ul_game + 0x568);
    gt4_debug_status((s32)func_004359E0(g_ul_game + 0x348 + 0xB8E8), func_0042F4F0(g_ul_game + 0x568));
}

const char *gt4_debug_text(const char *what)
{
    if (!what)
        return "";
    if (what[0] == 'n' && what[1] == 'o' && what[2] == 't' && what[3] == 'e' && what[4] == '|')
    {
        gt4_debug_note_host(what + 5);
        return "";
    }
    if (what[0] == 'g' && what[1] == 'a' && what[2] == 'r' && what[3] == 'a' && what[4] == 'g' && what[5] == 'e' && what[6] == '|')
    {
        gt4_garage_report_host(what + 7);
        return "";
    }
    if (what[0] == 'p' && what[1] == 'r' && what[2] == 'i' && what[3] == 'z' && what[4] == 'e' && what[5] == '|')
    {
        s64 add = 0;
        const char *p = what + 6;
        while (*p >= '0' && *p <= '9')
            add = add * 10 + (*p++ - '0');
        if (g_ul_game && add > 0)
        {
            *(s64 *)(g_ul_game + 0x390) += add;
            gt4_debug_status((s32)func_004359E0(g_ul_game + 0x348 + 0xB8E8), func_0042F4F0(g_ul_game + 0x568));
        }
        return "";
    }
    return "";
}

/* The lot's cars: a car is known by where it is, its row and its mileage, so that another car made in its place later is not
 * taken for it. The lot makes a car and then writes its name, so the newest is the one a tag is asked for. */
enum { kParts = 20 };
typedef struct
{
    void *car;
    s64 id;
    u32 odometer;
    s32 add, permille, tuned;
    s64 parts[kParts];
    s32 kinds[kParts]; /* kind << 8 | grade */
    float ps0, ps1;    /* power before and after the parts, worn as the car is (PS) */
    s32 cat;           /* the list's power (the catalogue's, in the options' unit) */
    float tq0, tq1;    /* the same of its torque; the list's is in hundredths */
    s32 cat_tq;
    s32 kg0, kg1;      /* weight before and after */
    s32 logged;        /* its price is in the log */
} UsedNote;
enum { kNotes = 256 }; /* (Rygar Edition's page makes all three lots' cars at once: 80 each at the most) */
static UsedNote g_notes[kNotes];
static s32 g_next, g_newest = -1;
static const void *g_priced; /* the note of the car whose price was asked last: the car page asks before its description */

static s64 used_id(void *car) { return func_004454C0(func_00441248(car)); }
static u32 used_odometer(void *car) { return *(u32 *)((char *)car + 0x4A0); }

void gt4_used_note(void *car, int add, int permille, int count, const long long *parts, const int *kinds, float ps0, float ps1, int cat, float tq0, float tq1, int cat_tq, int kg0, int kg1)
{
    UsedNote *n = &g_notes[g_next];
    s32 i;
    n->car = car;
    n->id = used_id(car);
    n->odometer = used_odometer(car);
    n->add = add;
    n->permille = permille;
    n->tuned = count < kParts ? count : kParts;
    n->ps0 = ps0, n->ps1 = ps1, n->cat = cat, n->tq0 = tq0, n->tq1 = tq1, n->cat_tq = cat_tq, n->kg0 = kg0, n->kg1 = kg1;
    n->logged = 0;
    for (i = 0; i < n->tuned; i++)
    {
        n->parts[i] = parts[i];
        n->kinds[i] = kinds[i];
    }
    g_newest = g_next;
    g_next = (g_next + 1) % kNotes;
}

/* By model and odometer, not by address: the buy page and the dialog copy the lot's car (MCarGarage(gcar)), and a lot's
 * odometers come out of a 32-bit draw, so two cars of one model with one reading do not happen. Newest note first. */
static UsedNote *used_find(void *car)
{
    s32 k;
    if (!car)
        return 0;
    for (k = 0; k < kNotes; k++)
    {
        UsedNote *n = &g_notes[(g_newest - k + 2 * kNotes) % kNotes];
        if (n->car && n->id == used_id(car) && n->odometer == used_odometer(car))
            return n;
    }
    return 0;
}

/* A tuned car's premium, by what the parts do for this car rather than what they cost at a shop (where a big turbo on a
 * cheap car cost more than the car): half its power gain in percent plus 3 % a part, of the car's own price, at most
 * 90 % (a fully built car near double); and never more than a fifth of the parts' shop price (n->add), so a tuned car is always cheaper than buying the
 * parts. */
static s64 used_premium(UsedNote *n, s64 price, s32 *pm_out)
{
    s32 gain = 0, pm;
    s64 premium;
    if (n->tuned <= 0)
        return 0;
    if (n->ps0 > 0.0f && n->ps1 > n->ps0)
        gain = (s32)((n->ps1 / n->ps0 - 1.0f) * 1000.0f); /* per mille */
    pm = gain / 2 + 30 * n->tuned;
    if (pm > 900)
        pm = 900;
    premium = price * pm / 1000;
    if (premium > n->add)
        premium = n->add;
    *pm_out = gain;
    return premium;
}

/* A lot's car past 100,000 km, in thousandths of its price new: 300 there, down to 200 from 200,000 km. GT4's table gives 350 up to
 * 100,000 km and then 100 at once, for cars its own lots never have (theirs stop short of it): a car in seven, those with a hard
 * life, went for a tenth of its price, and its parts, priced on that, for next to nothing. What you sell goes by GT4's table still. */
static s32 used_far(u32 odometer)
{
    const u32 km = odometer / 1000000u; /* thousands of km */
    return km >= 200 ? 200 : 300 - (s32)(km - 100);
}

int gt4_used_price(void *car, int price)
{
    s32 i;
    s64 p;
    if (!car || price <= 0)
        return price;
    for (i = 0; i < kNotes; i++)
        if (&g_notes[i] == used_find(car))
        {
            g_priced = &g_notes[i];
            s32 gain = 0;
            if (g_notes[i].odometer >= 100000000u)
                price = (s32)((s64)price * used_far(g_notes[i].odometer) / 100); /* (GT4's is 100 thousandths) */
            const s64 base = (s64)price * (1000 + g_notes[i].permille) / 1000;
            const s64 premium = used_premium(&g_notes[i], base, &gain);
            p = base + premium;
            if (g_notes[i].tuned > 0 && !g_notes[i].logged)
            {
                g_notes[i].logged = 1;
                gt4_used_priced((s32)base, (s32)premium, g_notes[i].add, gain, g_notes[i].tuned);
            }
            p = (p + 50) / 100 * 100; /* GT4's used prices are in hundreds */
            return p < 100 ? 100 : p > 0x7FFFFFFF ? 0x7FFFFFFF : (int)p;
        }
    return price;
}

/* for a script: "1" if the newest car is Rare (rare) or Tuned, "" if not; the list's rows show badges by these */
const char *gt4_used_badge(const char *label, int rare)
{
    const UsedNote *n = g_newest >= 0 ? &g_notes[g_newest] : 0;
    if (!label || !gt4_used_salt())
        return "";
    if (rare)
        return gt4_used_rare(label) ? "1" : "";
    return n && n->tuned && func_00443E00(g_ul_database, label, 0) == n->id ? "1" : "";
}

/* the list's number with the parts' gain on it: what a tuned car is sold with */
static s32 used_tuned(s32 cat, float was, float now) { return was > 0 ? (s32)(cat * now / was + 0.5f) : cat; }

/* for a script: the newest car's power or torque as sold, in the lots' own words ("268HP/7800rpm"); "" if it has no parts */
const char *gt4_used_spec(const char *label, int torque)
{
    static struct { char pad[0x14]; s32 car; } spec; /* what the two writers read of an MCarGarage's own */
    static char text[0x80];
    const UsedNote *n = g_newest >= 0 ? &g_notes[g_newest] : 0;
    if (!*gt4_used_badge(label, 0))
        return "";
    spec.car = (s32)n->car;
    if (torque)
        func_00146198(&spec, "%.2t%s/%s%s", text, used_tuned(n->cat_tq, n->tq0, n->tq1));
    else
        func_00145FE8(&spec, "%d%s/%s%s", text, used_tuned(n->cat, n->ps0, n->ps1));
    return text;
}

const char *gt4_used_parts(const char *label)
{
    const UsedNote *n = (const UsedNote *)g_priced;
    if (!label || label[0] != 'u' || label[1] != 's' || label[2] != 'e' || label[3] != 'd' || label[4] != ':')
        return gt4_used_parts_text(0, 0, 0, 0, 0, 0, 0);
    if (!n || n->tuned <= 0 || !gt4_used_salt() || func_00443E00(g_ul_database, label + 5, 0) != n->id)
        return gt4_used_parts_text(0, 0, 0, 0, 0, 0, 0);
    /* the list's power, and that with the parts' gain on it */
    return gt4_used_parts_text(n->kinds, n->tuned, func_004726B8(PDISTD__UNIT_MANAGER), n->cat,
                               used_tuned(n->cat, n->ps0, n->ps1), n->kg0, n->kg1);
}

/* Bought: the garage keeps the car as a record (model, paint, mileage) and builds it again from that when you first get in
 * (func_00435568), so the parts it came with wait on the card (usedcars.ini, hal/used_lots.cpp) for that build. Once
 * built, the car is kept whole like one tuned at a shop. */
void gt4_used_bought(void *garage, int idx, void *car)
{
    const UsedNote *n = used_find(car);
    static u32 words[2 + 2 * kParts]; /* handed to the host: not on the stack, which may lie above 4 GB */
    s32 i;
    (void)garage;
    if (idx < 0 || !n || n->tuned <= 0)
        return;
    words[0] = (u32)n->id;
    words[1] = (u32)((u64)n->id >> 32);
    for (i = 0; i < n->tuned; i++)
    {
        words[2 + 2 * i] = (u32)n->parts[i];
        words[3 + 2 * i] = (u32)((u64)n->parts[i] >> 32);
    }
    gt4_used_keep(idx, words, 2 + 2 * n->tuned);
}

void func_004401C0(void *car, void *buffer);           /* MCarGarage::setupPartsBuffer */
void func_00440B50(void *car, s64 part, void *buffer); /* the part fitted (MCarGarage::setParts) */
void func_0043FA10(void *car);                         /* what is fitted is the car's own */
void func_00434FD0(void *record, void *car);           /* the record's power and the like, from the car */

void gt4_used_fit(void *garage, int idx, long long id, void *car)
{
    static u32 words[2 * kParts];
    static s64 buffer[0x100]; /* the setup a part's settings start from (the shop's is shorter); not on the stack, which may lie above 4 GB */
    s32 k, n;
    n = gt4_used_take(idx, (u32)id, (u32)((u64)id >> 32), words, 2 * kParts);
    if (n < 2)
        return;
    for (k = 0; k < 0x100; k++)
        buffer[k] = 0;
    func_004401C0(car, buffer);
    for (k = 0; k + 1 < n; k += 2)
        func_00440B50(car, (s64)((u64)words[k] | (u64)words[k + 1] << 32), buffer);
    func_0043FA10(car);
    func_00434FD0((char *)garage + (idx << 5) + 8, car);
}

/* Z-tune's Auction (src/hal/auction.cpp): what the parts of the car its page has just made add to its value (as a used
 * lot's tuned car is priced, on the car's price new), and the credits you have */
int gt4_auction_premium(const char *label, int retail)
{
    UsedNote *n = g_newest >= 0 ? &g_notes[g_newest] : 0;
    s32 gain = 0;
    if (!label || !n || n->tuned <= 0 || retail <= 0 || func_00443E00(g_ul_database, label, 0) != n->id)
        return 0;
    return (int)used_premium(n, retail, &gain);
}

/* the day a garage car came in, as its record keeps it (func_00435148: days since the game's first); idx < 0: the car you
 * are in; -1 if there is none. The scripts' getDate is 0 for the car you are in */
int gt4_garage_day(int idx)
{
    const char *garage = g_ul_game ? g_ul_game + 0x348 + 0xB8E8 : 0;
    if (garage && idx < 0)
        idx = *(const s32 *)(garage + 0x81C8);
    if (!garage || idx < 0 || idx >= 1000 || !(*(const u32 *)(garage + 8 + idx * 0x20 + 8) & 1))
        return -1;
    return (int)(*(const u32 *)(garage + 8 + idx * 0x20 + 0x10) & 0xFFFFFF);
}

int gt4_credits_now(void)
{
    int credits = g_ul_game ? (int)func_004359E0(g_ul_game + 0x348 + 0xB8E8) : 0;
    if (g_ul_game && credits < GT4_CHEAT_CREDITS && gt4_cheat_money_host()) /* as the pages read them (func_0043AF68) */
        credits = GT4_CHEAT_CREDITS;
    return credits;
}
