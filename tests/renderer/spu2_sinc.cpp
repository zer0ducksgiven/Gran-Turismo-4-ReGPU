// The SPU2's clear filter, eight multiply-adds at a time, against the scalar sum: every band and phase,
// random 16-bit histories and the extremes.
#include "hal/spu2_filter.h"
#include <cassert>
#include <cstdint>
#include <cstdio>

int main()
{
    using namespace hal::spu2;
    const SincTable& table = SincWeights();
    for (const auto& band : table)
        for (const auto& row : band)
        {
            int64_t l1 = 0;
            for (int16_t w : row)
            {
                assert(w != -0x8000);
                l1 += w < 0 ? -int64_t(w) : int64_t(w);
            }
            // Guarantees 32-bit in-register SSE sum can never overflow for any 16-bit history.
            assert(l1 * 32768ll <= 0x7FFFFFFFll);
        }
    uint32_t bits = 1;
    const auto next = [&] { return bits = bits * 1664525u + 1013904223u; };
    const int32_t extremes[] = { -0x8000, 0x7FFF, 0, -1, 1 };
    const uint32_t pitches[] = { 0, 0x1000, 0x1001, 0x1800, 0x1801, 0x2400, 0x2401, 0x3FFF };
    int32_t p32[kSincTaps];
    int16_t p16[kSincTaps];
    uint64_t checked = 0;
    for (uint32_t pitch : pitches)
        for (uint32_t phase = 0; phase < 0x1000; phase += 1)
            for (int round = 0; round < 24; round++)
            {
                for (int k = 0; k < kSincTaps; k++)
                {
                    const uint32_t r = next();
                    p32[k] = round < 5 ? extremes[round] : round < 10 ? ((r >> 31) ? -0x8000 : 0x7FFF) : int32_t(int16_t(r >> 16));
                }
                // the worst case for the 32-bit sum: every sample at the extreme of its weight's sign
                if (round == 23)
                {
                    const int16_t* w = SincRow(table, phase, pitch);
                    for (int k = 0; k < kSincTaps; k++)
                        p32[k] = w[k] < 0 ? -0x8000 : 0x7FFF;
                }
                for (int k = 0; k < kSincTaps; k++)
                    p16[k] = int16_t(p32[k]);
                const int32_t ref = SincSampleScalar(table, p32, phase, pitch);
                assert(SincSample(table, p32, phase, pitch) == ref);
                assert(SincSample(table, p16, phase, pitch) == ref);
                assert(SincSampleScalar(table, p16, phase, pitch) == ref);
                assert(GaussSample(p16 + kSincTaps - 4, phase) == GaussSample(p32 + kSincTaps - 4, phase));
                checked++;
            }
    printf("spu2 sinc: %llu histories match\n", (unsigned long long)checked);
}
