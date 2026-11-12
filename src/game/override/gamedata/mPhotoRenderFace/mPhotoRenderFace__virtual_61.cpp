/* Override: the decomp drops the pass-through (self, node) that the original forwards in a0/a1. */
extern "C" int mSlideShowFace__virtual_61(void *self, void *node);
extern "C" int mPhotoRenderFace__virtual_61(void *self, void *node) {
    return mSlideShowFace__virtual_61(self, node) != 0;
}
