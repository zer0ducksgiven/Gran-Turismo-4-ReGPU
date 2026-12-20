/* The few SIMD operations the runtime files use. The game side goes through the i686 front end on
 * every platform, so the choice is by build: GT4_MACOS (arm64, tools/macos/build_game.py) gets
 * portable forms that LLVM lowers to NEON there; the Windows builds keep SSE2. */
#pragma once
#if GT4_MACOS
static inline float gt4_sqrtss(float x) { return __builtin_elementwise_sqrt(x); } /* llvm.sqrt: no errno, no call */
static inline void gt4_copy16(void *d, const void *s) { __builtin_memcpy(d, s, 16); }
typedef char gt4_v16 __attribute__((vector_size(16), aligned(1)));
static inline gt4_v16 gt4_splat16(char c) { return (gt4_v16){c, c, c, c, c, c, c, c, c, c, c, c, c, c, c, c}; }
static inline void gt4_store16(void *d, gt4_v16 v) { __builtin_memcpy(d, &v, 16); }
#else
#include <emmintrin.h>
static inline float gt4_sqrtss(float x) { return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(x))); }
static inline void gt4_copy16(void *d, const void *s) { _mm_storeu_si128((__m128i *)d, _mm_loadu_si128((const __m128i *)s)); }
typedef __m128i gt4_v16;
static inline gt4_v16 gt4_splat16(char c) { return _mm_set1_epi8(c); }
static inline void gt4_store16(void *d, gt4_v16 v) { _mm_storeu_si128((__m128i *)d, v); }
#endif
