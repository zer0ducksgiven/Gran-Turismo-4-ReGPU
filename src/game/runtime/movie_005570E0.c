// func_005570E0: solves a six-leg platform for a pose. `pose` holds a translation (x, y, z) and
// three angles; each leg's base point (obj+0x88) is rotated and translated, and its distance to the
// leg's anchor (obj+0x118) gives the leg length (obj+0x238). Legs near the travel limits are blended
// toward their previous length. The six lengths are written to `out` as ints, (len + 68) * 22.7.
#include <stdint.h>

double func_0059C5C0(double x); // cos
double func_0059CE48(double x); // sin
double func_005A0DE0(double x); // sqrt (func_0059D318 is a wrapper that forwards to it)

#define D(o) (*(double *)(obj + (o)))

void leg_solve(uint8_t *obj, const double *pose, int32_t *out) __asm__("_func_005570E0");
void leg_solve(uint8_t *obj, const double *pose, int32_t *out)
{
    const double *k = (const double *)(uintptr_t)0x006C87E8; // 581.9016, 0.09, 22.7
    double tx = pose[0], ty = pose[1], tz = pose[2];
    double c3 = func_0059C5C0(pose[3]);
    double c4 = func_0059C5C0(pose[4]);
    double c5 = func_0059C5C0(pose[5]);
    double s3 = func_0059CE48(pose[3]);
    double s4 = func_0059CE48(pose[4]);
    double s5 = func_0059CE48(pose[5]);

    double m00 = c3 * c5;
    double m10 = c3 * s5;
    double m20 = 0.0 - s3;
    double t = s4 * s3;
    double m01 = t * c5 - c4 * s5;
    double m11 = t * s5 + c4 * c5;
    double m21 = s4 * c3;
    t = c4 * s3;
    double m02 = t * c5 + s4 * s5;
    double m12 = t * s5 - s4 * c5;
    double m22 = c4 * c3;

    for (int i = 0; i < 6; i++)
    {
        double x = D(0x88 + i * 24), y = D(0x90 + i * 24), z = D(0x98 + i * 24);
        double d = D(0x118 + i * 24) - (x * m00 + y * m01 + z * m02 + tx);
        double sum = d * d;
        d = D(0x120 + i * 24) - (x * m10 + y * m11 + z * m12 + ty);
        sum = sum + d * d;
        d = D(0x128 + i * 24) - (x * m20 + y * m21 + z * m22 + tz);
        sum = sum + d * d;

        double prev = D(0x1A8 + i * 8);
        double len = func_005A0DE0(sum) - k[0];
        D(0x208 + i * 8) = len;
        double delta = len - prev;
        double old = D(0x1D8 + i * 8);
        double mid = (len + prev) * 0.5;

        // blend when the leg is extending at or past +50, or retracting at or past -50
        int blend;
        if (delta >= 0.0 && old >= 50.0)
            blend = 1;
        else if (delta > 0.0)
            blend = 0;
        else
            blend = !(old > -50.0);
        if (blend)
        {
            double a = old < 0.0 ? 0.0 - old : old;
            D(0x238 + i * 8) = mid + (a - 50.0) * k[1] * (old - mid);
        }
        else
            D(0x238 + i * 8) = mid;
    }

    out[0] = (int32_t)((D(0x258) + 68.0) * k[2]);
    out[1] = (int32_t)((D(0x250) + 68.0) * k[2]);
    out[2] = (int32_t)((D(0x248) + 68.0) * k[2]);
    out[3] = (int32_t)((D(0x240) + 68.0) * k[2]);
    out[4] = (int32_t)((D(0x238) + 68.0) * k[2]);
    out[5] = (int32_t)((D(0x260) + 68.0) * k[2]);
}
