// Standalone self-test for src/hal/ipu_core.cpp.
// clang++ -std=c++17 -O2 src/hal/ipu_core.cpp tools/ipu_core_test.cpp -I src -o ipu_core_test.exe
#include "hal/ipu_core.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>
#include <string>
#include <algorithm>

using namespace hal::ipu;

static int g_fail = 0;
#define CHECK(c, ...) do { if (!(c)) { g_fail++; std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

struct BitWriter {
    std::vector<uint8_t> b;
    int nbits = 0;
    void Put(uint32_t v, int n) {
        for (int i = n - 1; i >= 0; i--) {
            if ((nbits & 7) == 0) b.push_back(0);
            if ((v >> i) & 1) b.back() |= uint8_t(0x80 >> (nbits & 7));
            nbits++;
        }
    }
    void Code(const char* s) { for (; *s; s++) if (*s == '0' || *s == '1') Put(uint32_t(*s - '0'), 1); }
    void PadQword(uint8_t fill) { while (b.size() % 16) b.push_back(fill); nbits = int(b.size()) * 8; }
};

struct Harness {
    std::vector<uint8_t> in;
    size_t pos = 0;
    std::vector<uint8_t> out;
    Core core{[this](uint8_t q[16]) {
                  if (pos + 16 > in.size()) return false;
                  std::memcpy(q, &in[pos], 16); pos += 16; return true;
              },
              [this](const uint8_t q[16]) { out.insert(out.end(), q, q + 16); }};
};

// ---- (1) IDCT vs double reference, IEEE-1180 style --------------------------------------------
static double C(int u) { return u ? 1.0 : 1.0 / std::sqrt(2.0); }
static const double PI = 3.14159265358979323846;

static void RefFdct(const int in[64], int out[64]) {
    for (int v = 0; v < 8; v++)
        for (int u = 0; u < 8; u++) {
            double s = 0;
            for (int y = 0; y < 8; y++)
                for (int x = 0; x < 8; x++)
                    s += in[y * 8 + x] * std::cos((2 * x + 1) * u * PI / 16) * std::cos((2 * y + 1) * v * PI / 16);
            int r = int(std::floor(0.25 * C(u) * C(v) * s + 0.5));
            out[v * 8 + u] = r < -2048 ? -2048 : r > 2047 ? 2047 : r;
        }
}
static void RefIdct(const int in[64], int out[64]) {
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            double s = 0;
            for (int v = 0; v < 8; v++)
                for (int u = 0; u < 8; u++)
                    s += C(u) * C(v) * in[v * 8 + u] * std::cos((2 * x + 1) * u * PI / 16) * std::cos((2 * y + 1) * v * PI / 16);
            int r = int(std::floor(s / 4 + 0.5));
            out[y * 8 + x] = r < -256 ? -256 : r > 255 ? 255 : r;
        }
}

static void TestIdct() {
    struct R { int lo, hi; } ranges[] = {{-256, 255}, {-5, 5}, {-300, 300}};
    std::mt19937 rng(1180);
    for (auto rg : ranges)
        for (int sign = 1; sign >= -1; sign -= 2) {
            const int N = 10000;
            double err[64] = {}, sq[64] = {};
            int peak = 0;
            std::uniform_int_distribution<int> d(rg.lo, rg.hi);
            for (int n = 0; n < N; n++) {
                int px[64], F[64], ref[64];
                for (int i = 0; i < 64; i++) px[i] = d(rng) * sign;
                RefFdct(px, F);
                RefIdct(F, ref);
                int16_t blk[64];
                for (int i = 0; i < 64; i++) blk[i] = int16_t(F[i]);
                Idct8x8(blk);
                for (int i = 0; i < 64; i++) {
                    int e = blk[i] - ref[i];
                    if (std::abs(e) > peak) peak = std::abs(e);
                    err[i] += e; sq[i] += e * e;
                }
            }
            double maxMse = 0, maxMe = 0, omse = 0, ome = 0;
            for (int i = 0; i < 64; i++) {
                maxMse = std::fmax(maxMse, sq[i] / N);
                maxMe = std::fmax(maxMe, std::fabs(err[i] / N));
                omse += sq[i]; ome += err[i];
            }
            omse /= 64.0 * N; ome /= 64.0 * N;
            std::printf("IDCT [%d,%d]x%d: peak %d, pmse %.4f, omse %.5f, pme %.4f, ome %.5f\n",
                        rg.lo, rg.hi, sign, peak, maxMse, omse, maxMe, std::fabs(ome));
            CHECK(peak <= 1 && maxMse <= 0.06 && omse <= 0.02 && maxMe <= 0.015 && std::fabs(ome) <= 0.0015,
                  "IEEE-1180 bounds exceeded");
        }
    int16_t z[64] = {};
    Idct8x8(z);
    bool zero = true;
    for (int i = 0; i < 64; i++) zero &= z[i] == 0;
    CHECK(zero, "zero block not zero");
}

// ---- (2) VDEC round trips -------------------------------------------------------------------
struct Sym { const char* code; int value; };
static const Sym kMbai[] = {
    {"1",1},{"011",2},{"010",3},{"0011",4},{"0010",5},{"00011",6},{"00010",7},{"0000111",8},
    {"0000110",9},{"00001011",10},{"00001010",11},{"00001001",12},{"00001000",13},{"00000111",14},
    {"00000110",15},{"0000010111",16},{"0000010110",17},{"0000010101",18},{"0000010100",19},
    {"0000010011",20},{"0000010010",21},{"00000100011",22},{"00000100010",23},{"00000100001",24},
    {"00000100000",25},{"00000011111",26},{"00000011110",27},{"00000011101",28},{"00000011100",29},
    {"00000011011",30},{"00000011010",31},{"00000011001",32},{"00000011000",33},{"00000001000",0x23}};
static const Sym kMbP[] = {{"1",0x0A},{"01",0x02},{"001",0x08},{"00011",0x01},{"00010",0x1A},
                           {"00001",0x12},{"000001",0x11}};
static const Sym kMbB[] = {{"10",0x0C},{"11",0x0E},{"010",0x04},{"011",0x06},{"0010",0x08},{"0011",0x0A},
                           {"00011",0x01},{"00010",0x1E},{"000011",0x1A},{"000010",0x16},{"000001",0x11}};
static const Sym kMbI[] = {{"1",0x01},{"01",0x11}};
static const char* kMotion[] = {"1","01","001","0001","000011","0000101","0000100","0000011",
    "000001011","000001010","000001001","0000010001","0000010000","0000001111","0000001110",
    "0000001101","0000001100"};
static const Sym kDmv[] = {{"0",0},{"10",1},{"11",-1}};

static int CodeLen(const char* s) { int n = 0; for (; *s; s++) n++; return n; }

static void RunVdec(const char* name, const Sym* syms, int n, int tbl, int pct) {
    Harness h;
    BitWriter w;
    for (int i = 0; i < n; i++) w.Code(syms[i].code);
    w.Put(0xFFFFFFFF, 32);
    w.PadQword(0xFF);
    h.in = w.b;
    h.core.SetCtrl(uint32_t(pct) << 24);
    int ok = 0;
    for (int i = 0; i < n; i++) {
        uint32_t r = h.core.Execute((3u << 28) | (uint32_t(tbl) << 26));
        int v = int16_t(r & 0xFFFF), len = int(r >> 16);
        if (v == syms[i].value && len == CodeLen(syms[i].code) && !(h.core.ctrlBits() & (1u << 14))) ok++;
        else CHECK(false, "%s sym %d: got v=%d len=%d want v=%d len=%d", name, i, v, len, syms[i].value, CodeLen(syms[i].code));
    }
    std::printf("VDEC %-8s %d/%d symbols round-tripped\n", name, ok, n);
}

static void TestVdec() {
    RunVdec("MBAI", kMbai, int(sizeof kMbai / sizeof kMbai[0]), 0, 1);
    RunVdec("MBTYPE-I", kMbI, 2, 1, 1);
    RunVdec("MBTYPE-P", kMbP, 7, 1, 2);
    RunVdec("MBTYPE-B", kMbB, 11, 1, 3);
    RunVdec("DMV", kDmv, 3, 3, 1);
    // motion_code -16..16 with sign bit
    static std::vector<std::string> codes;
    std::vector<Sym> ms;
    for (int v = -16; v <= 16; v++) {
        std::string c = kMotion[std::abs(v)];
        if (v) c += v < 0 ? "1" : "0";
        codes.push_back(c);
    }
    for (int v = -16; v <= 16; v++) ms.push_back({codes[size_t(v + 16)].c_str(), v});
    RunVdec("MOTION", ms.data(), int(ms.size()), 2, 1);
}

// ---- (3) BDEC intra macroblock ---------------------------------------------------------------
static void TestBdec() {
    Harness h;
    BitWriter w;
    // SETIQ intra: flat 16
    for (int i = 0; i < 64; i++) w.Put(16, 8);
    w.PadQword(0);
    // Y0: dc size 4 ("110"), diff +8 ("1000"); AC run0 level2 ("0100" s=0); EOB "10"
    w.Code("110"); w.Put(8, 4); w.Code("0100 0"); w.Code("10");
    // Y1: dc size 3 ("101"), diff -5 -> bits 010; EOB
    w.Code("101"); w.Code("010"); w.Code("10");
    // Y2, Y3: dc size 0; EOB.  Cb, Cr: chroma size 0 ("00"); EOB
    w.Code("100 10"); w.Code("100 10"); w.Code("00 10"); w.Code("00 10");
    w.Put(0xFFFFFFFF, 32);
    w.PadQword(0xFF);
    h.in = w.b;
    h.core.SetCtrl(0);  // IDP 0, zigzag, B.14, linear q, MPEG-2
    h.core.Execute(5u << 28);
    // BDEC MBI=1 DCR=1 DT=0 QSC=8
    h.core.Execute((2u << 28) | (1u << 27) | (1u << 26) | (8u << 16));
    CHECK(h.out.size() == 768, "BDEC output %zu bytes", h.out.size());
    if (h.out.size() != 768) return;
    int16_t got[384];
    std::memcpy(got, h.out.data(), 768);

    auto expect = [](int dc, int ac1) {  // F as the decoder builds it, incl. mismatch control
        int F[64] = {};
        F[0] = dc * 8;
        F[1] = (ac1 * 16 * 16) / 16;
        int sum = F[0] + F[1];
        if (!(sum & 1)) F[63] ^= 1;
        std::vector<int> r(64);
        RefIdct(F, r.data());
        return r;
    };
    std::vector<int> exp[6] = {expect(136, 2), expect(131, 0), expect(131, 0), expect(131, 0),
                               expect(128, 0), expect(128, 0)};
    int mism = 0;
    for (int b = 0; b < 4; b++)
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++) {
                int g = got[((b >> 1) * 8 + y) * 16 + (b & 1) * 8 + x];
                if (g != exp[b][size_t(y * 8 + x)]) mism++;
            }
    for (int b = 4; b < 6; b++)
        for (int i = 0; i < 64; i++)
            if (got[256 + (b - 4) * 64 + i] != exp[b][size_t(i)]) mism++;
    std::printf("BDEC intra MB: Y0[0]=%d Y0[7]=%d Y1[0]=%d Cb[0]=%d, %d mismatches\n", got[0], got[7], got[8], got[256], mism);
    CHECK(mism == 0, "BDEC coefficient mismatch");
    CHECK(!(h.core.ctrlBits() & (1u << 14)), "ECD set");
}

// ---- (4) CSC ------------------------------------------------------------------------------
static void TestCsc() {
    struct T { int y, cb, cr; } cases[] = {{235,128,128},{16,128,128},{126,128,128},{81,90,240},{145,54,34},{41,240,110}};
    for (auto c : cases) {
        Harness h;
        h.in.resize(384);
        std::memset(h.in.data(), c.y, 256);
        std::memset(h.in.data() + 256, c.cb, 64);
        std::memset(h.in.data() + 320, c.cr, 64);
        h.core.Execute(9u << 28);  // SETTH 0,0
        h.core.Execute((7u << 28) | 1);
        CHECK(h.out.size() == 1024, "CSC size");
        if (h.out.size() != 1024) continue;
        double Y = 1.164 * (c.y - 16), cb = c.cb - 128, cr = c.cr - 128;
        double ref[3] = {Y + 1.596 * cr, Y - 0.813 * cr - 0.391 * cb, Y + 2.018 * cb};
        int maxd = 0;
        for (int k = 0; k < 3; k++) {
            int r = int(std::lround(std::fmin(255, std::fmax(0, ref[k]))));
            maxd = std::max(maxd, std::abs(r - h.out[size_t(k)]));
        }
        std::printf("CSC Y%3d Cb%3d Cr%3d -> RGBA %3d %3d %3d %02X (max dev %d)\n", c.y, c.cb, c.cr,
                    h.out[0], h.out[1], h.out[2], h.out[3], maxd);
        CHECK(maxd <= 1 && h.out[3] == 0x80, "CSC mismatch");
    }
    // Threshold alpha: black under TH0 -> 0
    Harness h;
    h.in.resize(384);
    std::memset(h.in.data(), 16, 256);
    std::memset(h.in.data() + 256, 128, 128);
    h.core.Execute((9u << 28) | 1 | (0x10u << 16));
    h.core.Execute((7u << 28) | (1u << 27) | 1);  // RGB16
    CHECK(h.out.size() == 512 && h.out[0] == 0 && h.out[1] == 0, "CSC TH0 / RGB16");
}

int main() {
    TestIdct();
    TestVdec();
    TestBdec();
    TestCsc();
    std::printf(g_fail ? "%d FAILURES\n" : "ALL PASSED\n", g_fail);
    return g_fail ? 1 : 0;
}
