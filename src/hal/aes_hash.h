#pragma once
// Hashing with the processor's AES instructions: one round takes 16 bytes in and spreads every one of them over four,
// where the multiply hashes it stands in for need seven instructions or so. Only for caches inside one run (the
// values differ from the other hashes'); a processor without the instructions keeps those.
#include <cstdint>
#include <cstdlib>
#include <emmintrin.h>

#if defined(_M_X64) || defined(__x86_64__)
#define GT4_AES_HASH 1
#include <wmmintrin.h>
#if defined(_MSC_VER)
#include <intrin.h>
#endif
#if defined(__clang__) || defined(__GNUC__) // (they want to be told, function by function: the unit tests are made by either)
#define GT4_AES_TARGET __attribute__((target("aes")))
#else
#define GT4_AES_TARGET
#endif
#else
#define GT4_AES_HASH 0
#endif

namespace hal::aeshash
{
// GT4_AES_HASH: 0 none, 1 the meshes only, 2 the pages only, 3 (or not set) both
inline bool On(int which)
{
#if GT4_AES_HASH
    static const int on = [] {
#if defined(_MSC_VER)
        int r[4] = {};
        __cpuid(r, 1);
        if (!(r[2] & 1 << 25))
            return 0;
#else
        if (!__builtin_cpu_supports("aes"))
            return 0;
#endif
        const char* e = getenv("GT4_AES_HASH");
        return e ? atoi(e) : 3;
    }();
    return on & which;
#else
    (void)which;
    return false;
#endif
}
#if GT4_AES_HASH
inline __m128i Seed(int n)
{
    switch (n)
    {
    case 0: return _mm_set_epi32(int(0x243F6A88), int(0x85A308D3), int(0x13198A2E), int(0x03707344));
    case 1: return _mm_set_epi32(int(0xA4093822), int(0x299F31D0), int(0x082EFA98), int(0xEC4E6C89));
    case 2: return _mm_set_epi32(int(0x452821E6), int(0x38D01377), int(0xBE5466CF), int(0x34E90C6C));
    default: return _mm_set_epi32(int(0xC0AC29B7), int(0xC97C50DD), int(0x3F84D5B5), int(0xB5470917));
    }
}
// the lanes into one, then rounds enough that every bit of it depends on every bit of them
GT4_AES_TARGET inline __m128i End(__m128i a, __m128i b, __m128i c, __m128i d)
{
    __m128i x = _mm_aesenc_si128(_mm_aesenc_si128(a, Seed(3)), b);
    x = _mm_aesenc_si128(_mm_aesenc_si128(x, Seed(2)), c);
    x = _mm_aesenc_si128(_mm_aesenc_si128(x, Seed(1)), d);
    x = _mm_aesenc_si128(x, Seed(0));
    x = _mm_aesenc_si128(x, Seed(3));
    return _mm_aesenc_si128(x, Seed(2));
}
// an 8 KB page, any alignment
GT4_AES_TARGET inline uint64_t Page(uint64_t h, const uint8_t* page)
{
    const __m128i seed = _mm_set1_epi64x(int64_t(h));
    __m128i v[8];
    for (int n = 0; n < 8; n++)
        v[n] = _mm_xor_si128(seed, _mm_add_epi32(Seed(n & 3), _mm_set1_epi32(n)));
    __m128i a = v[0], b = v[1], c = v[2], d = v[3], e = v[4], f = v[5], g = v[6], i = v[7];
    const __m128i* q = reinterpret_cast<const __m128i*>(page);
    for (const __m128i* end = q + 512; q != end; q += 8)
    {
        a = _mm_aesenc_si128(a, _mm_loadu_si128(q));
        b = _mm_aesenc_si128(b, _mm_loadu_si128(q + 1));
        c = _mm_aesenc_si128(c, _mm_loadu_si128(q + 2));
        d = _mm_aesenc_si128(d, _mm_loadu_si128(q + 3));
        e = _mm_aesenc_si128(e, _mm_loadu_si128(q + 4));
        f = _mm_aesenc_si128(f, _mm_loadu_si128(q + 5));
        g = _mm_aesenc_si128(g, _mm_loadu_si128(q + 6));
        i = _mm_aesenc_si128(i, _mm_loadu_si128(q + 7));
    }
    const __m128i x = End(End(a, b, c, d), e, f, _mm_aesenc_si128(_mm_aesenc_si128(g, Seed(0)), i));
    return uint64_t(_mm_cvtsi128_si64(x));
}
#endif
}
