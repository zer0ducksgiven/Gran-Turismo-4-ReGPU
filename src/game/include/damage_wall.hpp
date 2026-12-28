/* Reads a wall hit off the item across the resolver call (damage.h gt4_damage_wall): the contact is the item's contact entity
   (idx at +0x42C, entity at +0x238 + idx*0x2C; func_0045E570 reads the world contact point through the pointer at entity+0x18),
   the push is the car's velocity change. */
#ifndef GT4_DAMAGE_WALL_HPP
#define GT4_DAMAGE_WALL_HPP
#include "damage.h"
extern "C" float func_0057D1F0(float);
extern "C" float func_0057D2B8(float) throw();
struct GT4DamageWallProbe {
    char *it;
    int car, idx;
    bool corner; /* one of the car's corners met the wall's side (item+0x3F4, func_0045E028) */
    float vx, vy;
    GT4DamageWallProbe(void *item, int c) : it((char *)item), car(c), idx(-1), corner(false), vx(0.0f), vy(0.0f) {
        if (gt4_damage_on()) {
            /* such a contact sets no entity: +0x42C is what an earlier one left there, from another race even. Read, it decided
               whether the car loses speed in the hit, and a saved replay went another way than its race */
            corner = *(int *)(it + 0x3F4) != 0;
            idx = corner ? 0 : *(int *)(it + 0x42C);
            vx = *(float *)(it + 0x3c4);
            vy = *(float *)(it + 0x3c8);
        }
    }
    ~GT4DamageWallProbe() {
        if (!gt4_damage_on() || idx < 0 || idx >= 5)
            return;
        float h = *(float *)(it + 0x39c);
        const float s = func_0057D1F0(h), c = func_0057D2B8(h);
        float cx = 0.0f, cy = 0.0f;
        /* the entity's +0 pair is a constant direction ((0.71,0.71) in every logged hit); the contact itself is the world point
           its +0x18 pointer holds. func_0045E570 takes d = (p[0]-f390, -p[2]-f394), the offset from the car in world axes, so
           rotate that into the car's frame the way func_0045F340 does (la = [s*x + c*y, -c*x + s*y]). Read after the resolver
           ran (the pointer may only be set during it); an unset or implausible point leaves (0,0). */
        const float *p = corner ? 0 : *(float **)(it + 0x238 + idx * 0x2C + 0x18);
        if (p) {
            const float dx = p[0] - *(float *)(it + 0x390), dy = -p[2] - *(float *)(it + 0x394);
            if (dx * dx + dy * dy < 100.0f) {
                cx = s * dx + c * dy;
                cy = -c * dx + s * dy;
            }
        }
        {
            const float dx = *(float *)(it + 0x3c4) - vx, dy = *(float *)(it + 0x3c8) - vy;
            const float sp = dx * dx + dy * dy, m = *(float *)it;
            if (sp > 1e-12f && m > 0.0f) {
                const float l = __builtin_sqrtf(sp);
                gt4_damage_slide(car, -1, l / m / 15000.0f, cx, cy, (s * dx + c * dy) / l, (-c * dx + s * dy) / l, s * vx + c * vy, -c * vx + s * vy);
            }
        }
        const float k = gt4_damage_wall(car, cx, cy, s, c, *(float *)(it + 0x3c4) - vx, *(float *)(it + 0x3c8) - vy, *(float *)it);
        if (k < 1.0f)
            gt4_damage_lift(it, gt4_damage_wall_amount(), cx, cy);
        if (k < 1.0f) {
            *(float *)(it + 0x3c4) *= k;
            *(float *)(it + 0x3c8) *= k;
        }
    }
};
#endif
