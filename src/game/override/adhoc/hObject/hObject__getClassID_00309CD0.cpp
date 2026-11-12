#include "gt4/hObject.h"
typedef int s32;
extern "C" int hObject__GetClassID(void) throw();
/* 0x309CD0 hObject::getClassID(): the class at +8, else the static hObject class id. The upstream
 * decomp drops the return value. */
extern "C" s32 hObject__getClassID(struct hObject *arg0) {
    s32 cls = arg0->unk8;
    if (cls == 0)
        return hObject__GetClassID();
    return cls;
}
