/* Override: the decomp drops the pass-through (self, node) that the original forwards in a0/a1. */
extern "C" int MWidgetReader__structor_0(void *self, void *node);

extern "C" int mProject__virtual_61(void *self, void *node) {
    return MWidgetReader__structor_0(self, node) != 0;
}
