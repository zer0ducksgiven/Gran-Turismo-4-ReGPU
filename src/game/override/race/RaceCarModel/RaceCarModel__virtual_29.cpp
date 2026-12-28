/* compiler: ee-gcc2.96-no-strict-aliasing */
/* port: the MIPS hands the posture caller its ints in a0-a3/t0-t2 and the time in f12
   (StandardComputeDriverPostureCaller__virtual_00 takes them as 7 ints then the float). The decomp
   put the float sixth, so natively the caller's p/q/t landed shifted: the driver silhouette's
   posture ran with the time's bits as an int and an int as its time, and it poked out through
   the doors as black fans. */
struct Obj;
struct VEntry { short delta; short index; void (*fn)(void *, void *, void *, int, int, int, int, float); };
struct Obj { VEntry *vt; };
struct Model {
    int x0;
    int owner;
    char pad8[0x10];
    char car_model[0x5C8];
    char driver_model[0x840];
    char crew_model[0x840];
    Obj *obj0;
    Obj *obj1;
    int x1668;
    int x166c;
    int flag0;
    int flag1;
};
struct Geo { char data[0x20]; };
extern "C" void CarGeometry__structor_0(void *, int, int) throw();
extern "C" int gt4_crew_later(char *model, int p, int q, float t); /* port: as the figure is drawn (runtime/car_detail.c) */
extern "C" void gt4_crew_posture(char *model, int p, int q, float t) {
    Model *self = (Model *)model;
    Geo a; Geo b;
    if (self->flag0) {
        CarGeometry__structor_0(&a, self->owner, 0);
        Obj *o = self->obj0;
        if (o) {
            VEntry *e = o->vt + 1;
            e->fn((char *)o + e->delta, self->driver_model, &a, self->owner, 1, p, q, t);
        }
        if (self->flag1) {
            Geo *pb = &b;
            CarGeometry__structor_0(pb, self->owner, 1);
            Obj *o = self->obj1;
            if (o) {
                VEntry *e = o->vt + 1;
                e->fn((char *)o + e->delta, self->crew_model, pb, self->owner, 0, p, q, t);
            }
        }
    }
}
extern "C" void RaceCarModel__virtual_29(Model *self, int p, int q, float t) {
    if (self->flag0 && !gt4_crew_later((char *)self, p, q, t)) gt4_crew_posture((char *)self, p, q, t);
}
