/* Car damage (capture stage): what hit each car, where, how hard. Write-only from the physics' point of
   view: nothing in the physics reads this, so with damage off (the default) the race is bit-identical.
   Off unless GT4_DAMAGE=1 (src/hal/game.cpp gt4_damage_host). GT4_DAMAGE_LOG=1 logs each committed hit. */
#ifndef GT4_DAMAGE_H
#define GT4_DAMAGE_H
#include "grid_ext.h"

#define GT4_DMG_ZONES 16 /* the game's own collision sectors: 0-7 an octagon corner, 8-15 an edge (func_00350530) */
#define GT4_DMG_DENTS 32
#define GT4_DMG_SCUFFS 48
/* what the damage does to driving (gt4_damage_fx), multipliers except FX_STEER (radians) */
enum { FX_ENG, FX_DRAG, FX_DFF, FX_DFR, FX_RR, FX_GRIP0, FX_BRK0 = FX_GRIP0 + 4, FX_STEER = FX_BRK0 + 4, FX_N };

typedef struct {
    float x, y;    /* contact point in the car's collision frame (the game's p+0x414 convention) */
    float px, py;  /* the direction the hit pushed the car, same frame, unit length (0,0: unknown) */
    float amount;  /* summed impact, same unit as the game's own (|impulse| / 15000) */
    int zone;
} gt4_dent;

typedef struct {
    float x, y; /* paint scuff, car frame */
    float s;    /* how scuffed, 0..2 */
} gt4_scuff;

typedef struct {
    float zone[GT4_DMG_ZONES]; /* crush so far, 0..1 */
    float pend[GT4_DMG_ZONES]; /* this frame's hits, folded in by gt4_damage_commit */
    gt4_dent pending[8];       /* this frame's contact points */
    int npending;
    gt4_dent dents[GT4_DMG_DENTS];
    int ndents;
    gt4_scuff scuffs[GT4_DMG_SCUFFS];
    int nscuffs;
    float fx[FX_N];
    int fxOn;
    float fxAmount, fxX, fxY, fxPx, fxPy; /* the frame's strongest hit, for sparks / shake (gt4_damage_emit_fx) */
    int fxNew;
    int hits;
} gt4_damage_car;

#ifdef __cplusplus
extern "C" {
#endif
int gt4_damage_on(void);
void gt4_damage_reset(void);
/* car i was hit in `zone` with `amount`; (cx,cy) is the contact in the car's collision frame, (px,py) the push direction in it */
void gt4_damage_hit(int car, int zone, float amount, float cx, float cy, float px, float py);
/* a wall hit: the contact (cx,cy) is the item's contact entity (item+0x238+idx*0x2C, idx at +0x42C); the push is the car's
   velocity change (dvx,dvy) in world axes, turned into the car frame the way func_0045F340 does
   (la = [s*x + c*y, -c*x + s*y]); invMass is item+0 */
/* returns the factor the car's velocity should be scaled by (1.0 unless GT4_DAMAGE_PHYSICS=1) */
float gt4_damage_wall(int car, float cx, float cy, float sinH, float cosH, float dvx, float dvy, float invMass);
/* car i rubs against another (`other`) or a wall (-1), however lightly: the contact and the push as in gt4_damage_hit, and how fast it
   slides over it (metres a second, the car's frame). It leaves scratches along the car (src/host/scratches.h); nothing here is read back */
void gt4_damage_slide(int car, int other, float amount, float cx, float cy, float px, float py, float vx, float vy);
/* GT4_DAMAGE_PHYSICS=1: crushed panels absorb energy (less rebound). Off by default: the race stays bit-identical */
int gt4_damage_physics(void);
/* GT4_DAMAGE_FRICTION (percent, default 100): car-vs-car contact friction scale (GT4_DAMAGE_PHYSICS=1) */
float gt4_damage_friction(void);
void gt4_damage_note_restitution(float stock, float used, float crush);
float gt4_damage_crush(int car);
/* pit repair: every call heals `fraction` (0..1) of the car's damage (dents, scuffs, crush, handling) and has the model rebuilt */
void gt4_damage_repair(int car, float fraction);
/* the car's speed (world units/s) as of the last frame the damage code saw it; detached parts leave at this speed */
float gt4_damage_speed(int car);
/* the car's world state as of the last frame: o[0..1] position, o[2] heading, o[3..4] velocity */
void gt4_damage_car_state(int car, float *o);
/* GT4_DAMAGE_DUMP=1: one line per item per race with the pointers and extents the car mapping is worked out from */
int gt4_damage_dumping(void);
void gt4_damage_dump_item(int i, unsigned item, unsigned car450, unsigned b8a8, float fx, float fz, float fy, float x, float y, float z, float ang);
/* once per frame, after the last physics tick: fold the frame's hits into the cars' state */
void gt4_damage_commit(int cars);
/* the item the resolver (func_0045BB60) is resolving a car-vs-car contact for; -1 outside one */
void gt4_damage_set_sel(int car);
/* GT4_DAMAGE_PHYSICS: the damage acts on driving (multipliers; null when none), and a hit gives the car a hop and a pitch/roll kick */
const float *gt4_damage_fx(int car);
float gt4_damage_steer_bias(int car);
void gt4_damage_lift(char *item, float amount, float cx, float cy);
float gt4_damage_wall_amount(void); /* the amount of the last gt4_damage_wall hit */
/* sparks, camera shake and rumble for the frame's strongest hit on this car (the item gives its position) */
void gt4_damage_set_particles(void *mgr);
void gt4_damage_emit_fx(int car, char *item);
int gt4_damage_sel(void);
const gt4_damage_car *gt4_damage_get(int car);
/* model side (runtime/damage_model.c) */
void gt4_dmg_model_reset(void);
void gt4_dmg_car_model(unsigned self);
void gt4_dmg_tick(void);
#ifdef __cplusplus
}
#endif
#endif
