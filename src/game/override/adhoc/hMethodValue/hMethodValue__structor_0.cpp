/* GT4 port: forwards the value argument ($a1) the original passes through to hValue. */
struct Derived { int base0; void *vtbl; };
extern "C" struct Derived *hValue__structor_0(struct Derived *self, int *value);
extern "C" char hMethodValue__vtable[];
extern "C" struct Derived *hMethodValue__structor_0(struct Derived *self, int *value)
{
    struct Derived *r = hValue__structor_0(self, value);
    self->vtbl = hMethodValue__vtable;
    return r;
}
