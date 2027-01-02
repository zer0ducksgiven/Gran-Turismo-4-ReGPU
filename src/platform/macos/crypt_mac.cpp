// AES-128-GCM under the names co-op calls it by (include/bcrypt.h): the system has the cipher (CommonCrypto), its GCM is
// not public, so the counter mode and the tag (NIST SP 800-38D) are here. A co-op message is about 1 KB.
#include <CommonCrypto/CommonCryptor.h>
#include <bcrypt.h>
#include <stdlib.h>

#include <cstdint>
#include <cstring>

struct BCryptKey
{
    CCCryptorRef aes = nullptr;
    uint64_t table[16][2] = {}; // the tag's key times 0..15
};

namespace
{
uint64_t Big(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return __builtin_bswap64(v); }
void Put(uint8_t* p, uint64_t v) { v = __builtin_bswap64(v), memcpy(p, &v, 8); }

bool Block(BCryptKey* k, const uint8_t in[16], uint8_t out[16])
{
    size_t got = 0;
    return CCCryptorUpdate(k->aes, in, 16, out, 16, &got) == kCCSuccess && got == 16;
}

// (4 bits at a time, the field's bits run from the top down)
struct Hash
{
    const BCryptKey* k;
    uint64_t hi = 0, lo = 0;
    void Times()
    {
        static const uint64_t back[16] = { 0x0000, 0x1c20, 0x3840, 0x2460, 0x7080, 0x6ca0, 0x48c0, 0x54e0, 0xe100, 0xfd20, 0xd940, 0xc560, 0x9180, 0x8da0, 0xa9c0, 0xb5e0 };
        uint64_t zh = 0, zl = 0;
        for (int i = 0; i < 32; i++)
        {
            const unsigned n = unsigned((i < 16 ? lo >> (i * 4) : hi >> ((i - 16) * 4)) & 15);
            if (i)
            {
                const unsigned out = unsigned(zl & 15);
                zl = zh << 60 | zl >> 4, zh = zh >> 4 ^ back[out] << 48;
            }
            zh ^= k->table[n][0], zl ^= k->table[n][1];
        }
        hi = zh, lo = zl;
    }
    void Add(const uint8_t* p, size_t n)
    {
        for (; n; )
        {
            uint8_t b[16] = {};
            const size_t part = n < 16 ? n : 16;
            memcpy(b, p, part);
            hi ^= Big(b), lo ^= Big(b + 8), Times();
            p += part, n -= part;
        }
    }
};

bool Tag(BCryptKey* k, const BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO& m, const uint8_t* sealed, size_t n, uint8_t tag[16])
{
    Hash h{ k };
    h.Add(m.pbAuthData, m.cbAuthData), h.Add(sealed, n);
    h.hi ^= uint64_t(m.cbAuthData) * 8, h.lo ^= uint64_t(n) * 8, h.Times();
    uint8_t first[16] = {}, pad[16];
    memcpy(first, m.pbNonce, 12), first[15] = 1;
    if (!Block(k, first, pad))
        return false;
    Put(tag, h.hi), Put(tag + 8, h.lo);
    for (int i = 0; i < 16; i++)
        tag[i] ^= pad[i];
    return true;
}

bool Count(BCryptKey* k, const uint8_t* nonce, const uint8_t* in, uint8_t* out, size_t n)
{
    uint8_t c[16] = {}, pad[16];
    memcpy(c, nonce, 12);
    for (uint32_t i = 2; n; i++)
    {
        const uint32_t be = __builtin_bswap32(i);
        memcpy(c + 12, &be, 4);
        if (!Block(k, c, pad))
            return false;
        const size_t part = n < 16 ? n : 16;
        for (size_t j = 0; j < part; j++)
            out[j] = in[j] ^ pad[j];
        in += part, out += part, n -= part;
    }
    return true;
}
bool Right(BCryptKey* k, const BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO* m, ULONG n, ULONG room) { return k && m && m->cbNonce == 12 && m->cbTag == 16 && room >= n; }
}

LONG BCryptGenRandom(BCRYPT_ALG_HANDLE, PUCHAR to, ULONG n, ULONG) { return arc4random_buf(to, n), 0; }
LONG BCryptOpenAlgorithmProvider(BCRYPT_ALG_HANDLE* a, LPCWSTR, LPCWSTR, ULONG) { return *a = nullptr, 0; }
LONG BCryptSetProperty(BCRYPT_ALG_HANDLE, LPCWSTR, PUCHAR, ULONG, ULONG) { return 0; }

LONG BCryptGenerateSymmetricKey(BCRYPT_ALG_HANDLE, BCRYPT_KEY_HANDLE* key, PUCHAR, ULONG, PUCHAR secret, ULONG n, ULONG)
{
    *key = nullptr;
    auto* k = new BCryptKey;
    const uint8_t zero[16] = {};
    uint8_t h[16];
    if (n != 16 || CCCryptorCreate(kCCEncrypt, kCCAlgorithmAES, kCCOptionECBMode, secret, 16, nullptr, &k->aes) != kCCSuccess || !Block(k, zero, h))
        return BCryptDestroyKey(k), -1;
    uint64_t hi = Big(h), lo = Big(h + 8);
    for (int i = 8; i; i >>= 1) // (1 is the top bit of four)
    {
        k->table[i][0] = hi, k->table[i][1] = lo;
        const bool out = lo & 1;
        lo = hi << 63 | lo >> 1, hi = hi >> 1 ^ (out ? 0xE100000000000000ull : 0);
    }
    for (int i = 2; i < 16; i <<= 1)
        for (int j = 1; j < i; j++)
            k->table[i + j][0] = k->table[i][0] ^ k->table[j][0], k->table[i + j][1] = k->table[i][1] ^ k->table[j][1];
    *key = k;
    return 0;
}
LONG BCryptDestroyKey(BCRYPT_KEY_HANDLE k)
{
    if (k && k->aes)
        CCCryptorRelease(k->aes);
    delete k;
    return 0;
}
LONG BCryptEncrypt(BCRYPT_KEY_HANDLE k, PUCHAR in, ULONG n, void* info, PUCHAR, ULONG, PUCHAR out, ULONG room, ULONG* got, ULONG)
{
    const auto* m = static_cast<BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO*>(info);
    if (!Right(k, m, n, room) || !Count(k, m->pbNonce, in, out, n) || !Tag(k, *m, out, n, m->pbTag))
        return -1;
    return *got = n, 0;
}
LONG BCryptDecrypt(BCRYPT_KEY_HANDLE k, PUCHAR in, ULONG n, void* info, PUCHAR, ULONG, PUCHAR out, ULONG room, ULONG* got, ULONG)
{
    const auto* m = static_cast<BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO*>(info);
    uint8_t tag[16], differs = 0;
    if (!Right(k, m, n, room) || !Tag(k, *m, in, n, tag))
        return -1;
    for (int i = 0; i < 16; i++)
        differs |= tag[i] ^ m->pbTag[i];
    if (differs || !Count(k, m->pbNonce, in, out, n))
        return -1;
    return *got = n, 0;
}
