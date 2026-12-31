/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
/* For every car of the list whose CarEquipments variation order is still -1 (unset), fills a table of weighted records with 0040A6F0 and picks
 * one: the first record whose weight is above a random draw (func_00578598 on the generator rng, a float, inferred from its use as a threshold),
 * or the last candidate if none is, then applies that record's value to the car with 00445880. So it is a weighted random choice of a
 * variation for cars that have none yet (reading "variation" as appearance is inferred from the getter name); the record layout (count,
 * value, weight) is read from the indexing. */
struct Rec { int a; int b; float w; int pad[3]; };
struct Ent { int f0; char data[0x300]; };
struct List { int count; int p4; int *arr; };
struct Self { char p[0x60]; List *list; };
extern "C" void func_0040A6F0(Self *, void *) throw();
extern "C" int func_00445880(void *, int);
extern "C" int SPEC_DATABASE__CarEquipments__getVariationOrder(void *);
extern "C" float func_00578598(int);
extern char D_006235A8[];
extern "C" int SPEC_DATABASE__DatabaseStorage__IsExistID(void *, long long);
extern "C" void func_00440B50(void *, long long, int);
extern "C" void gt4_dbg(const char *, ...);
extern "C" int gt4_dash_kit_part(void); /* port: a test's (src/host/cockpit_dash.cpp GT4_KIT_PART) */

/* GT4 port: grid > 6 cars. func_0040A6F0 works out every car's weights, each colour of each car against every colour of every other,
   and the loop below asks it again for each car and reads that car's alone: the time a race takes to load went up with the cube of its
   cars (17 s for 128). This is the same sum for the one car. (GT4's own six keep func_0040A6F0: a row it has done is sorted, so
   the next rows add in another order, which can round differently.) */
struct Colour { int id; float weight, rgb[3], len; };
struct Row { int n; Colour e[32]; };
extern "C" int func_00445828(void *);
extern "C" void func_0040A428(Colour *, void *, int) throw();
extern "C" void func_0040A5A0(Row *, int, int) throw();
extern "C" float func_0040A338(Colour *, Colour *) throw();
static void weights_of(Self *self, Ent *tables, int car) {
    const int n = self->list->count;
    Row *rows = (Row *)((char *)tables + 4);
    for (int i = 0; i < n; i++) {
        Row *l = (Row *)((char *)rows + i * sizeof(Ent));
        void *equipment = (char *)self->list->arr[i] + 0x20;
        const int order = SPEC_DATABASE__CarEquipments__getVariationOrder(equipment);
        if (order == -1) {
            float w = 1.0f, total = 0.0f;
            l->n = func_00445828(equipment);
            for (int j = 0; j < l->n; j++) {
                func_0040A428(&l->e[j], equipment, j);
                l->e[j].weight = w;
                total += w;
                w *= 0.984375f;
            }
            for (int j = 0; j < l->n; j++) l->e[j].weight /= total;
        } else {
            l->n = 1;
            func_0040A428(&l->e[0], equipment, order);
            l->e[0].weight = 1.0f;
        }
    }
    Row *mine = (Row *)((char *)rows + car * sizeof(Ent));
    float total = 0.0f;
    for (int j = 0; j < mine->n; j++) {
        float sum = 1.0f;
        for (int k = 0; k < n; k++) {
            Row *other = (Row *)((char *)rows + k * sizeof(Ent));
            for (int t = 0; t < other->n; t++) {
                if (k == car && t == j) continue;
                float f = func_0040A338(&mine->e[j], &other->e[t]);
                if (other->n == 1) {
                    for (int h = 0; h < 6; h++) f *= f;
                    f *= 10000.0f;
                }
                sum += f;
            }
        }
        mine->e[j].weight *= 1.0f / sum;
        total += mine->e[j].weight;
    }
    func_0040A5A0(mine, 0, 0);
    for (int j = 0; j < mine->n; j++) mine->e[j].weight /= total;
}

extern "C" void func_0040AA48(Self *self, int rng) {
    /* GT4 port: grid > 6 cars: func_0040A6F0 fills one table per car (0x304 bytes each); room for the
       grid's cars off the stack (the race set-up runs on the one game thread) */
    static Ent tables[GT4_GRID_MAX + 1]; /* (a table of 32 colours in the last row ends 4 bytes past it) */
    int entryCount = self->list->count;
    int entryIndex;
    if (gt4_dash_kit_part() && entryCount > 0) { /* port: that part on the first car, as the tuning shop puts it on (three such lists, the one in use at +0x490) */
        static char shop[0x600], rows[0x800];
        const long long part = (long long)(gt4_dash_kit_part() >> 16) << 32 | (gt4_dash_kit_part() & 0xFFFF);
        char *car = (char *)self->list->arr[0] + 0x20;
        if (SPEC_DATABASE__DatabaseStorage__IsExistID(D_006235A8, part)) {
            __builtin_memcpy(shop + 8, car, 0x178);
            *(int *)(shop + 0x490) = 0;
            func_00440B50(shop, part, (int)(long)rows);
            __builtin_memcpy(car, shop + 8, 0x178);
        } else
            gt4_dbg("boost: no such part %x", gt4_dash_kit_part());
    }
    for (entryIndex = 0; entryIndex < entryCount; entryIndex++) {
        char *carEquipment = (char *)self->list->arr[entryIndex] + 0x20;
        if (SPEC_DATABASE__CarEquipments__getVariationOrder(carEquipment) == -1) {
            if (entryCount > GT4_GRID_GAME) weights_of(self, tables, entryIndex);
            else func_0040A6F0(self, tables);
            Rec *weightedRecords = (Rec *)tables[entryIndex].data;
            int candidateCount = weightedRecords[0].a - 1;
            int choice = 0;
            while (choice < candidateCount) {
                if (func_00578598(rng) < weightedRecords[choice].w) break;
                choice++;
            }
            Rec *selected = weightedRecords + choice;
            func_00445880(carEquipment, selected->b);
        }
    }
}
