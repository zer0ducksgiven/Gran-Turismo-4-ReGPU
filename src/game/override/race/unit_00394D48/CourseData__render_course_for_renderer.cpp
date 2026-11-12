/* GT4 port: MIPS 0x396AD0 stores f12 to D_006214DC and tail-calls CourseData__evalVMMethods
   with a0 still live; the imported source took only (f32), so on x86 the float was read from
   the object pointer's stack slot and evalVMMethods got no argument. */
#include "types.h"

extern "C" f32 D_006214DC;
extern "C" void CourseData__evalVMMethods(void *self);

extern "C" void CourseData__render_course_for_renderer(void *self, f32 dt) {
    D_006214DC = dt;
    CourseData__evalVMMethods(self);
}
