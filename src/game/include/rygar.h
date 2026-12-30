/* Rygar Edition for the game's code (src/hal/rygar, docs/RYGAR-EDITION-PLAN.md). Everything here does nothing unless
 * gt4.ini rygar (or GT4_RYGAR) turns the mod on. */
#ifndef GT4_RYGAR_H
#define GT4_RYGAR_H
#include "rygar_rules.h"
#include "rygar_weather.h"
#ifdef __cplusplus
extern "C" {
#endif
void gt4_rygar_rules(const char *race, Gt4RygarRules *to);
int gt4_rygar_feature(const char *key);
void gt4_rygar_championship(int on, const char *race); /* a championship begins (1), goes on from a save (2) or is left (0): its rules stay as they were when it began */
/* credits for a finishing place (0 first) and a championship's bonus, from the race's row */
int gt4_rygar_prize(const char *race, int credits, unsigned place);
int gt4_rygar_bonus(const char *race, int credits);
/* a byte a triangle of a course's collision mesh: it may be driven on; 0: no map of it, *triangles its size */
const unsigned char *gt4_rygar_road(const void *runway, int *triangles);
void gt4_rygar_log(const char *what, const char *reason, float number, float limit);

/* src/game/runtime/rygar_race.c: the race */
void gt4_rygar_race_begin(void *conductor);  /* set up, its cars on the grid (also a replay's) */
void gt4_rygar_frame(void *conductor);       /* once a game frame, after the physics */
int gt4_rygar_fresh(void *conductor);        /* the race uses no tyres and no fuel */
int gt4_rygar_start(void *conductor);        /* GT4_START_* the cup asks for */
int gt4_rygar_start_of(const char *race);    /* a race of the table, before it is set up: GT4_START_* as it will be; 0: no such race */
void gt4_rygar_start_chosen(void *conductor, int rolls); /* once the start is chosen, before the cars are put on the grid */
int gt4_rygar_crash(void *car, int kind);    /* a contact strong enough (0 wall, 1 car, 2 cone): 1 when it is a penalty */
void gt4_rygar_object(void *object);         /* a car runs into one of the course's movable objects: gt4_rygar_crash (2) follows for that car */
int gt4_rygar_out(void *conductor);          /* the disqualified car's place in the entry list, or -1 */
int gt4_rygar_display(void *display, void *message, void *car); /* that car has a message of ours ("Disqualified!") */
void gt4_rygar_under_is(const char *line);   /* the same for a message of the gearbox */
const char *gt4_rygar_under(void *message);  /* the line under a message of the race display (the reason), or 0 */

/* src/game/runtime/rygar_start.c: the rolling start in two files. car: an entrant */
/* How the files go. A replay's header says which (Tag.rolling), and it goes the same way again */
#define GT4_ROLL_FIRST 1    /* before the road was measured: by the room alone, and at full throttle past TCS */
#define GT4_ROLL_SURVEYED 2 /* by the road as measured; a car could be set below it (func_00363B10.cpp), up to 0.11.5 */
#define GT4_ROLL_ON_ROAD 3  /* and every car on it */
#define GT4_ROLL_NOW GT4_ROLL_ON_ROAD
void gt4_rygar_roll_begin(void *conductor, const unsigned char *room, int way); /* set up, before its cars are put on the grid; 0: another start. room, way: a replay's, else 0 */
int gt4_rygar_roll_room(unsigned char room[2]);                        /* 0: another start, else GT4_ROLL_*; the room they had, for a replay */
int gt4_rygar_roll_busy(void);                                         /* a car is still in its file: the drivers think one after another */
int gt4_rygar_roll_place(void *conductor, int car, int place, int *distance, float *beside); /* 0: not one of its cars; its metres from the line and beside the racing line; 2: on the road, 1: as a replay from before had it */
int gt4_rygar_roll_pace(char *car);                                    /* the run-up's limit in km/h; 0 none, -1 GT4's own way */
void gt4_rygar_roll_aim(const char *car, int line, float *x, float *y); /* what the computer driver aims at, moved into its file */
void gt4_rygar_roll_point(int line, float distance, float heading, float *x, float *y);
int gt4_rygar_roll_keeps(const char *car, int line);                   /* it does not change to that line now */
int gt4_rygar_roll_all(void *conductor);                               /* the first car over the line lets every other one go */

/* src/game/runtime/rygar_qualify.c: the qualifying session before a race. race: the course object, its cars at +0x60 */
void gt4_rygar_qualify_reset(void *race); /* a new event, round or attempt: asks for the session again; 0: the event is left */
int gt4_rygar_qualify_on(const char *course); /* 0: dirt, snow or a drag strip, which only a race of the player's own making can bring (src/hal/vspec_synth.cpp) */
int gt4_rygar_qualify_due(void);          /* Start runs the session, not the race */
void gt4_rygar_qualify_begin(void *race); /* clears every car's best lap */
int gt4_rygar_qualify_end(void *race);    /* its cars are still there: keeps their laps; 1 when they are to be put on the grid by them */
void gt4_rygar_qualify_grid(void *race);  /* a single event's */
unsigned gt4_rygar_qualify_lap(int i);    /* an entry's kept lap, for a championship's (func_003EE808) */
void gt4_rygar_qualify_last(void *race); /* B-Spec or skipping qualifying */
int gt4_rygar_qualify_asked(void);        /* the event has a session */
int gt4_rygar_qualify_place(void);        /* the player's place from it, 1 first */
int gt4_rygar_qualify_shown(void);        /* the grid is that of a session, GT4's own Free Qualify too: its laps can be shown */
int gt4_rygar_qualify_time(int place);    /* the lap of the car there, ms; 0: none */
const char *gt4_rygar_text(const char *what); /* the menus' scripts: GetFormatString("@rygar", what) (src/hal/rygar/scripts.cpp) */
const char *gt4_rygar_say(const char *key);   /* a text of ours in the player's language (src/hal/rygar/texts.h) */

void gt4_rygar_loaded(int career); /* the game loaded a save: the career itself (1), or another's to look into (0) */

/* the Circuit Experience (src/hal/rygar/circuit.cpp). code: a race's, "usl0e0301" or as the licences' own functions have it, "l0e0301" */
int gt4_rygar_ce_kind(const char *code);         /* 0: not one of its trials; 1 a sector, 2 a full lap */
int gt4_rygar_ce_number(const char *code);       /* what a replay keeps of a trial, 100: the full lap, 101 on: a sector; 0: not a trial */
const char *gt4_rygar_ce_name(int number);       /* that number's name; 0: a licence test's */
void *gt4_rygar_ce_unit(const char *code);       /* its ten best runs, as a licence test's; 0: not a trial */
unsigned *gt4_rygar_ce_record(const char *code); /* its record word; 0: not a trial */
int gt4_rygar_ce_next(const char *code, char *to); /* the trial after it: 1 and its code; 0: the circuit's last; -1: not a trial */
void gt4_rygar_ce_race(const char *code);        /* a race is set up */
int gt4_rygar_ce_section(float length, int sections, float ends[2], float grid[4]); /* its course has loaded: 1 a sector and where, 2 a full lap, 0 no trial */
int gt4_rygar_ce_gates(const void *own, void *stands, int room, int *count); /* its START and FINISH: where the pieces stand, 32 bytes each; the bytes of its objects with more added, or 0 */
void gt4_rygar_ce_objects(void *to); /* those */
void gt4_rygar_ce_frame(void *race); /* a step of a licence test's race */
void gt4_rygar_ce_ring(void); /* its display */
int gt4_rygar_ce_restart(void); /* the button that starts a trial again is held */
void gt4_rygar_ce_course_over(void); /* the course goes: src/game/runtime/rygar_circuit.c */
int gt4_rygar_ce_paid(const char *code, unsigned time, int cup); /* a run ended with a cup, now in its records: the credits it earns */
const char *gt4_rygar_ce_title(void);            /* the trial now set up, for its result; 0: none */
int gt4_rygar_ce_azure(unsigned time);          /* the trial now set up was run in it: 1 a platinum */
void gt4_rygar_ce_course(void *race_course);     /* src/game/runtime/rygar_circuit.c */

/* src/game/runtime/rygar_weather.c: the weather of an event and its race */
void gt4_rygar_weather_event(const char *label); /* entered; 0: left */
void gt4_rygar_weather_scene(void *conductor, const char *label, int mode, int ours, int qualifying);
void gt4_rygar_weather_frame(void *conductor);
float gt4_rygar_weather_loose(void *car, int wheels, float *snow); /* 0 dry .. 1 ice under its wheels */
void gt4_rygar_weather_tyres(void *car, int wheels);
void gt4_rygar_weather_picture(void);
const RygarWeatherSeed *gt4_rygar_weather_kept(void); /* the race's, for its replay; 0: none */
void gt4_rygar_weather_replay(const RygarWeatherSeed *seed);
int gt4_rygar_weather_surface(void *car, int wheel, int surface); /* the one under the wheel, wet or white as the weather has it */
int gt4_rygar_weather_at(void *conductor, void *car, int triangle, int own, int kind, float along, float x, float z, float *grip, float *left); /* the surface of a piece of its road, and what is left of the grip */
int gt4_rygar_weather_noises(void);                                /* the banks of its noises this race can need (func_00360348) */
int gt4_rygar_weather_lamps(void);
char *gt4_rygar_weather_smoke(char *scene); /* what the tyres throw up there, with the water and the snow a course hasn't got */
float gt4_rygar_weather_sun(void); /* how much of the sun is seen, 1: as GT4 has it */
int gt4_rygar_weather_sunless(void);
float gt4_rygar_weather_dirt(int i); /* of a car on the track, by its number in the race: 0 washed to .8 */
int gt4_rygar_weather_state(int what);
/* src/game/runtime/rygar_scene.c: the race's scene as it is drawn (func_0033EAB8). view: its matrix; t: the moment (HFR) */
void gt4_rygar_scene_begin(void *race, int screen, const float *view, float t);
void gt4_rygar_scene_sky(int mirror); /* the sky is drawn, nothing of the course yet */
void gt4_rygar_scene_course(int mirror); /* the course is drawn, nothing that stands on it yet */
void gt4_rygar_scene_end(void);
/* A model is drawn (_ModelSet2___render): a number for gt4_rygar_scene_lit if it is a car's with lamps and there is a night to shine in,
 * or -1 if it is the course's, else 0. Before each of its shapes gt4_rygar_scene_lit; if that says so gt4_rygar_scene_unlit behind it */
int gt4_rygar_scene_model(const void *set, int index, const void *callback);
int gt4_rygar_scene_lit(int model, int shape);
void gt4_rygar_scene_unlit(void);
/* An exhaust's flames shine of themselves: with a night or weather over the picture they are drawn after it. 1: kept for then */
int gt4_rygar_scene_later(void *model, void *emitter, void *flame, float t);
float gt4_rygar_scene_shine(void *race); /* how much of the painted shine on its road is left, 1: all */
float gt4_rygar_scene_day(void); /* how much of the day's light there is, 1: all (for what doesn't shine but is drawn with them) */
void gt4_rygar_mirror_projection(void);                   /* the mirror's: on top now */
void gt4_rygar_mirror_begin(void *race, const float *rect); /* its view is; rect: x, y, w, h */
void gt4_rygar_mirror_end(void);
/* the host's (src/host/envlight.cpp) */
/* the picture's number; 0: nothing to do. depths: the GS depth of the near plane; rect: the mirror's (0: the whole picture) */
int gt4_rygar_env_begin(int screen, const float *view, const float *projection, float depths, const float *rect, float volume, float own);
void gt4_rygar_env_car(int i, const float *matrix, const void *lamps, float dirt); /* dirt: 0 to .8 (gt4_rygar_weather_dirt) */
void gt4_rygar_env_flame(const float *matrix, const float *place, float strength, float warm); /* a flame at a place of the car's: 0 to 1.4; warm 1: orange, 0: blue */
/* what of the course's models has been drawn into the picture, a bit for each of its shapes and for each of its models */
void gt4_rygar_env_drawn(int picture, const unsigned *shapes, const unsigned *models, int words);
const void *gt4_rygar_course_models(void); /* the course's in memory (src/hal/rygar/weather.cpp), after: */
int gt4_rygar_course_paint(void *scene, int away); /* 1: they are away; the shadows GT4 has painted on the course (src/hal/rygar/weather.cpp) */
int gt4_rygar_course_day(void *scene, float day, float lamps); /* behind that: a course painted as a night is lit by the day; day < 0: as GT4 has it. 1: it is one */
int gt4_rygar_lamp_shines(const float *at, float lamps, unsigned number); /* a lamp of the course at its place on it is lit */
float gt4_rygar_env_night(float *lamps); /* the picture's: 0 by day to 1 by night, and the same of the lamps beside the course */
float gt4_rygar_scene_lamps(void); /* that, or 1 without weather (src/game/runtime/rygar_scene.c) */
void gt4_rygar_env_painted(int is); /* the picture's course has the day's light in its own colours */
float gt4_rygar_env_sunlight(void); /* 1, less while a cloud passes before the sun or it goes down behind the hills on the course's sky */
float gt4_rygar_env_sunseen(void); /* how much of the sun is seen from the camera: 0 behind the road, a house or a mountain */
/* how far a car there (x east, y up, z south) is out of the shade; shade: as GT4 has it painted on the road; light: the same for the light on
 * it, without the shadows that the picture gets (envlight.h) */
float gt4_rygar_env_car_sun(const void *car, const float *at, float shade, float *light);
int gt4_rygar_env_sun(float *to); /* towards the picture's sun, a unit vector, and its height and way in degrees (func_00398438); 0: none */
/* how much of its light a lamp that is lit has lost to the night in the picture so many metres away, 0 to 255, 128: all */
int gt4_rygar_env_lit(float metres);
/* the host's (src/hal/rygar/car_lamps.cpp): a model of a car (ModelSet2) in memory, 0: it has no lit lamps; a shape's pictures of them */
int gt4_rygar_lit_model(const void *set, int index);
int gt4_rygar_lit_pictures(int model, int shape, int *numbers, int room);
float gt4_rygar_env_day(void);                                                                  /* gt4_rygar_scene_day's */
/* the host's (src/hal/rygar/lamp_models.cpp): the lamps of a course that are pictures become models. A scene on a course is set up; and
 * before each picture of it, with its light */
void gt4_rygar_lamps_course(const char *name);
void gt4_rygar_lamps_place(const void *scene);
/* the host's (src/hal/rygar/weather.cpp) */
void gt4_rygar_weather_seed(const char *label, int year, int month, int day, RygarWeatherSeed *to); /* category RW_NONE: this event has none */
void gt4_rygar_weather_log(const char *label, const RygarWeatherSeed *seed, const RygarWeatherPlan *plan);
void gt4_rygar_weather_shown(int on, int racing, unsigned ms, const RygarWeatherPlan *plan, const RygarGround *ground);
void gt4_rygar_weather_line(const float *points, int count); /* the course's racing line, x, height and z each; before the next */
const RygarRoadTriangle *gt4_rygar_weather_road(const char *course, const void *runway, int mode, unsigned seed, int *triangles);
void gt4_rygar_weather_stretches(float *x, float *z, int count); /* where so many equal parts of its lap are */
/* a place on one of its triangles: how far round the lap (0..1, or a little past it), metres from the racing line, how level (0..1) */
void gt4_rygar_weather_place(int triangle, float x, float z, float *along, float *aside, float *flat);

void gt4_rygar_replay_load(const char *replay); /* the replay's rules from its header, and into it */
void gt4_rygar_replay_save(char *replay);
#ifdef __cplusplus
}
#endif
#endif
