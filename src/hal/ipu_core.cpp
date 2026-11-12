// PS2 IPU computational core. Tables are the ISO/IEC 13818-2 Annex B VLCs; everything else is
// written from the PS2 IPU documentation. See ipu_core.h for the bitstream model.
#include <cstdlib>
#include <intrin.h>
#include "hal/ipu_core.h"

#include <cmath>
#include <cstring>
#include <utility>

namespace hal::ipu {

struct VlcTable {
    int maxLen = 0;
    std::vector<int32_t> lut;  // (value << 8) | len, len 0 = invalid
    // the codes of up to 8 bits (nearly all that occur), by the next 8 bits: the full table of a
    // 16-bit code is 256 KB, a cache miss for most lookups
    int32_t shortLut[256] = {};
};

namespace {

constexpr int kNoMatch = -1000;
constexpr int kEob = -1, kEsc = -2;
constexpr int Rl(int run, int level) { return (run << 6) | level; }

struct Code { const char* bits; int value; };

VlcTable Build(const Code* codes, size_t n) {
    VlcTable t;
    for (size_t i = 0; i < n; i++) {
        int len = 0;
        for (const char* p = codes[i].bits; *p; p++) len += (*p == '0' || *p == '1');
        if (len > t.maxLen) t.maxLen = len;
    }
    t.lut.assign(size_t(1) << t.maxLen, 0);
    for (size_t i = 0; i < n; i++) {
        uint32_t c = 0; int len = 0;
        for (const char* p = codes[i].bits; *p; p++)
            if (*p == '0' || *p == '1') { c = (c << 1) | uint32_t(*p - '0'); len++; }
        int shift = t.maxLen - len;
        for (uint32_t k = 0; k < (1u << shift); k++)
            t.lut[(c << shift) | k] = (codes[i].value * 256) | len;
    }
    if (t.maxLen > 8)
        for (uint32_t i = 0; i < 256; i++) {
            const int32_t e = t.lut[i << (t.maxLen - 8)];
            if ((e & 0xFF) && (e & 0xFF) <= 8) t.shortLut[i] = e;
        }
    return t;
}

// B.1 macroblock_address_increment. Escape/stuffing report 0x23/0x22 (hardware value unverified).
const Code kMbai[] = {
    {"1",1},{"011",2},{"010",3},{"0011",4},{"0010",5},{"00011",6},{"00010",7},
    {"0000111",8},{"0000110",9},{"00001011",10},{"00001010",11},{"00001001",12},{"00001000",13},
    {"00000111",14},{"00000110",15},{"0000010111",16},{"0000010110",17},{"0000010101",18},
    {"0000010100",19},{"0000010011",20},{"0000010010",21},{"00000100011",22},{"00000100010",23},
    {"00000100001",24},{"00000100000",25},{"00000011111",26},{"00000011110",27},{"00000011101",28},
    {"00000011100",29},{"00000011011",30},{"00000011010",31},{"00000011001",32},{"00000011000",33},
    {"00000001000",0x23},{"00000001111",0x22},
};
// B.2-B.4 macroblock_type; value bits: quant 0x10, mf 0x08, mb 0x04, pattern 0x02, intra 0x01.
const Code kMbI[] = {{"1",0x01},{"01",0x11}};
const Code kMbP[] = {{"1",0x0A},{"01",0x02},{"001",0x08},{"00011",0x01},{"00010",0x1A},
                     {"00001",0x12},{"000001",0x11}};
const Code kMbB[] = {{"10",0x0C},{"11",0x0E},{"010",0x04},{"011",0x06},{"0010",0x08},{"0011",0x0A},
                     {"00011",0x01},{"00010",0x1E},{"000011",0x1A},{"000010",0x16},{"000001",0x11}};
const Code kMbD[] = {{"1",0x01}};
// B.9 coded_block_pattern (bit5 = Y0 ... bit0 = Cr)
const Code kCbp[] = {
    {"111",60},{"1101",4},{"1100",8},{"1011",16},{"1010",32},{"10011",12},{"10010",48},{"10001",20},
    {"10000",40},{"01111",28},{"01110",44},{"01101",52},{"01100",56},{"01011",1},{"01010",61},
    {"01001",2},{"01000",62},{"001111",24},{"001110",36},{"001101",3},{"001100",63},
    {"0010111",5},{"0010110",9},{"0010101",17},{"0010100",33},{"0010011",6},{"0010010",10},
    {"0010001",18},{"0010000",34},{"00011111",7},{"00011110",11},{"00011101",19},{"00011100",35},
    {"00011011",13},{"00011010",49},{"00011001",21},{"00011000",41},{"00010111",14},{"00010110",50},
    {"00010101",22},{"00010100",42},{"00010011",15},{"00010010",51},{"00010001",23},{"00010000",43},
    {"00001111",25},{"00001110",37},{"00001101",26},{"00001100",38},{"00001011",29},{"00001010",45},
    {"00001001",53},{"00001000",57},{"00000111",30},{"00000110",46},{"00000101",54},{"00000100",58},
    {"000000111",31},{"000000110",47},{"000000101",55},{"000000100",59},{"000000011",27},
    {"000000010",39},{"000000001",0},
};
// B.10 motion_code magnitude (sign bit follows unless 0)
const Code kMotion[] = {
    {"1",0},{"01",1},{"001",2},{"0001",3},{"000011",4},{"0000101",5},{"0000100",6},{"0000011",7},
    {"000001011",8},{"000001010",9},{"000001001",10},{"0000010001",11},{"0000010000",12},
    {"0000001111",13},{"0000001110",14},{"0000001101",15},{"0000001100",16},
};
const Code kDmv[] = {{"0",0},{"10",1},{"11",-1}};
// B.12/B.13 dct_dc_size
const Code kDcLum[] = {{"100",0},{"00",1},{"01",2},{"101",3},{"110",4},{"1110",5},{"11110",6},
                       {"111110",7},{"1111110",8},{"11111110",9},{"111111110",10},{"111111111",11}};
const Code kDcChr[] = {{"00",0},{"01",1},{"10",2},{"110",3},{"1110",4},{"11110",5},{"111110",6},
                       {"1111110",7},{"11111110",8},{"111111110",9},{"1111111110",10},{"1111111111",11}};

// Long DCT codes shared by B.14 and B.15 (sign bit excluded).
#define DCT_LONG \
    {"0000 0001 1101",Rl(0,8)},{"0000 0001 1000",Rl(0,9)},{"0000 0001 0011",Rl(0,10)}, \
    {"0000 0001 0000",Rl(0,11)},{"0000 0001 1011",Rl(1,5)},{"0000 0001 0100",Rl(2,4)}, \
    {"0000 0001 1100",Rl(3,3)},{"0000 0001 0010",Rl(4,3)},{"0000 0001 1110",Rl(6,2)}, \
    {"0000 0001 0101",Rl(7,2)},{"0000 0001 0001",Rl(8,2)},{"0000 0001 1111",Rl(17,1)}, \
    {"0000 0001 1010",Rl(18,1)},{"0000 0001 1001",Rl(19,1)},{"0000 0001 0111",Rl(20,1)}, \
    {"0000 0001 0110",Rl(21,1)}, \
    {"0000 0000 1101 0",Rl(0,12)},{"0000 0000 1100 1",Rl(0,13)},{"0000 0000 1100 0",Rl(0,14)}, \
    {"0000 0000 1011 1",Rl(0,15)},{"0000 0000 1011 0",Rl(1,6)},{"0000 0000 1010 1",Rl(1,7)}, \
    {"0000 0000 1010 0",Rl(2,5)},{"0000 0000 1001 1",Rl(3,4)},{"0000 0000 1001 0",Rl(5,3)}, \
    {"0000 0000 1000 1",Rl(9,2)},{"0000 0000 1000 0",Rl(10,2)},{"0000 0000 1111 1",Rl(22,1)}, \
    {"0000 0000 1111 0",Rl(23,1)},{"0000 0000 1110 1",Rl(24,1)},{"0000 0000 1110 0",Rl(25,1)}, \
    {"0000 0000 1101 1",Rl(26,1)}, \
    {"0000 0000 0111 11",Rl(0,16)},{"0000 0000 0111 10",Rl(0,17)},{"0000 0000 0111 01",Rl(0,18)}, \
    {"0000 0000 0111 00",Rl(0,19)},{"0000 0000 0110 11",Rl(0,20)},{"0000 0000 0110 10",Rl(0,21)}, \
    {"0000 0000 0110 01",Rl(0,22)},{"0000 0000 0110 00",Rl(0,23)},{"0000 0000 0101 11",Rl(0,24)}, \
    {"0000 0000 0101 10",Rl(0,25)},{"0000 0000 0101 01",Rl(0,26)},{"0000 0000 0101 00",Rl(0,27)}, \
    {"0000 0000 0100 11",Rl(0,28)},{"0000 0000 0100 10",Rl(0,29)},{"0000 0000 0100 01",Rl(0,30)}, \
    {"0000 0000 0100 00",Rl(0,31)}, \
    {"0000 0000 0011 000",Rl(0,32)},{"0000 0000 0010 111",Rl(0,33)},{"0000 0000 0010 110",Rl(0,34)}, \
    {"0000 0000 0010 101",Rl(0,35)},{"0000 0000 0010 100",Rl(0,36)},{"0000 0000 0010 011",Rl(0,37)}, \
    {"0000 0000 0010 010",Rl(0,38)},{"0000 0000 0010 001",Rl(0,39)},{"0000 0000 0010 000",Rl(0,40)}, \
    {"0000 0000 0011 111",Rl(1,8)},{"0000 0000 0011 110",Rl(1,9)},{"0000 0000 0011 101",Rl(1,10)}, \
    {"0000 0000 0011 100",Rl(1,11)},{"0000 0000 0011 011",Rl(1,12)},{"0000 0000 0011 010",Rl(1,13)}, \
    {"0000 0000 0011 001",Rl(1,14)}, \
    {"0000 0000 0001 0011",Rl(1,15)},{"0000 0000 0001 0010",Rl(1,16)},{"0000 0000 0001 0001",Rl(1,17)}, \
    {"0000 0000 0001 0000",Rl(1,18)},{"0000 0000 0001 0100",Rl(6,3)},{"0000 0000 0001 1010",Rl(11,2)}, \
    {"0000 0000 0001 1001",Rl(12,2)},{"0000 0000 0001 1000",Rl(13,2)},{"0000 0000 0001 0111",Rl(14,2)}, \
    {"0000 0000 0001 0110",Rl(15,2)},{"0000 0000 0001 0101",Rl(16,2)},{"0000 0000 0001 1111",Rl(27,1)}, \
    {"0000 0000 0001 1110",Rl(28,1)},{"0000 0000 0001 1101",Rl(29,1)},{"0000 0000 0001 1100",Rl(30,1)}, \
    {"0000 0000 0001 1011",Rl(31,1)}

// B.14. "11" is (0,1) for non-first coefficients; the first-coefficient "1s" form is handled in code.
const Code kDct0[] = {
    {"10",kEob},{"11",Rl(0,1)},{"011",Rl(1,1)},{"0100",Rl(0,2)},{"0101",Rl(2,1)},{"00101",Rl(0,3)},
    {"00111",Rl(3,1)},{"00110",Rl(4,1)},{"000110",Rl(1,2)},{"000111",Rl(5,1)},{"000101",Rl(6,1)},
    {"000100",Rl(7,1)},{"0000110",Rl(0,4)},{"0000100",Rl(2,2)},{"0000111",Rl(8,1)},{"0000101",Rl(9,1)},
    {"000001",kEsc},{"00100110",Rl(0,5)},{"00100001",Rl(0,6)},{"00100101",Rl(1,3)},{"00100100",Rl(3,2)},
    {"00100111",Rl(10,1)},{"00100011",Rl(11,1)},{"00100010",Rl(12,1)},{"00100000",Rl(13,1)},
    {"0000001010",Rl(0,7)},{"0000001100",Rl(1,4)},{"0000001011",Rl(2,3)},{"0000001111",Rl(4,2)},
    {"0000001001",Rl(5,2)},{"0000001110",Rl(14,1)},{"0000001101",Rl(15,1)},{"0000001000",Rl(16,1)},
    DCT_LONG
};
// B.15 (intra_vlc_format = 1)
const Code kDct1[] = {
    {"0110",kEob},{"10",Rl(0,1)},{"010",Rl(1,1)},{"110",Rl(0,2)},{"00101",Rl(2,1)},{"0111",Rl(0,3)},
    {"00111",Rl(3,1)},{"000110",Rl(4,1)},{"00110",Rl(1,2)},{"000111",Rl(5,1)},{"0000110",Rl(6,1)},
    {"0000100",Rl(7,1)},{"11100",Rl(0,4)},{"0000111",Rl(2,2)},{"0000101",Rl(8,1)},{"1111000",Rl(9,1)},
    {"000001",kEsc},{"11101",Rl(0,5)},{"000101",Rl(0,6)},{"1111001",Rl(1,3)},{"00100110",Rl(3,2)},
    {"1111010",Rl(10,1)},{"00100001",Rl(11,1)},{"00100101",Rl(12,1)},{"00100100",Rl(13,1)},
    {"000100",Rl(0,7)},{"00100111",Rl(1,4)},{"11111100",Rl(2,3)},{"11111101",Rl(4,2)},
    {"000000100",Rl(5,2)},{"000000101",Rl(14,1)},{"000000111",Rl(15,1)},{"0000001101",Rl(16,1)},
    {"1111011",Rl(0,8)},{"1111100",Rl(0,9)},{"00100011",Rl(0,10)},{"00100010",Rl(0,11)},
    {"00100000",Rl(1,5)},{"0000001100",Rl(2,4)},{"11111010",Rl(0,12)},{"11111011",Rl(0,13)},
    {"11111110",Rl(0,14)},{"11111111",Rl(0,15)},
    // DCT_LONG minus the codes B.15 reassigns to shorter forms
    {"0000 0001 1100",Rl(3,3)},{"0000 0001 0010",Rl(4,3)},{"0000 0001 1110",Rl(6,2)},
    {"0000 0001 0101",Rl(7,2)},{"0000 0001 0001",Rl(8,2)},{"0000 0001 1111",Rl(17,1)},
    {"0000 0001 1010",Rl(18,1)},{"0000 0001 1001",Rl(19,1)},{"0000 0001 0111",Rl(20,1)},
    {"0000 0001 0110",Rl(21,1)},
    {"0000 0000 1011 0",Rl(1,6)},{"0000 0000 1010 1",Rl(1,7)},{"0000 0000 1010 0",Rl(2,5)},
    {"0000 0000 1001 1",Rl(3,4)},{"0000 0000 1001 0",Rl(5,3)},{"0000 0000 1000 1",Rl(9,2)},
    {"0000 0000 1000 0",Rl(10,2)},{"0000 0000 1111 1",Rl(22,1)},{"0000 0000 1111 0",Rl(23,1)},
    {"0000 0000 1110 1",Rl(24,1)},{"0000 0000 1110 0",Rl(25,1)},{"0000 0000 1101 1",Rl(26,1)},
    {"0000 0000 0111 11",Rl(0,16)},{"0000 0000 0111 10",Rl(0,17)},{"0000 0000 0111 01",Rl(0,18)},
    {"0000 0000 0111 00",Rl(0,19)},{"0000 0000 0110 11",Rl(0,20)},{"0000 0000 0110 10",Rl(0,21)},
    {"0000 0000 0110 01",Rl(0,22)},{"0000 0000 0110 00",Rl(0,23)},{"0000 0000 0101 11",Rl(0,24)},
    {"0000 0000 0101 10",Rl(0,25)},{"0000 0000 0101 01",Rl(0,26)},{"0000 0000 0101 00",Rl(0,27)},
    {"0000 0000 0100 11",Rl(0,28)},{"0000 0000 0100 10",Rl(0,29)},{"0000 0000 0100 01",Rl(0,30)},
    {"0000 0000 0100 00",Rl(0,31)},
    {"0000 0000 0011 000",Rl(0,32)},{"0000 0000 0010 111",Rl(0,33)},{"0000 0000 0010 110",Rl(0,34)},
    {"0000 0000 0010 101",Rl(0,35)},{"0000 0000 0010 100",Rl(0,36)},{"0000 0000 0010 011",Rl(0,37)},
    {"0000 0000 0010 010",Rl(0,38)},{"0000 0000 0010 001",Rl(0,39)},{"0000 0000 0010 000",Rl(0,40)},
    {"0000 0000 0011 111",Rl(1,8)},{"0000 0000 0011 110",Rl(1,9)},{"0000 0000 0011 101",Rl(1,10)},
    {"0000 0000 0011 100",Rl(1,11)},{"0000 0000 0011 011",Rl(1,12)},{"0000 0000 0011 010",Rl(1,13)},
    {"0000 0000 0011 001",Rl(1,14)},
    {"0000 0000 0001 0011",Rl(1,15)},{"0000 0000 0001 0010",Rl(1,16)},{"0000 0000 0001 0001",Rl(1,17)},
    {"0000 0000 0001 0000",Rl(1,18)},{"0000 0000 0001 0100",Rl(6,3)},{"0000 0000 0001 1010",Rl(11,2)},
    {"0000 0000 0001 1001",Rl(12,2)},{"0000 0000 0001 1000",Rl(13,2)},{"0000 0000 0001 0111",Rl(14,2)},
    {"0000 0000 0001 0110",Rl(15,2)},{"0000 0000 0001 0101",Rl(16,2)},{"0000 0000 0001 1111",Rl(27,1)},
    {"0000 0000 0001 1110",Rl(28,1)},{"0000 0000 0001 1101",Rl(29,1)},{"0000 0000 0001 1100",Rl(30,1)},
    {"0000 0000 0001 1011",Rl(31,1)},
};
#undef DCT_LONG

#define N(a) (sizeof(a) / sizeof(a[0]))

struct Tables {
    VlcTable mbai = Build(kMbai, N(kMbai));
    VlcTable mbI = Build(kMbI, N(kMbI)), mbP = Build(kMbP, N(kMbP)), mbB = Build(kMbB, N(kMbB)),
             mbD = Build(kMbD, N(kMbD));
    VlcTable cbp = Build(kCbp, N(kCbp));
    VlcTable motion = Build(kMotion, N(kMotion));
    VlcTable dmv = Build(kDmv, N(kDmv));
    VlcTable dcLum = Build(kDcLum, N(kDcLum)), dcChr = Build(kDcChr, N(kDcChr));
    VlcTable dct0 = Build(kDct0, N(kDct0)), dct1 = Build(kDct1, N(kDct1));
    double idct[8][8];  // idct[x][u] = C(u)/2 * cos((2x+1)u*pi/16)
    Tables() {
        const double pi = 3.14159265358979323846;
        for (int x = 0; x < 8; x++)
            for (int u = 0; u < 8; u++)
                idct[x][u] = (u ? 0.5 : 0.5 / std::sqrt(2.0)) * std::cos((2 * x + 1) * u * pi / 16.0);
    }
};
#undef N

const Tables& T() { static const Tables t; return t; }  // immutable after first use

const uint8_t kZigzag[64] = {
    0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,
    35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63};
const uint8_t kAltScan[64] = {
    0,8,16,24,1,9,2,10,17,25,32,40,48,56,57,49,41,33,26,18,3,11,4,12,19,27,34,42,50,58,35,43,
    51,59,20,28,5,13,6,14,21,29,36,44,52,60,37,45,53,61,22,30,7,15,23,31,38,46,54,62,39,47,55,63};
const uint8_t kNonLinearQ[32] = {0,1,2,3,4,5,6,7,8,10,12,14,16,18,20,22,24,28,32,36,40,44,48,52,
                                 56,64,72,80,88,96,104,112};
const uint8_t kDefaultIntra[64] = {  // zigzag order, as transmitted
    8,16,16,19,16,19,22,22,22,22,22,22,26,24,26,27,27,27,26,26,26,26,27,27,27,29,29,29,34,34,34,
    29,29,29,27,27,29,29,32,32,34,34,37,38,37,35,35,34,35,38,38,40,40,40,48,48,46,46,56,56,58,69,69,83};
const int kDither[4][4] = {{-4,0,-3,1},{2,-2,3,-1},{-3,1,-4,0},{3,-1,2,-2}};

inline int Clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

}  // namespace

// The Chen-Wang integer transform (the MPEG Software Simulation Group's fast IDCT, IEEE 1180
// compliant): the double-precision reference took most of a picture's decoding time.
void Idct8x8(int16_t blk[64]) {
    enum { W1 = 2841, W2 = 2676, W3 = 2408, W5 = 1609, W6 = 1108, W7 = 565 };
    int x0, x1, x2, x3, x4, x5, x6, x7, x8;
    for (int16_t* r = blk; r < blk + 64; r += 8) {
        if (!((x1 = r[4] << 11) | (x2 = r[6]) | (x3 = r[2]) | (x4 = r[1]) | (x5 = r[7]) | (x6 = r[5]) | (x7 = r[3]))) {
            r[0] = r[1] = r[2] = r[3] = r[4] = r[5] = r[6] = r[7] = int16_t(r[0] << 3);
            continue;
        }
        x0 = (r[0] << 11) + 128;
        x8 = W7 * (x4 + x5);
        x4 = x8 + (W1 - W7) * x4;
        x5 = x8 - (W1 + W7) * x5;
        x8 = W3 * (x6 + x7);
        x6 = x8 - (W3 - W5) * x6;
        x7 = x8 - (W3 + W5) * x7;
        x8 = x0 + x1;
        x0 -= x1;
        x1 = W6 * (x3 + x2);
        x2 = x1 - (W2 + W6) * x2;
        x3 = x1 + (W2 - W6) * x3;
        x1 = x4 + x6;
        x4 -= x6;
        x6 = x5 + x7;
        x5 -= x7;
        x7 = x8 + x3;
        x8 -= x3;
        x3 = x0 + x2;
        x0 -= x2;
        x2 = (181 * (x4 + x5) + 128) >> 8;
        x4 = (181 * (x4 - x5) + 128) >> 8;
        r[0] = int16_t((x7 + x1) >> 8);
        r[1] = int16_t((x3 + x2) >> 8);
        r[2] = int16_t((x0 + x4) >> 8);
        r[3] = int16_t((x8 + x6) >> 8);
        r[4] = int16_t((x8 - x6) >> 8);
        r[5] = int16_t((x0 - x4) >> 8);
        r[6] = int16_t((x3 - x2) >> 8);
        r[7] = int16_t((x7 - x1) >> 8);
    }
    for (int16_t* c = blk; c < blk + 8; c++) {
        if (!((x1 = c[32] << 8) | (x2 = c[48]) | (x3 = c[16]) | (x4 = c[8]) | (x5 = c[56]) | (x6 = c[40]) | (x7 = c[24]))) {
            c[0] = c[8] = c[16] = c[24] = c[32] = c[40] = c[48] = c[56] = int16_t(Clamp((c[0] + 32) >> 6, -256, 255));
            continue;
        }
        x0 = (c[0] << 8) + 8192;
        x8 = W7 * (x4 + x5) + 4;
        x4 = (x8 + (W1 - W7) * x4) >> 3;
        x5 = (x8 - (W1 + W7) * x5) >> 3;
        x8 = W3 * (x6 + x7) + 4;
        x6 = (x8 - (W3 - W5) * x6) >> 3;
        x7 = (x8 - (W3 + W5) * x7) >> 3;
        x8 = x0 + x1;
        x0 -= x1;
        x1 = W6 * (x3 + x2) + 4;
        x2 = (x1 - (W2 + W6) * x2) >> 3;
        x3 = (x1 + (W2 - W6) * x3) >> 3;
        x1 = x4 + x6;
        x4 -= x6;
        x6 = x5 + x7;
        x5 -= x7;
        x7 = x8 + x3;
        x8 -= x3;
        x3 = x0 + x2;
        x0 -= x2;
        x2 = (181 * (x4 + x5) + 128) >> 8;
        x4 = (181 * (x4 - x5) + 128) >> 8;
        c[0] = int16_t(Clamp((x7 + x1) >> 14, -256, 255));
        c[8] = int16_t(Clamp((x3 + x2) >> 14, -256, 255));
        c[16] = int16_t(Clamp((x0 + x4) >> 14, -256, 255));
        c[24] = int16_t(Clamp((x8 + x6) >> 14, -256, 255));
        c[32] = int16_t(Clamp((x8 - x6) >> 14, -256, 255));
        c[40] = int16_t(Clamp((x0 - x4) >> 14, -256, 255));
        c[48] = int16_t(Clamp((x3 - x2) >> 14, -256, 255));
        c[56] = int16_t(Clamp((x7 - x1) >> 14, -256, 255));
    }
}

Core::Core(FetchQword fetch, PutQword put) : fetch_(std::move(fetch)), put_(std::move(put)) {
    for (int i = 0; i < 64; i++) {
        iqIntra_[kZigzag[i]] = kDefaultIntra[i];
        iqNonIntra_[i] = 16;
    }
    T();
    Reset();
}

void Core::Reset() {
    buf_.clear();
    bit_ = 0;
    ecd_ = scd_ = cbp_ = 0;
    outStage_.clear();
    ResetDc();
}

void Core::ResetDc() { dcPred_[0] = dcPred_[1] = dcPred_[2] = 1 << (7 + (mp1_ ? 0 : idp_)); }

uint32_t Core::ctrlBits() const {
    return (cbp_ << 8) | (ecd_ << 14) | (scd_ << 15) | (idp_ << 16) | (as_ << 20) | (ivf_ << 21) |
           (qst_ << 22) | (mp1_ << 23) | (pct_ << 24);
}

void Core::SetCtrl(uint32_t c) {
    idp_ = (c >> 16) & 3;
    as_ = (c >> 20) & 1;
    ivf_ = (c >> 21) & 1;
    qst_ = (c >> 22) & 1;
    mp1_ = (c >> 23) & 1;
    pct_ = (c >> 24) & 7;
    if (c & (1u << 30)) Reset();
}

uint32_t Core::BitPos() const { return uint32_t(bit_) & 127; }

void Core::SetBitPos(uint32_t bp) {  // BCLR: drop buffered input, next qword starts at bit bp
    buf_.clear();
    bit_ = int(bp & 127);
}

uint32_t Core::Top() const {  // peek only what is buffered; missing bytes read as zero
    uint64_t v = 0;
    int byte = bit_ >> 3;
    if (size_t(byte) + 8 <= buf_.size()) {  // the usual case: eight bytes on hand, taken at once
        std::memcpy(&v, buf_.data() + byte, 8);
        v = _byteswap_uint64(v);
        return uint32_t((v << (bit_ & 7)) >> 32);
    }
    for (int i = 0; i < 5; i++) {
        size_t idx = size_t(byte + i);
        v = (v << 8) | (idx < buf_.size() ? buf_[idx] : 0);
    }
    return uint32_t(v >> (8 - (bit_ & 7)));
}

// ---- bit reader -----------------------------------------------------------------------------

void Core::Ensure(int n) {
    while (int(buf_.size()) * 8 - bit_ < n) {
        uint8_t q[16];
        if (!fetch_(q)) throw Abort{};
        buf_.insert(buf_.end(), q, q + 16);
    }
}

uint32_t Core::Peek(int n) {
    if (n == 0) return 0;
    Ensure(n);
    return Top() >> (32 - n);
}

void Core::Skip(int n) {
    Ensure(n);
    bit_ += n;
    if (bit_ >= 128) {
        int drop = (bit_ >> 7) << 4;
        buf_.erase(buf_.begin(), buf_.begin() + drop);
        bit_ &= 127;
    }
}

int Core::Vlc(const VlcTable& t, int* len) {
    const uint32_t bits = Peek(t.maxLen);
    int32_t e = t.maxLen > 8 ? t.shortLut[bits >> (t.maxLen - 8)] : 0;
    if (!e) e = t.lut[bits];
    int l = e & 0xFF;
    if (!l) return kNoMatch;
    Skip(l);
    if (len) *len = l;
    return e >> 8;
}

// 23 zero bits can only be the prefix of a start code (after byte-alignment stuffing).
bool Core::AtStartCode() { return Peek(23) == 0; }

void Core::Out(const uint8_t* data, size_t bytes) {
    for (size_t i = 0; i < bytes; i += 16) put_(data + i);
}

// ---- macroblock decode ----------------------------------------------------------------------

int Core::QScale(int code) const {
    if (qst_ && !mp1_) return kNonLinearQ[code & 31];
    return (code & 31) * 2;
}

bool Core::DecodeBlock(int16_t blk[64], bool intra, int comp) {
    const Tables& t = T();
    int F[64] = {};
    const uint8_t* scan = as_ ? kAltScan : kZigzag;
    const uint8_t* W = intra ? iqIntra_ : iqNonIntra_;
    const int qs = QScale(qscaleCode_);
    const VlcTable& tab = (intra && ivf_ && !mp1_) ? t.dct1 : t.dct0;
    int i = -1;
    bool first = !intra;

    if (intra) {
        int size = Vlc(comp ? t.dcChr : t.dcLum);
        if (size == kNoMatch) return false;
        int diff = 0;
        if (size) {
            diff = int(Get(size));
            if (diff < (1 << (size - 1))) diff = diff - (1 << size) + 1;
        }
        dcPred_[comp] += diff;
        F[0] = dcPred_[comp] * (mp1_ ? 8 : (8 >> idp_));
        i = 0;
    }

    for (;;) {
        int run, level;  // level signed
        if (first && Peek(1)) {  // B.14 first coefficient of a non-intra block: "1s" = (0,1)
            Skip(1);
            run = 0;
            level = Get(1) ? -1 : 1;
        } else {
            int v = Vlc(tab);
            if (v == kNoMatch) return false;
            if (v == kEob) break;
            if (v == kEsc) {
                run = int(Get(6));
                if (mp1_) {
                    level = int8_t(Get(8));
                    if (level == -128) level = int(Get(8)) - 256;
                    else if (level == 0) level = int(Get(8));
                } else {
                    level = int(Get(12));
                    if (level & 0x800) level -= 0x1000;
                }
                if (level == 0) return false;
            } else {
                run = v >> 6;
                level = (v & 63);
                if (Get(1)) level = -level;
            }
        }
        first = false;
        i += run + 1;
        if (i > 63) return false;
        int p = scan[i];
        int a = level < 0 ? -level : level;
        int val = intra ? (a * W[p] * qs) / 16 : ((2 * a + 1) * W[p] * qs) / 32;
        if (mp1_ && val && !(val & 1)) val--;  // MPEG-1 oddification
        if (level < 0) val = -val;
        F[p] = Clamp(val, -2048, 2047);
    }

    F[0] = Clamp(F[0], -2048, 2047);
    if (!mp1_) {  // MPEG-2 mismatch control
        int sum = 0;
        for (int k = 0; k < 64; k++) sum += F[k];
        if (!(sum & 1)) F[63] += (F[63] & 1) ? -1 : 1;
    }
    for (int k = 0; k < 64; k++) blk[k] = int16_t(F[k]);
    Idct8x8(blk);
    return true;
}

// out: Y 16x16 raster, then Cb 8x8, Cr 8x8 (s16). dct_type=1 interleaves Y blocks by field.
bool Core::DecodeMacroblock(bool intra, int cbp, bool dct_type, int16_t out[384]) {
    std::memset(out, 0, 384 * sizeof(int16_t));
    for (int b = 0; b < 6; b++) {
        int16_t blk[64] = {};
        if (cbp & (32 >> b)) {
            if (!DecodeBlock(blk, intra, b < 4 ? 0 : b - 3)) return false;
        }
        if (b < 4) {
            int x0 = (b & 1) * 8;
            for (int y = 0; y < 8; y++) {
                int row = dct_type ? (y * 2 + (b >> 1)) : (y + (b >> 1) * 8);
                std::memcpy(&out[row * 16 + x0], &blk[y * 8], 16);
            }
        } else {
            std::memcpy(&out[256 + (b - 4) * 64], blk, 128);
        }
    }
    return true;
}

// ---- colour conversion ----------------------------------------------------------------------

// BT.601 studio-swing YCbCr -> RGB, coefficients in 1/128 units (0x95, 0xCC, 0x68, 0x32, 0x102).
void Core::Csc(const uint8_t raw[384], bool rgb16, bool dte) {
    uint8_t outb[1024];
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            int Y = raw[y * 16 + x] - 16;
            int cb = raw[256 + (y >> 1) * 8 + (x >> 1)] - 128;
            int cr = raw[320 + (y >> 1) * 8 + (x >> 1)] - 128;
            int lum = Y * 0x95;
            int r = Clamp((lum + cr * 0xCC + 64) >> 7, 0, 255);
            int g = Clamp((lum - cr * 0x68 - cb * 0x32 + 64) >> 7, 0, 255);
            int b = Clamp((lum + cb * 0x102 + 64) >> 7, 0, 255);
            // Alpha from SETTH: below TH0 on all channels -> fully transparent black.
            int a;
            if (uint32_t(r) < th0_ && uint32_t(g) < th0_ && uint32_t(b) < th0_) { r = g = b = 0; a = 0; }
            else if (uint32_t(r) < th1_ && uint32_t(g) < th1_ && uint32_t(b) < th1_) a = 0x40;
            else a = 0x80;
            int idx = y * 16 + x;
            if (!rgb16) {
                outb[idx * 4 + 0] = uint8_t(r);
                outb[idx * 4 + 1] = uint8_t(g);
                outb[idx * 4 + 2] = uint8_t(b);
                outb[idx * 4 + 3] = uint8_t(a);
            } else {
                int d = dte ? kDither[y & 3][x & 3] : 0;
                int r5 = Clamp(r + d, 0, 255) >> 3, g5 = Clamp(g + d, 0, 255) >> 3,
                    b5 = Clamp(b + d, 0, 255) >> 3;
                uint16_t p = uint16_t(r5 | (g5 << 5) | (b5 << 10) | (((a >> 6) & 1) << 15));
                outb[idx * 2] = uint8_t(p);
                outb[idx * 2 + 1] = uint8_t(p >> 8);
            }
        }
    Out(outb, rgb16 ? 512 : 1024);
}

// ---- commands -------------------------------------------------------------------------------

uint32_t Core::Execute(uint32_t cmd) {
    try {
        switch (cmd >> 28) {
        case 0:  // BCLR
            SetBitPos(cmd & 127);
            return 0;
        case 1: return CmdIdec(cmd);
        case 2: return CmdBdec(cmd);
        case 3: return CmdVdec(cmd);
        case 4:  // FDEC: skip FB, result is the next 32 bits (not consumed)
            ecd_ = scd_ = 0;
            Skip(cmd & 63);
            return Peek(32);
        case 5: {  // SETIQ: 64 bytes in zigzag order
            Skip(cmd & 63);
            uint8_t* m = (cmd & (1u << 27)) ? iqNonIntra_ : iqIntra_;
            for (int i = 0; i < 64; i++) m[kZigzag[i]] = uint8_t(Get(8));
            return 0;
        }
        case 6:  // SETVQ: 16 RGB16 entries, little-endian halfwords
            for (int i = 0; i < 16; i++) {
                uint32_t lo = Get(8), hi = Get(8);
                vqclut_[i] = uint16_t(lo | (hi << 8));
            }
            return 0;
        case 7: CmdCsc(cmd); return 0;
        case 8: CmdPack(cmd); return 0;
        case 9:  // SETTH
            th0_ = cmd & 0x1FF;
            th1_ = (cmd >> 16) & 0x1FF;
            return 0;
        default:
            return 0;
        }
    } catch (const Abort&) {
        return 0;
    }
}

uint32_t Core::CmdBdec(uint32_t cmd) {
    ecd_ = scd_ = 0;
    Skip(cmd & 63);
    const bool mbi = (cmd >> 27) & 1, dcr = (cmd >> 26) & 1, dt = (cmd >> 25) & 1;
    qscaleCode_ = int((cmd >> 16) & 31);
    if (dcr) ResetDc();
    int cbp = 0x3F;
    if (!mbi) {
        cbp = Vlc(T().cbp);
        if (cbp == kNoMatch) { ecd_ = 1; return 0; }
    }
    cbp_ = uint32_t(cbp);
    int16_t mb[384];
    if (!DecodeMacroblock(mbi, cbp, dt, mb)) { ecd_ = 1; return 0; }
    if (!mbi) ResetDc();  // non-intra macroblock resets DC prediction
    uint8_t bytes[768];
    for (int i = 0; i < 384; i++) { bytes[i * 2] = uint8_t(mb[i]); bytes[i * 2 + 1] = uint8_t(uint16_t(mb[i]) >> 8); }
    Out(bytes, sizeof bytes);
    if (AtStartCode()) scd_ = 1;
    return 0;
}

// IDEC: decode intra macroblocks from macroblock_type onward until the slice ends (start code).
uint32_t Core::CmdIdec(uint32_t cmd) {
    ecd_ = scd_ = 0;
    Skip(cmd & 63);
    const bool dtd = (cmd >> 24) & 1, dte = (cmd >> 26) & 1, ofm = (cmd >> 27) & 1;
    qscaleCode_ = int((cmd >> 16) & 31);
    ResetDc();
    for (;;) {
        int type = Vlc(T().mbI);
        if (type == kNoMatch) { ecd_ = 1; return 0; }
        bool dctType = dtd ? Get(1) != 0 : false;
        if (type & 0x10) qscaleCode_ = int(Get(5));
        int16_t mb[384];
        if (!DecodeMacroblock(true, 0x3F, dctType, mb)) { ecd_ = 1; return 0; }
        uint8_t raw[384];
        for (int i = 0; i < 384; i++) raw[i] = uint8_t(Clamp(mb[i], 0, 255));
        Csc(raw, ofm, dte);
        if (AtStartCode()) { scd_ = 1; return 0; }
        int inc = 0;
        for (;;) {
            int v = Vlc(T().mbai);
            if (v == kNoMatch) { ecd_ = 1; return 0; }
            if (v == 0x22) continue;           // stuffing
            if (v == 0x23) { inc += 33; continue; }
            inc += v;
            break;
        }
        if (inc != 1) ResetDc();  // skipped macroblocks break DC prediction
    }
}

uint32_t Core::CmdVdec(uint32_t cmd) {
    ecd_ = scd_ = 0;
    Skip(cmd & 63);
    if (AtStartCode()) { scd_ = 1; return 0; }
    const Tables& t = T();
    int len = 0, v = kNoMatch;
    switch ((cmd >> 26) & 3) {
    case 0: v = Vlc(t.mbai, &len); break;
    case 1:
        switch (pct_) {
        case 1: v = Vlc(t.mbI, &len); break;
        case 2: v = Vlc(t.mbP, &len); break;
        case 3: v = Vlc(t.mbB, &len); break;
        case 4: v = Vlc(t.mbD, &len); break;
        }
        break;
    case 2:
        v = Vlc(t.motion, &len);
        if (v > 0) { if (Get(1)) v = -v; len++; }
        break;
    case 3: v = Vlc(t.dmv, &len); break;
    }
    if (v == kNoMatch) { ecd_ = 1; return 0; }
    return (uint32_t(v) & 0xFFFF) | (uint32_t(len) << 16);
}

void Core::CmdCsc(uint32_t cmd) {
    const int mbc = int(cmd & 0x7FF);
    const bool dte = (cmd >> 26) & 1, ofm = (cmd >> 27) & 1;
    for (int m = 0; m < mbc; m++) {
        uint8_t raw[384];
        if (!(bit_ & 7)) {  // byte aligned (as libmpeg issues it): take the macroblock whole
            Ensure(384 * 8);
            std::memcpy(raw, buf_.data() + (bit_ >> 3), 384);
            Skip(384 * 8);
        } else {
            for (int i = 0; i < 384; i++) raw[i] = uint8_t(Get(8));
        }
        Csc(raw, ofm, dte);
    }
}

// PACK: RGB32 macroblock -> RGB16 (OFM=1) or 4-bit VQ indices (OFM=0, nearest CLUT entry).
void Core::CmdPack(uint32_t cmd) {
    const int mbc = int(cmd & 0x7FF);
    const bool dte = (cmd >> 26) & 1, ofm = (cmd >> 27) & 1;
    for (int m = 0; m < mbc; m++) {
        uint8_t in[1024];
        for (int i = 0; i < 1024; i++) in[i] = uint8_t(Get(8));
        uint8_t outb[512] = {};
        for (int idx = 0; idx < 256; idx++) {
            int x = idx & 15, y = idx >> 4;
            int d = dte ? kDither[y & 3][x & 3] : 0;
            int r5 = Clamp(in[idx * 4] + d, 0, 255) >> 3, g5 = Clamp(in[idx * 4 + 1] + d, 0, 255) >> 3,
                b5 = Clamp(in[idx * 4 + 2] + d, 0, 255) >> 3;
            if (ofm) {
                uint16_t p = uint16_t(r5 | (g5 << 5) | (b5 << 10) | (((in[idx * 4 + 3] >> 6) & 1) << 15));
                outb[idx * 2] = uint8_t(p);
                outb[idx * 2 + 1] = uint8_t(p >> 8);
            } else {
                int best = 0, bestD = 1 << 30;
                for (int k = 0; k < 16; k++) {
                    int cr = vqclut_[k] & 31, cg = (vqclut_[k] >> 5) & 31, cb = (vqclut_[k] >> 10) & 31;
                    int dd = (cr - r5) * (cr - r5) + (cg - g5) * (cg - g5) + (cb - b5) * (cb - b5);
                    if (dd < bestD) { bestD = dd; best = k; }
                }
                outb[idx >> 1] |= uint8_t(best << ((idx & 1) * 4));
            }
        }
        Out(outb, ofm ? 512 : 128);
    }
}

}  // namespace hal::ipu
