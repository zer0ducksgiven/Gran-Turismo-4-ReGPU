/* compiler: ee-gcc2.96-no-strict-aliasing */
/* port: a network car (control state 4) had its place looked up in the online mode's own table of six
   (D_00622020), which only that mode fills. The cars of a shared race (runtime/coop.c) have theirs where
   every car has. */
struct Pos { float x,y,z; };
struct Vec { float x,y,z; int tag; };
struct Body { Pos p; char pad[0x4a8-12]; int tag; };
struct Car { char pad[0x104]; Body body; };
struct Self { char pad[0xcbd8]; void *course; };
extern "C" float RaceCourse__getVPosition(void *, Vec *);
extern "C" float DynamicsConductor__getCourseVbyCenter(Self *self, Car *car) {
    Body *b = &car->body;
    Vec v;
    v.x = b->p.x;
    v.y = b->p.z;
    v.z = -b->p.y;
    v.tag = b->tag;
    return RaceCourse__getVPosition(self->course, &v);
}
