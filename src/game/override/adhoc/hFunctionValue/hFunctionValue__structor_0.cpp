struct Derived { int base0; void *vtbl; };
extern "C" struct Derived *hValue__structor_0(struct Derived *self, void *sym);
extern "C" char hFunctionValue__vtable[];
extern "C" struct Derived *hFunctionValue__structor_0(struct Derived *self, void *sym)
{
    struct Derived *r = hValue__structor_0(self, sym); /* GT4 port: the symbol id passes through in a1 */
    self->vtbl = hFunctionValue__vtable;
    return r;
}
