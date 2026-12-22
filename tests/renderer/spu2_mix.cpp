// Differential bit-exactness test for hal::spu2::Mix against the original frame-by-frame
// SPU2 mixer: verifies random voices, ADPCM loops/one-shots, pmon chains, noise, volume sweeps,
// ADSR transitions, clearSound on/off, and all 10 reverb presets.
#include "hal/spu2.h"
#include "hal/spu2_filter.h"
#include "host/log.h"
#include "host/settings.h"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

// Minimal host stubs so hal/spu2.cpp compiles standalone in tests/renderer/run.sh.
static Settings g_testSettings{};
Settings& GetSettings() { return g_testSettings; }
void Log(const char*, ...) {}

#include "hal/spu2.cpp"

namespace ref_spu2
{
constexpr uint32_t kRamBytes = 2u << 20;
std::vector<uint8_t> g_ram(kRamBytes);

struct Volume
{
    uint16_t reg = 0;
    int32_t level = 0;
    uint32_t wait = 0;
    void Set(uint16_t v)
    {
        reg = v;
        if (!(v & 0x8000))
            level = int16_t(uint16_t(v << 1));
        wait = 0;
    }
    void Step();
};

void EnvStep(int32_t& level, uint32_t& wait, uint32_t shift, int32_t step, bool exponential, bool decrease)
{
    if (wait > 0)
    {
        wait--;
        return;
    }
    uint32_t cycles = 1u << (shift > 11 ? shift - 11 : 0);
    int32_t s = step << (shift < 11 ? 11 - shift : 0);
    if (exponential && !decrease && level > 0x6000)
        cycles *= 4;
    if (exponential && decrease)
        s = int32_t((int64_t(s) * level) >> 15);
    level = std::clamp(level + s, 0, 0x7FFF);
    wait = cycles - 1;
}

void Volume::Step()
{
    if (!(reg & 0x8000))
        return;
    const bool exp = reg & 0x4000, dec = reg & 0x2000, neg = reg & 0x1000;
    const uint32_t shift = (reg >> 2) & 0x1F;
    const int32_t step = dec ? -8 + int32_t(reg & 3) : 7 - int32_t(reg & 3);
    int32_t mag = level < 0 ? -level : level;
    EnvStep(mag, wait, shift, step, exp, dec);
    level = neg ? -mag : mag;
}

enum class Phase : uint8_t { Off, Attack, Decay, Sustain, Release };

struct Voice
{
    Volume volL, volR;
    uint16_t pitch = 0, adsr1 = 0, adsr2 = 0;
    uint32_t ssa = 0, lsa = 0, nax = 0;
    bool lsaSet = false;
    Phase phase = Phase::Off;
    int32_t env = 0;
    uint32_t envWait = 0;
    uint32_t counter = 0;
    int16_t block[28]{};
    uint32_t blockPos = 28;
    int32_t prev1 = 0, prev2 = 0;
    int32_t hist[hal::spu2::kSincTaps * 2]{};
    uint32_t histPos = 0;
    int32_t out = 0;
    bool endFlag = false;
};

struct Core
{
    Voice voices[24];
    uint32_t pmon = 0, non = 0, vmixl = 0, vmixr = 0, vmixel = 0, vmixer = 0, endx = 0;
    uint16_t mmix = 0xFFF;
    Volume mvolL, mvolR;
    int16_t evolL = 0, evolR = 0, avolL = 0x7FFF, avolR = 0x7FFF, bvolL = 0x7FFF, bvolR = 0x7FFF;
    uint32_t esa = 0, eea = 0;
    uint16_t attr = 0;
    int noiseClock = 0;
    int32_t noiseTimer = 0;
    uint16_t noise = 1;
    int effMode = 0;
    int16_t effDepthL = 0, effDepthR = 0;
    uint16_t rev[32]{};
    uint32_t revStart = 0, revEnd = 0, revCur = 0;
    bool revOn = false, revHalf = false;
    int32_t revInL = 0, revInR = 0, revOutL = 0, revOutR = 0, revPrevL = 0, revPrevR = 0;
    std::vector<int16_t> input;
    uint32_t inRead = 0, inCount = 0;
};
Core g_cores[2];

const uint16_t kRevPreset[10][32] = {
    { 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0001, 0x0001, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0001, 0x0001, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000 },
    { 0x007D, 0x005B, 0x6D80, 0x54B8, 0xBED0, 0x0000, 0x0000, 0xBA80, 0x5800, 0x5300, 0x04D6, 0x0333, 0x03F0, 0x0227, 0x0374, 0x01EF, 0x0336, 0x01B7, 0x0335, 0x01B6, 0x0334, 0x01B5, 0x0334, 0x01B5, 0x0334, 0x01B5, 0x01B4, 0x0136, 0x00B8, 0x005C, 0x8000, 0x8000 },
    { 0x0033, 0x0025, 0x70F0, 0x4FA8, 0xBCE0, 0x4410, 0xC0F0, 0x9C00, 0x5280, 0x4EC0, 0x03E4, 0x031B, 0x03A4, 0x02AF, 0x0372, 0x0266, 0x031C, 0x025D, 0x025C, 0x018E, 0x022F, 0x0135, 0x01D2, 0x00B7, 0x018F, 0x00B5, 0x00B4, 0x0080, 0x004C, 0x0026, 0x8000, 0x8000 },
    { 0x00B1, 0x007F, 0x70F0, 0x4FA8, 0xBCE0, 0x4510, 0xBEF0, 0xB4C0, 0x5280, 0x4EC0, 0x0904, 0x076B, 0x0824, 0x065F, 0x07A2, 0x0616, 0x076C, 0x05ED, 0x05EC, 0x042E, 0x050F, 0x0305, 0x0462, 0x02B7, 0x042F, 0x0265, 0x0264, 0x01B2, 0x0100, 0x0080, 0x8000, 0x8000 },
    { 0x00E3, 0x00A9, 0x6F60, 0x4FA8, 0xBCE0, 0x4510, 0xBEF0, 0xA680, 0x5680, 0x52C0, 0x0DFB, 0x0B58, 0x0D09, 0x0A3C, 0x0BD9, 0x0973, 0x0B59, 0x08DA, 0x08D9, 0x05E9, 0x07EC, 0x04B0, 0x06EF, 0x03D2, 0x05EA, 0x031D, 0x031C, 0x0238, 0x0154, 0x00AA, 0x8000, 0x8000 },
    { 0x01A5, 0x0139, 0x6000, 0x5000, 0x4C00, 0xB800, 0xBC00, 0xC000, 0x6000, 0x5C00, 0x15BA, 0x11BB, 0x14C2, 0x10BD, 0x11BC, 0x0DC1, 0x11C0, 0x0DC3, 0x0DC0, 0x09C1, 0x0BC4, 0x07C1, 0x0A00, 0x06CD, 0x09C2, 0x05C1, 0x05C0, 0x041A, 0x0274, 0x013A, 0x8000, 0x8000 },
    { 0x033D, 0x0231, 0x7E00, 0x5000, 0xB400, 0xB000, 0x4C00, 0xB000, 0x6000, 0x5400, 0x1ED6, 0x1A31, 0x1D14, 0x183B, 0x1BC2, 0x16B2, 0x1A32, 0x15EF, 0x15EE, 0x1055, 0x1334, 0x0F2D, 0x11F6, 0x0C5D, 0x1056, 0x0AE1, 0x0AE0, 0x07A2, 0x0464, 0x0232, 0x8000, 0x8000 },
    { 0x0003, 0x0003, 0x7FFF, 0x7FFF, 0x0000, 0x0000, 0x0000, 0x8100, 0x0000, 0x0000, 0x1FFD, 0x0FFD, 0x1009, 0x0009, 0x0000, 0x0000, 0x1009, 0x0009, 0x1FFF, 0x1FFF, 0x1FFE, 0x1FFE, 0x1FFE, 0x1FFE, 0x1FFE, 0x1FFE, 0x1008, 0x1004, 0x0008, 0x0004, 0x8000, 0x8000 },
    { 0x0003, 0x0003, 0x7FFF, 0x7FFF, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x1FFD, 0x0FFD, 0x1009, 0x0009, 0x0000, 0x0000, 0x1009, 0x0009, 0x1FFF, 0x1FFF, 0x1FFE, 0x1FFE, 0x1FFE, 0x1FFE, 0x1FFE, 0x1FFE, 0x1008, 0x1004, 0x0008, 0x0004, 0x8000, 0x8000 },
    { 0x0017, 0x0013, 0x70F0, 0x4FA8, 0xBCE0, 0x4510, 0xBEF0, 0x8500, 0x5F80, 0x54C0, 0x0371, 0x02AF, 0x02E5, 0x01DF, 0x02B0, 0x01D7, 0x0358, 0x026A, 0x01D6, 0x011E, 0x012D, 0x00B1, 0x011F, 0x0059, 0x01A0, 0x00E3, 0x0058, 0x0040, 0x0028, 0x0014, 0x8000, 0x8000 },
};
const uint16_t kRevSize[10] = { 0x0002, 0x04D8, 0x03E8, 0x0908, 0x0DFC, 0x15BC, 0x1ED8, 0x3008, 0x3008, 0x0780 };
enum { dAPF1, dAPF2, vIIR, vCOMB1, vCOMB2, vCOMB3, vCOMB4, vWALL, vAPF1, vAPF2, mLSAME, mRSAME, mLCOMB1, mRCOMB1, mLCOMB2, mRCOMB2,
    dLSAME, dRSAME, mLDIFF, mRDIFF, mLCOMB3, mRCOMB3, mLCOMB4, mRCOMB4, dLDIFF, dRDIFF, mLAPF1, mRAPF1, mLAPF2, mRAPF2, vLIN, vRIN };

void DecodeBlock(Voice& v, uint32_t coreIdx)
{
    const uint8_t* b = &g_ram[v.nax & (kRamBytes - 1) & ~15u];
    static const int32_t kPos[5] = { 0, 60, 115, 98, 122 }, kNeg[5] = { 0, 0, -52, -55, -60 };
    uint32_t shift = b[0] & 0xF;
    if (shift > 12)
        shift = 9;
    const uint32_t filter = std::min<uint32_t>((b[0] >> 4) & 7, 4);
    const uint8_t flags = b[1];
    if (flags & 4)
        if (!v.lsaSet)
            v.lsa = v.nax & ~15u;
    for (int i = 0; i < 28; i++)
    {
        const int32_t nib = (b[2 + i / 2] >> ((i & 1) * 4)) & 0xF;
        int32_t s = int32_t(int16_t(uint16_t(nib << 12))) >> shift;
        s += (v.prev1 * kPos[filter] + v.prev2 * kNeg[filter] + 32) >> 6;
        s = std::clamp(s, -0x8000, 0x7FFF);
        v.prev2 = v.prev1, v.prev1 = s;
        v.block[i] = int16_t(s);
    }
    v.blockPos = 0;
    v.endFlag = (flags & 1) != 0;
    if (flags & 1)
    {
        g_cores[coreIdx].endx |= 1u << (&v - g_cores[coreIdx].voices);
        if (flags & 2)
            v.nax = v.lsa;
        else
        {
            v.nax = v.lsa;
            v.phase = Phase::Release;
            v.env = 0;
        }
    }
    else
        v.nax = (v.nax + 16) & (kRamBytes - 1);
}

int16_t NextSample(Voice& v, uint32_t coreIdx)
{
    if (v.blockPos >= 28)
        DecodeBlock(v, coreIdx);
    return v.block[v.blockPos++];
}

void StepEnvelope(Voice& v)
{
    switch (v.phase)
    {
    case Phase::Off: v.env = 0; break;
    case Phase::Attack:
        EnvStep(v.env, v.envWait, (v.adsr1 >> 10) & 0x1F, 7 - int32_t((v.adsr1 >> 8) & 3), (v.adsr1 & 0x8000) != 0, false);
        if (v.env >= 0x7FFF)
            v.phase = Phase::Decay, v.envWait = 0;
        break;
    case Phase::Decay:
        EnvStep(v.env, v.envWait, (v.adsr1 >> 4) & 0xF, -8, true, true);
        if (v.env <= int32_t((v.adsr1 & 0xF) + 1) * 0x800)
            v.phase = Phase::Sustain, v.envWait = 0;
        break;
    case Phase::Sustain:
    {
        const bool exp = (v.adsr2 & 0x8000) != 0, dec = (v.adsr2 & 0x4000) != 0;
        const int32_t step = dec ? -8 + int32_t((v.adsr2 >> 6) & 3) : 7 - int32_t((v.adsr2 >> 6) & 3);
        EnvStep(v.env, v.envWait, (v.adsr2 >> 8) & 0x1F, step, exp, dec);
        break;
    }
    case Phase::Release:
        EnvStep(v.env, v.envWait, v.adsr2 & 0x1F, -8, (v.adsr2 & 0x20) != 0, true);
        if (v.env <= 0)
            v.phase = Phase::Off, v.env = 0;
        break;
    }
}

void StepNoise(Core& c)
{
    const int32_t step = 4 + (c.noiseClock & 3), shift = c.noiseClock >> 2;
    c.noiseTimer -= step;
    const uint16_t n = c.noise;
    const uint16_t parity = ((n >> 15) ^ (n >> 12) ^ (n >> 11) ^ (n >> 10) ^ 1) & 1;
    if (c.noiseTimer < 0)
    {
        c.noise = uint16_t(n * 2 + parity);
        c.noiseTimer += 0x20000 >> shift;
        if (c.noiseTimer < 0)
            c.noiseTimer += 0x20000 >> shift;
    }
}

void ReverbStep(Core& c, int32_t inL, int32_t inR, int32_t& outL, int32_t& outR)
{
    const uint32_t size = c.revEnd - c.revStart + 1;
    auto at = [&](uint32_t reg, int32_t adj) -> int16_t& {
        const uint32_t off = (c.revCur - c.revStart + c.rev[reg] * 4u + uint32_t(adj) + size * 2) % size;
        return *reinterpret_cast<int16_t*>(&g_ram[(c.revStart + off) * 2 & (kRamBytes - 1)]);
    };
    auto co = [&](uint32_t reg) { return int32_t(int16_t(c.rev[reg])); };
    auto sat = [](int32_t v) { return int16_t(std::clamp(v, -0x8000, 0x7FFF)); };
    auto mul = [](int32_t a, int32_t b) { return (a * b) >> 15; };
    const int32_t lin = mul(inL, co(vLIN)), rin = mul(inR, co(vRIN)), wall = co(vWALL), iir = co(vIIR);
    auto reflect = [&](uint32_t dst, uint32_t src, int32_t in) {
        const int32_t prev = at(dst, -1);
        at(dst, 0) = sat(mul(sat(in + mul(at(src, 0), wall) - prev), iir) + prev);
    };
    reflect(mLSAME, dLSAME, lin);
    reflect(mRDIFF, dLDIFF, lin);
    reflect(mRSAME, dRSAME, rin);
    reflect(mLDIFF, dRDIFF, rin);
    int32_t l = mul(co(vCOMB1), at(mLCOMB1, 0)) + mul(co(vCOMB2), at(mLCOMB2, 0)) + mul(co(vCOMB3), at(mLCOMB3, 0)) + mul(co(vCOMB4), at(mLCOMB4, 0));
    int32_t r = mul(co(vCOMB1), at(mRCOMB1, 0)) + mul(co(vCOMB2), at(mRCOMB2, 0)) + mul(co(vCOMB3), at(mRCOMB3, 0)) + mul(co(vCOMB4), at(mRCOMB4, 0));
    auto allpass = [&](int32_t v, uint32_t m, uint32_t d, uint32_t k) {
        const int32_t back = at(m, -int32_t(c.rev[d]) * 4);
        const int16_t w = sat(v - mul(co(k), back));
        at(m, 0) = w;
        return int32_t(sat(mul(w, co(k)) + back));
    };
    l = allpass(sat(l), mLAPF1, dAPF1, vAPF1), r = allpass(sat(r), mRAPF1, dAPF1, vAPF1);
    l = allpass(l, mLAPF2, dAPF2, vAPF2), r = allpass(r, mRAPF2, dAPF2, vAPF2);
    outL = l, outR = r;
    c.revCur = c.revCur >= c.revEnd ? c.revStart : c.revCur + 1;
}

void CoreFrame(uint32_t ci, int32_t& dryL, int32_t& dryR, int32_t& wetL, int32_t& wetR)
{
    Core& c = g_cores[ci];
    const bool clear = GetSettings().clearSound;
    StepNoise(c);
    int32_t prevOut = 0;
    for (int i = 0; i < 24; i++)
    {
        Voice& v = c.voices[i];
        v.volL.Step(), v.volR.Step();
        if (v.phase == Phase::Off)
        {
            v.out = 0;
            prevOut = 0;
            continue;
        }
        uint32_t step = std::min<uint32_t>(v.pitch, 0x3FFF);
        if (i > 0 && (c.pmon & (1u << i)))
            step = uint32_t(std::clamp<int64_t>((int64_t(step) * (0x8000 + prevOut)) >> 15, 0, 0x3FFF));
        const int32_t* hist = v.hist + v.histPos;
        int32_t sample = clear ? hal::spu2::SincSampleScalar(hal::spu2::SincWeights(), hist, v.counter, step)
                               : hal::spu2::GaussSample(hist + hal::spu2::kSincTaps - 4, v.counter);
        if (c.non & (1u << i))
            sample = int16_t(c.noise);
        v.counter += step;
        while (v.counter >= 0x1000)
        {
            v.counter -= 0x1000;
            v.hist[v.histPos] = v.hist[v.histPos + hal::spu2::kSincTaps] = NextSample(v, ci);
            v.histPos = (v.histPos + 1) % hal::spu2::kSincTaps;
        }
        StepEnvelope(v);
        const int32_t o = (sample * v.env) >> 15;
        v.out = o;
        prevOut = o;
        const int32_t l = (o * v.volL.level) >> 15, r = (o * v.volR.level) >> 15;
        if (c.vmixl & (1u << i)) dryL += l;
        if (c.vmixr & (1u << i)) dryR += r;
        if (c.vmixel & (1u << i)) wetL += l;
        if (c.vmixer & (1u << i)) wetR += r;
    }
}

void Mix(int16_t* out, uint32_t frames)
{
    for (uint32_t f = 0; f < frames; f++)
    {
        int32_t L = 0, R = 0;
        for (uint32_t ci = 0; ci < 2; ci++)
        {
            Core& c = g_cores[ci];
            int32_t dryL = 0, dryR = 0, wetL = 0, wetR = 0;
            CoreFrame(ci, dryL, dryR, wetL, wetR);
            if ((c.attr & (1u << 1)) && c.revOn)
            {
                int32_t el, er;
                if (!c.revHalf)
                {
                    c.revInL = wetL, c.revInR = wetR, c.revHalf = true;
                    el = (c.revPrevL + c.revOutL) >> 1, er = (c.revPrevR + c.revOutR) >> 1;
                }
                else
                {
                    c.revPrevL = c.revOutL, c.revPrevR = c.revOutR, c.revHalf = false;
                    ReverbStep(c, std::clamp((c.revInL + wetL) >> 1, -0x8000, 0x7FFF),
                               std::clamp((c.revInR + wetR) >> 1, -0x8000, 0x7FFF), c.revOutL, c.revOutR);
                    el = c.revPrevL, er = c.revPrevR;
                }
                const int32_t dl = c.effDepthL ? c.effDepthL : c.evolL, dr = c.effDepthR ? c.effDepthR : c.evolR;
                dryL += (el * dl) >> 15;
                dryR += (er * dr) >> 15;
            }
            c.mvolL.Step(), c.mvolR.Step();
            L += (dryL * c.mvolL.level) >> 15;
            R += (dryR * c.mvolR.level) >> 15;
        }
        out[f * 2] = int16_t(std::clamp(L, -0x8000, 0x7FFF));
        out[f * 2 + 1] = int16_t(std::clamp(R, -0x8000, 0x7FFF));
    }
}
} // namespace ref_spu2

int main()
{
    uint32_t rng = 0xC0FFEE11u;
    const auto next = [&] { return rng = rng * 1664525u + 1013904223u; };

    // Populate first 64 KB of SPU2 RAM with varied ADPCM blocks (loop, one-shot, filters 0..4, shifts 0..15).
    std::vector<uint8_t> samples(0x10000);
    for (uint32_t blk = 0; blk < 0x1000; blk++)
    {
        uint8_t* p = samples.data() + blk * 16;
        p[0] = uint8_t(((next() % 5) << 4) | (next() & 0xF));
        const uint32_t kind = blk & 7;
        p[1] = kind == 0 ? 0x04 : kind == 6 ? 0x03 : kind == 7 ? 0x01 : 0x00;
        for (int j = 2; j < 16; j++)
            p[j] = uint8_t(next() >> 24);
    }
    hal::spu2::WriteRam(0, samples.data(), uint32_t(samples.size()));
    memcpy(ref_spu2::g_ram.data(), samples.data(), samples.size());

    auto setParamBoth = [](uint16_t entry, uint16_t value) {
        hal::spu2::SetParam(entry, value);
        ref_spu2::Core& c = ref_spu2::g_cores[entry & 1];
        if (!(entry & 0x80))
        {
            ref_spu2::Voice& v = c.voices[(entry >> 1) & 0x1F];
            switch (entry & 0xFF00)
            {
            case hal::spu2::VP_VOLL: v.volL.Set(value); break;
            case hal::spu2::VP_VOLR: v.volR.Set(value); break;
            case hal::spu2::VP_PITCH: v.pitch = value; break;
            case hal::spu2::VP_ADSR1: v.adsr1 = value; break;
            case hal::spu2::VP_ADSR2: v.adsr2 = value; break;
            case hal::spu2::VP_ENVX: v.env = std::min<int32_t>(value, 0x7FFF); break;
            default: break;
            }
            return;
        }
        switch (entry & ~1u)
        {
        case hal::spu2::P_MVOLL: c.mvolL.Set(value); break;
        case hal::spu2::P_MVOLR: c.mvolR.Set(value); break;
        case hal::spu2::P_EVOLL: c.evolL = int16_t(value); break;
        case hal::spu2::P_EVOLR: c.evolR = int16_t(value); break;
        default: break;
        }
    };

    auto setSwitchBoth = [](uint16_t entry, uint32_t value) {
        hal::spu2::SetSwitch(entry, value);
        ref_spu2::Core& c = ref_spu2::g_cores[entry & 1];
        value &= 0xFFFFFF;
        switch (entry & ~1u)
        {
        case hal::spu2::S_PMON: c.pmon = value & ~1u; break;
        case hal::spu2::S_NON: c.non = value; break;
        case hal::spu2::S_VMIXL: c.vmixl = value; break;
        case hal::spu2::S_VMIXEL: c.vmixel = value; break;
        case hal::spu2::S_VMIXR: c.vmixr = value; break;
        case hal::spu2::S_VMIXER: c.vmixer = value; break;
        case hal::spu2::S_KON:
            for (int i = 0; i < 24; i++)
                if (value & (1u << i))
                {
                    auto& v = c.voices[i];
                    v.nax = v.ssa, v.blockPos = 28, v.prev1 = v.prev2 = 0, v.counter = 0;
                    memset(v.hist, 0, sizeof v.hist);
                    v.histPos = 0, v.phase = ref_spu2::Phase::Attack, v.env = 0, v.envWait = 0, v.lsaSet = false;
                    c.endx &= ~(1u << i);
                    ref_spu2::StepEnvelope(v);
                    if (v.env == 0) v.env = 1;
                }
            break;
        case hal::spu2::S_KOFF:
            for (int i = 0; i < 24; i++)
                if ((value & (1u << i)) && c.voices[i].phase != ref_spu2::Phase::Off)
                    c.voices[i].phase = ref_spu2::Phase::Release, c.voices[i].envWait = 0;
            break;
        default: break;
        }
    };

    auto setAddrBoth = [](uint16_t entry, uint32_t addr) {
        hal::spu2::SetAddr(entry, addr);
        ref_spu2::Core& c = ref_spu2::g_cores[entry & 1];
        addr &= ref_spu2::kRamBytes - 1;
        if ((entry & 0xFF00) >= 0x2000 && (entry & 0xC0) == 0x40)
        {
            auto& v = c.voices[(entry >> 1) & 0x1F];
            if ((entry & 0xFFC0) == hal::spu2::VA_SSA) v.ssa = addr & ~15u;
            else if ((entry & 0xFFC0) == hal::spu2::VA_LSAX) v.lsa = addr & ~15u, v.lsaSet = true;
            return;
        }
        if ((entry & ~1u) == hal::spu2::A_EEA) c.eea = addr;
    };

    auto setEffectBoth = [](int core, int mode, int16_t dl, int16_t dr) {
        hal::spu2::SetEffect(core, mode, dl, dr, 0, 0, true);
        ref_spu2::Core& c = ref_spu2::g_cores[core & 1];
        c.effMode = mode, c.effDepthL = dl, c.effDepthR = dr;
        memcpy(c.rev, ref_spu2::kRevPreset[mode], sizeof c.rev);
        c.revEnd = (c.eea & (ref_spu2::kRamBytes - 1)) >> 1;
        c.revStart = c.revEnd + 1 - ref_spu2::kRevSize[mode] * 4u;
        c.esa = c.revStart << 1;
        if (c.revCur < c.revStart || c.revCur > c.revEnd) c.revCur = c.revStart;
        memset(&ref_spu2::g_ram[c.revStart << 1], 0, (c.revEnd + 1 - c.revStart) * 2);
        c.revOn = mode != 0;
    };

    // Place core 0 and core 1 reverb areas high in SPU2 RAM, disjoint from sample RAM.
    setAddrBoth(hal::spu2::A_EEA | 0, 0x17FFFE);
    setAddrBoth(hal::spu2::A_EEA | 1, 0x1FFFFE);

    uint64_t totalFrames = 0;
    for (int clear = 0; clear < 2; clear++)
    {
        g_testSettings.clearSound = clear != 0;
        for (int round = 0; round < 20; round++)
        {
            for (int ci = 0; ci < 2; ci++)
            {
                const int revMode = (round + ci) % 10;
                setEffectBoth(ci, revMode, int16_t(0x3000), int16_t(0x3000));
                hal::spu2::SetCoreAttr(hal::spu2::C_EFFECT_ENABLE | ci, revMode ? 1 : 0);
                if (revMode) ref_spu2::g_cores[ci].attr |= 2;
                else ref_spu2::g_cores[ci].attr &= ~uint16_t(2);
                const uint16_t nclk = uint16_t(next() & 0x3F);
                hal::spu2::SetCoreAttr(hal::spu2::C_NOISE_CLK | ci, nclk);
                ref_spu2::g_cores[ci].noiseClock = nclk;

                setParamBoth(hal::spu2::P_MVOLL | ci, round % 4 == 0 ? uint16_t(0x8000 | (next() & 0x7FFF)) : uint16_t(0x3FFF));
                setParamBoth(hal::spu2::P_MVOLR | ci, round % 4 == 1 ? uint16_t(0x8000 | (next() & 0x7FFF)) : uint16_t(0x3FFF));

                uint32_t kon = 0, koff = 0, pmon = 0, non = 0, vml = 0, vmr = 0, vmel = 0, vmer = 0;
                for (int i = 0; i < 24; i++)
                {
                    const uint16_t ve = uint16_t((i << 1) | ci);
                    if ((next() & 3) != 0)
                    {
                        setAddrBoth(hal::spu2::VA_SSA | ve, (next() & 0x0FF0) * 16);
                        // Mix fixed, zero, and sweeping volumes
                        const uint32_t vk = next() & 7;
                        const uint16_t vl = vk == 0 ? 0 : vk == 1 ? uint16_t(0x8000 | (next() & 0x7FFF)) : uint16_t(next() & 0x3FFF);
                        const uint16_t vr = vk == 0 ? 0 : vk == 2 ? uint16_t(0x8000 | (next() & 0x7FFF)) : uint16_t(next() & 0x3FFF);
                        setParamBoth(hal::spu2::VP_VOLL | ve, vl);
                        setParamBoth(hal::spu2::VP_VOLR | ve, vr);
                        setParamBoth(hal::spu2::VP_PITCH | ve, uint16_t(next() & 0x3FFF));
                        setParamBoth(hal::spu2::VP_ADSR1 | ve, uint16_t(next() & 0xFFFF));
                        setParamBoth(hal::spu2::VP_ADSR2 | ve, uint16_t(next() & 0xFFFF));
                        kon |= 1u << i;
                    }
                    else if (next() & 1)
                        koff |= 1u << i;
                    if (i > 0 && (next() & 7) == 0) pmon |= 1u << i;
                    if ((next() & 7) == 0) non |= 1u << i;
                    if (next() & 3) vml |= 1u << i;
                    if (next() & 3) vmr |= 1u << i;
                    if (next() & 3) vmel |= 1u << i;
                    if (next() & 3) vmer |= 1u << i;
                }
                setSwitchBoth(hal::spu2::S_PMON | ci, pmon);
                setSwitchBoth(hal::spu2::S_NON | ci, non);
                setSwitchBoth(hal::spu2::S_VMIXL | ci, vml);
                setSwitchBoth(hal::spu2::S_VMIXR | ci, vmr);
                setSwitchBoth(hal::spu2::S_VMIXEL | ci, vmel);
                setSwitchBoth(hal::spu2::S_VMIXER | ci, vmer);
                setSwitchBoth(hal::spu2::S_KON | ci, kon);
                setSwitchBoth(hal::spu2::S_KOFF | ci, koff);
                // Exercise zero-envelope voices explicitly
                if (round & 1)
                    setParamBoth(hal::spu2::VP_ENVX | ((round % 24) << 1) | ci, 0);
            }

            // Vary chunk sizes across chunk boundaries (1, 17, 255, 256, 257, 512, 777)
            const uint32_t sizes[] = { 1, 17, 255, 256, 257, 513 };
            const uint32_t frames = sizes[round % 6];
            std::vector<int16_t> got(frames * 2), want(frames * 2);
            hal::spu2::Mix(got.data(), frames);
            ref_spu2::Mix(want.data(), frames);
            for (uint32_t k = 0; k < frames * 2; k++)
            {
                if (got[k] != want[k])
                {
                    fprintf(stderr, "MISMATCH clear=%d round=%d sample=%u got=%d want=%d\n", clear, round, k, got[k], want[k]);
                    return 1;
                }
            }
            for (int ci = 0; ci < 2; ci++)
            {
                assert(hal::spu2::GetSwitch(hal::spu2::S_ENDX | ci) == ref_spu2::g_cores[ci].endx);
                for (int i = 0; i < 24; i++)
                {
                    const uint16_t ve = uint16_t((i << 1) | ci);
                    const auto& rv = ref_spu2::g_cores[ci].voices[i];
                    const uint16_t wantEnv = uint16_t(rv.phase == ref_spu2::Phase::Attack && rv.env == 0 ? 1 : rv.env);
                    assert(hal::spu2::GetParam(hal::spu2::VP_ENVX | ve) == wantEnv);
                    assert(hal::spu2::GetParam(hal::spu2::VP_VOLXL | ve) == uint16_t(rv.volL.level));
                    assert(hal::spu2::GetParam(hal::spu2::VP_VOLXR | ve) == uint16_t(rv.volR.level));
                    assert(hal::spu2::GetAddr(hal::spu2::VA_NAX | ve) == rv.nax);
                }
            }
            totalFrames += frames;
        }
    }
    printf("spu2 mix: %llu stereo frames and all voice/core states match bit-for-bit\n", (unsigned long long)totalFrames);
    return 0;
}
