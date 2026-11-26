// The SPU2's voices, natively (src/hal/spu2.h). Behaviour follows the PS1 SPU it extends (ADPCM
// blocks and their loop flags, the ADSR and volume-sweep step rules), per core: 24 voices, key
// on/off masks, ENDX, pitch modulation, noise. Reverb and the cores' routing are simplified: both
// cores' dry and effect sends reach the output through their master volumes.
#include "hal/spu2.h"

#include <cstdlib>
#include "host/log.h"

#include <algorithm>
#include <cstring>
#include <mutex>
#include <vector>

namespace hal::spu2
{
namespace
{
constexpr uint32_t kRamBytes = 2u << 20;
std::mutex g_mutex;
void (*g_music)(int16_t*, uint32_t);
std::vector<uint8_t> g_ram(kRamBytes);

// A volume register: fixed (bit 15 clear: bits 0-14 are half the signed volume) or a sweep.
struct Volume
{
    uint16_t reg = 0;
    int32_t level = 0; // current, -0x8000..0x7FFF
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

// The envelope step rule shared by ADSR phases and volume sweeps.
// shift 0..31, step +7..+4 (increase) or -8..-5 (decrease); exponential changes slow down.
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
    uint32_t ssa = 0, lsa = 0, nax = 0; // byte addresses
    bool lsaSet = false;                // LSAX written since key on: the loop-start flag doesn't move it
    // playback
    Phase phase = Phase::Off;
    int32_t env = 0;
    uint32_t envWait = 0;
    uint32_t counter = 0; // 12-bit fraction
    int16_t block[28]{};
    uint32_t blockPos = 28; // next sample in block (28: decode the block at nax)
    int32_t prev1 = 0, prev2 = 0;
    int16_t hist[4]{}; // last four samples, oldest first
    int32_t out = 0;   // the last output before volume (pitch modulation source)
    int32_t peak = 0;  // GT4_SPU_LOG: the largest |output after volume| since the last log
    bool endFlag = false;
};

struct Core
{
    Voice voices[24];
    uint32_t pmon = 0, non = 0, vmixl = 0, vmixr = 0, vmixel = 0, vmixer = 0, endx = 0;
    uint16_t mmix = 0xFFF;
    Volume mvolL, mvolR;
    int16_t evolL = 0, evolR = 0, avolL = 0x7FFF, avolR = 0x7FFF, bvolL = 0x7FFF, bvolR = 0x7FFF;
    uint32_t esa = 0, eea = 0, tsa = 0, irqa = 0;
    uint16_t attr = 0;
    int noiseClock = 0;
    int32_t noiseTimer = 0;
    uint16_t noise = 1;
    // effect
    int effMode = 0;
    int16_t effDepthL = 0, effDepthR = 0;
    int effDelay = 0, effFeedback = 0;
    std::vector<int32_t> effBuf; // simple stereo feedback delay standing in for the SPU2 reverb
    uint32_t effPos = 0;
    // direct input (block transfer streams)
    std::vector<int16_t> input; // ring of stereo frames
    uint32_t inRead = 0, inCount = 0;
};
Core g_cores[2];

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
    {
        if (!v.lsaSet)
            v.lsa = v.nax & ~15u;
    }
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
    // the address of the block after this one (a loop end jumps to the loop start)
    if (flags & 1)
    {
        g_cores[coreIdx].endx |= 1u << (&v - g_cores[coreIdx].voices);
        if (flags & 2)
            v.nax = v.lsa;
        else
        {
            v.nax = v.lsa;
            v.phase = Phase::Release; // a one-shot sample ends: the voice goes silent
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
    case Phase::Off:
        v.env = 0;
        break;
    case Phase::Attack:
    {
        const bool exp = v.adsr1 & 0x8000;
        EnvStep(v.env, v.envWait, (v.adsr1 >> 10) & 0x1F, 7 - int32_t((v.adsr1 >> 8) & 3), exp, false);
        if (v.env >= 0x7FFF)
            v.phase = Phase::Decay, v.envWait = 0;
        break;
    }
    case Phase::Decay:
    {
        EnvStep(v.env, v.envWait, (v.adsr1 >> 4) & 0xF, -8, true, true); // rate D << 2: shift D, step -8
        const int32_t sl = int32_t((v.adsr1 & 0xF) + 1) * 0x800;
        if (v.env <= sl)
            v.phase = Phase::Sustain, v.envWait = 0;
        break;
    }
    case Phase::Sustain:
    {
        const bool exp = v.adsr2 & 0x8000, dec = v.adsr2 & 0x4000;
        const int32_t step = dec ? -8 + int32_t((v.adsr2 >> 6) & 3) : 7 - int32_t((v.adsr2 >> 6) & 3);
        EnvStep(v.env, v.envWait, (v.adsr2 >> 8) & 0x1F, step, exp, dec);
        break;
    }
    case Phase::Release:
        EnvStep(v.env, v.envWait, v.adsr2 & 0x1F, -8, (v.adsr2 & 0x20) != 0, true); // rate R << 2: shift R, step -8
        if (v.env <= 0)
            v.phase = Phase::Off, v.env = 0;
        break;
    }
}

void KeyOn(Core& c, uint32_t mask)
{
    for (int i = 0; i < 24; i++)
        if (mask & (1u << i))
        {
            Voice& v = c.voices[i];
            v.nax = v.ssa;
            v.blockPos = 28;
            v.prev1 = v.prev2 = 0;
            v.counter = 0;
            memset(v.hist, 0, sizeof v.hist);
            v.phase = Phase::Attack;
            v.env = 0;
            v.envWait = 0;
            v.lsaSet = false;
            c.endx &= ~(1u << i);
            // the hardware's first attack step lands a sample after the key on, long before the
            // driver reads ENVX back: SDDRV frees a playing voice whose ENVX reads 0 (and frees it
            // again when it ends, looping its free list), so the mix thread's lag must not show
            StepEnvelope(v);
            if (v.env == 0)
                v.env = 1;
        }
}

void KeyOff(Core& c, uint32_t mask)
{
    for (int i = 0; i < 24; i++)
        if ((mask & (1u << i)) && c.voices[i].phase != Phase::Off)
            c.voices[i].phase = Phase::Release, c.voices[i].envWait = 0;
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

// one 48 kHz frame of a core: dry and effect-send sums
void CoreFrame(uint32_t ci, int32_t& dryL, int32_t& dryR, int32_t& wetL, int32_t& wetR)
{
    Core& c = g_cores[ci];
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
        // pitch, modulated by the previous voice's output
        uint32_t step = std::min<uint32_t>(v.pitch, 0x3FFF);
        if (i > 0 && (c.pmon & (1u << i)))
            step = uint32_t(std::clamp<int64_t>((int64_t(step) * (0x8000 + prevOut)) >> 15, 0, 0x3FFF));
        // Catmull-Rom over the last four samples at the 12-bit fraction
        const float t = float(v.counter & 0xFFF) * (1.0f / 4096.0f);
        const float p0 = v.hist[0], p1 = v.hist[1], p2 = v.hist[2], p3 = v.hist[3];
        float s = p1 + 0.5f * t * (p2 - p0 + t * (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3 + t * (3.0f * (p1 - p2) + p3 - p0)));
        int32_t sample = int32_t(std::clamp(s, -32768.0f, 32767.0f));
        if (c.non & (1u << i))
            sample = int16_t(c.noise);
        v.counter += step;
        while (v.counter >= 0x1000)
        {
            v.counter -= 0x1000;
            v.hist[0] = v.hist[1], v.hist[1] = v.hist[2], v.hist[2] = v.hist[3];
            v.hist[3] = NextSample(v, ci);
        }
        StepEnvelope(v);
        const int32_t o = (sample * v.env) >> 15;
        v.out = o;
        prevOut = o;
        const int32_t l = (o * v.volL.level) >> 15, r = (o * v.volR.level) >> 15;
        v.peak = std::max(v.peak, std::max(std::abs(l), std::abs(r)));
        if (c.vmixl & (1u << i))
            dryL += l;
        if (c.vmixr & (1u << i))
            dryR += r;
        if (c.vmixel & (1u << i))
            wetL += l;
        if (c.vmixer & (1u << i))
            wetR += r;
    }
}
}

void SetParam(uint16_t entry, uint16_t value)
{
    std::lock_guard lock(g_mutex);
    Core& c = g_cores[entry & 1];
    if (!(entry & 0x80)) // voice parameter
    {
        Voice& v = c.voices[(entry >> 1) & 0x1F];
        switch (entry & 0xFF00)
        {
        case VP_VOLL: v.volL.Set(value); break;
        case VP_VOLR: v.volR.Set(value); break;
        case VP_PITCH: v.pitch = value; break;
        case VP_ADSR1: v.adsr1 = value; break;
        case VP_ADSR2: v.adsr2 = value; break;
        case VP_ENVX: v.env = std::min<int32_t>(value, 0x7FFF); break;
        default: break;
        }
        return;
    }
    switch (entry & ~1u)
    {
    case P_MMIX: c.mmix = value; break;
    case P_MVOLL: c.mvolL.Set(value); break;
    case P_MVOLR: c.mvolR.Set(value); break;
    case P_EVOLL: c.evolL = int16_t(value); break;
    case P_EVOLR: c.evolR = int16_t(value); break;
    case P_AVOLL: c.avolL = int16_t(value); break;
    case P_AVOLR: c.avolR = int16_t(value); break;
    case P_BVOLL: c.bvolL = int16_t(value); break;
    case P_BVOLR: c.bvolR = int16_t(value); break;
    default: break;
    }
}

uint16_t GetParam(uint16_t entry)
{
    std::lock_guard lock(g_mutex);
    Core& c = g_cores[entry & 1];
    if (!(entry & 0x80))
    {
        const Voice& v = c.voices[(entry >> 1) & 0x1F];
        switch (entry & 0xFF00)
        {
        case VP_VOLL: return v.volL.reg;
        case VP_VOLR: return v.volR.reg;
        case VP_PITCH: return v.pitch;
        case VP_ADSR1: return v.adsr1;
        case VP_ADSR2: return v.adsr2;
        // A voice keyed on but not mixed yet reads 1, not 0: the chip's attack has raised it by the
        // time pdispu2 reads the status after KON, and SDDRV frees a voice whose ENVX reads 0
        // (func_0055D890; a stale +0x14 skips its wait for the rise, which freed voices twice).
        case VP_ENVX: return uint16_t(v.phase == Phase::Attack && v.env == 0 ? 1 : v.env);
        case VP_VOLXL: return uint16_t(v.volL.level);
        case VP_VOLXR: return uint16_t(v.volR.level);
        default: return 0;
        }
    }
    switch (entry & ~1u)
    {
    case P_MMIX: return c.mmix;
    case P_MVOLL: return c.mvolL.reg;
    case P_MVOLR: return c.mvolR.reg;
    case P_MVOLXL: return uint16_t(c.mvolL.level);
    case P_MVOLXR: return uint16_t(c.mvolR.level);
    case P_EVOLL: return uint16_t(c.evolL);
    case P_EVOLR: return uint16_t(c.evolR);
    case P_AVOLL: return uint16_t(c.avolL);
    case P_AVOLR: return uint16_t(c.avolR);
    case P_BVOLL: return uint16_t(c.bvolL);
    case P_BVOLR: return uint16_t(c.bvolR);
    default: return 0;
    }
}

void SetSwitch(uint16_t entry, uint32_t value)
{
    std::lock_guard lock(g_mutex);
    Core& c = g_cores[entry & 1];
    value &= 0xFFFFFF;
    switch (entry & ~1u)
    {
    case S_PMON: c.pmon = value & ~1u; break;
    case S_NON: c.non = value; break;
    case S_KON: KeyOn(c, value); break;
    case S_KOFF: KeyOff(c, value); break;
    case S_ENDX: c.endx = value; break;
    case S_VMIXL: c.vmixl = value; break;
    case S_VMIXEL: c.vmixel = value; break;
    case S_VMIXR: c.vmixr = value; break;
    case S_VMIXER: c.vmixer = value; break;
    default: break;
    }
}

uint32_t GetSwitch(uint16_t entry)
{
    std::lock_guard lock(g_mutex);
    const Core& c = g_cores[entry & 1];
    switch (entry & ~1u)
    {
    case S_PMON: return c.pmon;
    case S_NON: return c.non;
    case S_ENDX: return c.endx;
    case S_VMIXL: return c.vmixl;
    case S_VMIXEL: return c.vmixel;
    case S_VMIXR: return c.vmixr;
    case S_VMIXER: return c.vmixer;
    default: return 0;
    }
}

void SetAddr(uint16_t entry, uint32_t addr)
{
    std::lock_guard lock(g_mutex);
    Core& c = g_cores[entry & 1];
    addr &= kRamBytes - 1;
    if ((entry & 0xFF00) >= 0x2000 && (entry & 0xC0) == 0x40) // voice address
    {
        Voice& v = c.voices[(entry >> 1) & 0x1F];
        switch (entry & 0xFFC0)
        {
        case VA_SSA: v.ssa = addr & ~15u; break;
        case VA_LSAX: v.lsa = addr & ~15u, v.lsaSet = true; break;
        case VA_NAX: v.nax = addr & ~15u, v.blockPos = 28; break;
        default: break;
        }
        return;
    }
    switch (entry & ~1u)
    {
    case A_ESA: c.esa = addr; break;
    case A_EEA: c.eea = addr; break;
    case A_TSA: c.tsa = addr; break;
    case A_IRQA: c.irqa = addr; break;
    default: break;
    }
}

uint32_t GetAddr(uint16_t entry)
{
    std::lock_guard lock(g_mutex);
    const Core& c = g_cores[entry & 1];
    if ((entry & 0xFF00) >= 0x2000 && (entry & 0xC0) == 0x40)
    {
        const Voice& v = c.voices[(entry >> 1) & 0x1F];
        switch (entry & 0xFFC0)
        {
        case VA_SSA: return v.ssa;
        case VA_LSAX: return v.lsa;
        case VA_NAX: return v.nax;
        default: return 0;
        }
    }
    switch (entry & ~1u)
    {
    case A_ESA: return c.esa;
    case A_EEA: return c.eea;
    case A_TSA: return c.tsa;
    case A_IRQA: return c.irqa;
    default: return 0;
    }
}

void SetCoreAttr(uint16_t entry, uint16_t value)
{
    std::lock_guard lock(g_mutex);
    Core& c = g_cores[entry & 1];
    const int bit = (entry >> 1) & 7;
    if ((entry & ~1u) == C_NOISE_CLK)
        c.noiseClock = value & 0x3F;
    else if (value)
        c.attr |= uint16_t(1u << bit);
    else
        c.attr &= uint16_t(~(1u << bit));
}

uint16_t GetCoreAttr(uint16_t entry)
{
    std::lock_guard lock(g_mutex);
    const Core& c = g_cores[entry & 1];
    if ((entry & ~1u) == C_NOISE_CLK)
        return uint16_t(c.noiseClock);
    return (c.attr >> ((entry >> 1) & 7)) & 1;
}

void SetEffect(int core, int mode, int16_t depthL, int16_t depthR, int delay, int feedback)
{
    std::lock_guard lock(g_mutex);
    Core& c = g_cores[core & 1];
    c.effMode = mode, c.effDepthL = depthL, c.effDepthR = depthR, c.effDelay = delay, c.effFeedback = feedback;
    // a stereo delay of 40-120 ms by mode (the SPU2 presets: room .. hall, echo/delay use 'delay')
    static const int kMs[10] = { 0, 40, 55, 70, 85, 100, 120, 110, 300, 200 };
    const int ms = (mode == 8 || mode == 9) && delay ? std::clamp(delay * 4, 20, 500) : kMs[std::clamp(mode, 0, 9)];
    c.effBuf.assign(size_t(48 * std::max(ms, 1)) * 2, 0);
    c.effPos = 0;
}

void WriteRam(uint32_t addr, const void* src, uint32_t bytes)
{
    std::lock_guard lock(g_mutex);
    const uint8_t* s = static_cast<const uint8_t*>(src);
    for (uint32_t i = 0; i < bytes; i++)
        g_ram[(addr + i) & (kRamBytes - 1)] = s[i];
}

void ReadRam(uint32_t addr, void* dst, uint32_t bytes)
{
    std::lock_guard lock(g_mutex);
    uint8_t* d = static_cast<uint8_t*>(dst);
    for (uint32_t i = 0; i < bytes; i++)
        d[i] = g_ram[(addr + i) & (kRamBytes - 1)];
}

void QueueInput(int core, const int16_t* frames, uint32_t count)
{
    std::lock_guard lock(g_mutex);
    Core& c = g_cores[core & 1];
    if (c.input.empty())
        c.input.assign(48000 * 2 * 2, 0); // 2 s of stereo
    const uint32_t cap = uint32_t(c.input.size() / 2);
    for (uint32_t i = 0; i < count && c.inCount < cap; i++, c.inCount++)
    {
        const uint32_t w = (c.inRead + c.inCount) % cap;
        c.input[w * 2] = frames[i * 2], c.input[w * 2 + 1] = frames[i * 2 + 1];
    }
}

uint32_t InputQueued(int core)
{
    std::lock_guard lock(g_mutex);
    return g_cores[core & 1].inCount;
}

// GT4_SPU_LOG=1: every 2 s of output, the voices that are sounding
int32_t g_peak[2][3]; // GT4_SPU_LOG: per core, the largest |voices|, |effect return|, |input| since the last log

void LogVoices()
{
    for (int ci = 0; ci < 2; ci++)
        Log("spu2: core %d peaks voices %d effect %d input %d (mvol %d/%d) vmix %06X/%06X wet %06X/%06X attr %04X", ci, g_peak[ci][0], g_peak[ci][1], g_peak[ci][2], g_cores[ci].mvolL.level, g_cores[ci].mvolR.level, g_cores[ci].vmixl, g_cores[ci].vmixr, g_cores[ci].vmixel, g_cores[ci].vmixer, g_cores[ci].attr);
    memset(g_peak, 0, sizeof g_peak);
    for (uint32_t ci = 0; ci < 2; ci++)
    {
        Core& c = g_cores[ci];
        for (int i = 0; i < 24; i++)
        {
            Voice& v = c.voices[i];
            const int32_t peak = v.peak;
            v.peak = 0;
            if (v.phase == Phase::Off && peak == 0)
                continue;
            Log("spu2: c%u v%02d peak %5d ph%d env %04X pitch %04X vol %04X/%04X ssa %06X lsa %06X nax %06X adsr %04X/%04X%s%s", ci, i, peak, int(v.phase), v.env,
                v.pitch, v.volL.reg, v.volR.reg, v.ssa, v.lsa, v.nax, v.adsr1, v.adsr2, (c.non >> i) & 1 ? " noise" : "", (c.pmon >> i) & 1 ? " pmod" : "");
        }
    }
}

void Mix(int16_t* out, uint32_t frames)
{
    std::lock_guard lock(g_mutex);
    static const bool logVoices = getenv("GT4_SPU_LOG") != nullptr;
    static uint32_t logAt = 0;
    if (logVoices && (logAt += frames) >= 96000)
        logAt = 0, LogVoices();
    static std::vector<int16_t> music;
    if (g_music)
        music.resize(size_t(frames) * 2), g_music(music.data(), frames);
    for (uint32_t f = 0; f < frames; f++)
    {
        int32_t L = g_music ? music[f * 2] : 0, R = g_music ? music[f * 2 + 1] : 0;
        for (uint32_t ci = 0; ci < 2; ci++)
        {
            Core& c = g_cores[ci];
            int32_t dryL = 0, dryR = 0, wetL = 0, wetR = 0;
            CoreFrame(ci, dryL, dryR, wetL, wetR);
            if (logVoices)
                g_peak[ci][0] = std::max(g_peak[ci][0], std::max(std::abs(dryL), std::abs(dryR)));
            if (c.inCount)
            {
                const uint32_t cap = uint32_t(c.input.size() / 2);
                if (logVoices)
                    g_peak[ci][2] = std::max<int32_t>(g_peak[ci][2], std::abs(int32_t(c.input[c.inRead * 2])));
                dryL += (c.input[c.inRead * 2] * c.avolL) >> 15;
                dryR += (c.input[c.inRead * 2 + 1] * c.avolR) >> 15;
                c.inRead = (c.inRead + 1) % cap, c.inCount--;
            }
            if ((c.attr & (1u << 1)) && !c.effBuf.empty()) // effect enabled
            {
                const uint32_t n = uint32_t(c.effBuf.size() / 2);
                int32_t& bl = c.effBuf[c.effPos * 2];
                int32_t& br = c.effBuf[c.effPos * 2 + 1];
                const int32_t el = bl, er = br;
                bl = wetL + (el * 3 >> 3) + (er >> 3), br = wetR + (er * 3 >> 3) + (el >> 3);
                c.effPos = (c.effPos + 1) % n;
                const int32_t dl = c.effDepthL ? c.effDepthL : c.evolL, dr = c.effDepthR ? c.effDepthR : c.evolR;
                if (logVoices)
                    g_peak[ci][1] = std::max(g_peak[ci][1], std::abs((el * dl) >> 15));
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
}
void hal::spu2::SetMusic(void (*pull)(int16_t* out, uint32_t frames))
{
    std::lock_guard lock(g_mutex);
    g_music = pull;
}
