// PS2 IPU command engine (MPEG-2 macroblock decoder + CSC). No threading, no register traps:
// the owner feeds the input FIFO through FetchQword and drains output through PutQword.
//
// Bitstream model: input qwords are a byte stream in memory order, bits MSB-first within each
// byte (the MPEG stream exactly as stored). BitPos() is the bit offset into the front qword
// (0-127); IPU_TOP is the next 32 stream bits, big-endian.
#pragma once
#include <cstdint>
#include <functional>
#include <vector>

namespace hal::ipu {

struct VlcTable;

using FetchQword = std::function<bool(uint8_t out[16])>;
using PutQword = std::function<void(const uint8_t q[16])>;

// Separable IDCT with saturation to [-256,255]; exposed for the self-test.
void Idct8x8(int16_t blk[64]);

class Core {
public:
    int HeldQwords() const { return int(buf_.size()) / 16 - bit_ / 128; } // FP: qwords taken from the FIFO with bits still unread
    int Buffered() const { return int(buf_.size()) * 8 - bit_; } // input bits already taken from the FIFO
    Core(FetchQword fetch, PutQword put);
    void Reset();
    uint32_t Execute(uint32_t cmd);
    uint32_t ctrlBits() const;
    void SetCtrl(uint32_t ctrl);
    uint32_t Top() const;
    uint32_t BitPos() const;
    void SetBitPos(uint32_t bp);

private:
    struct Abort {};  // thrown when fetch reports shutdown

    // bit reader
    void Ensure(int nbits);
    uint32_t Peek(int n);  // n <= 32
    void Skip(int n);
    uint32_t Get(int n) { uint32_t v = Peek(n); Skip(n); return v; }
    int Vlc(const VlcTable& t, int* len = nullptr);  // returns value, -1000 on no match
    bool AtStartCode();

    void Out(const uint8_t* data, size_t bytes);  // bytes must be a multiple of 16

    // decode helpers
    int QScale(int code) const;
    bool DecodeBlock(int16_t blk[64], bool intra, int comp);  // comp 0 luma, 1 Cb, 2 Cr
    bool DecodeMacroblock(bool intra, int cbp, bool dct_type, int16_t out[384]);
    void Csc(const uint8_t raw[384], bool rgb16, bool dte);
    void ResetDc();

    uint32_t CmdBdec(uint32_t cmd);
    uint32_t CmdIdec(uint32_t cmd);
    uint32_t CmdVdec(uint32_t cmd);
    void CmdCsc(uint32_t cmd);
    void CmdPack(uint32_t cmd);

    FetchQword fetch_;
    PutQword put_;
    std::vector<uint8_t> buf_;  // buffered input qwords; front qword is the one BP indexes
    int bit_ = 0;               // bit offset from buf_ start (may exceed buf_ size after BCLR)

    // IPU_CTRL fields
    uint32_t idp_ = 0, as_ = 0, ivf_ = 0, qst_ = 0, mp1_ = 0, pct_ = 0;
    uint32_t ecd_ = 0, scd_ = 0, cbp_ = 0;

    int dcPred_[3] = {128, 128, 128};
    int qscaleCode_ = 1;
    uint8_t iqIntra_[64];     // natural (row-major) order
    uint8_t iqNonIntra_[64];
    uint16_t vqclut_[16] = {};
    uint32_t th0_ = 0, th1_ = 0;
    std::vector<uint8_t> outStage_;
};

}  // namespace hal::ipu
