/* Force-included into every imported game source (tools/port_build.py). Definitions the
 * importer's rewrites refer to, and the target facts the PS2 code relied on. */
#ifndef GT4PORT_PRELUDE_H
#define GT4PORT_PRELUDE_H

#define GT4_PORT 1

/* The EE is little-endian with 4-byte pointers, as this target is. Its `long` is 8 bytes; this
 * target's is 4, so the importer rewrites `long` to `long long` (tools/port_import.py). */
_Static_assert(sizeof(void *) == 4, "game code is built for a 32-bit target");

/* mfc0 Status: game threads run with interrupts on (IE | EIE); inside an interrupt handler chain
 * they are off. libstream picks its i-syscalls and its 2 ms back-off sleep by bit 0, and a
 * constant 0 made its polling threads spin without sleeping (src/hal/kernel.cpp). */
#ifdef __cplusplus
extern "C"
#endif
unsigned gt4_cop0_status(void);

/* plzcw: leading sign bits of a 32-bit word, minus one (0..31). */
static inline unsigned __gt4_plzcw(unsigned x)
{
    unsigned v = (x & 0x80000000u) ? ~x : x;
    return v ? (unsigned)__builtin_clz(v) - 1u : 31u;
}

/* SGI STL: write `template` in dependent member template names (`_Alloc::template rebind<T>`),
 * which clang requires; stl_config.h only turns it on for compilers it knows. */
#define __STL_MEMBER_TEMPLATE_KEYWORD 1

/* SGI STL's out-of-memory path without exceptions writes to cerr (stl_alloc.h); stop instead. */
#ifdef __cplusplus
#define __THROW_BAD_ALLOC __builtin_trap()
#endif

/* g++ 2.96 for the EE makes bool 4 bytes. bool data members are rewritten to this
 * (tools/fix_bool_members.py) so structs keep the EE layout; it reads and writes as a bool. */
#ifdef __cplusplus
struct gt4_bool4 {
    int v;
    gt4_bool4() = default;
    constexpr gt4_bool4(bool b) : v(b) {}
    constexpr operator bool() const { return v != 0; }
    gt4_bool4 &operator|=(bool b) { v = (v != 0) | b; return *this; }
    gt4_bool4 &operator&=(bool b) { v = (v != 0) & b; return *this; }
    gt4_bool4 &operator^=(bool b) { v = (v != 0) ^ b; return *this; }
};
static_assert(sizeof(gt4_bool4) == 4, "EE bool is 4 bytes");
#endif

/* The shim stdlib.h does not declare these; the game calls them (newlib's rand). */
#ifdef __cplusplus
extern "C" {
#endif
int rand(void);
void srand(unsigned int);
#ifdef __cplusplus
}
#endif

#endif

/* gcc 2.9x's va-mips.h va_start, which some sources spell out by hand:
 *   ap = (char *)__builtin_next_arg(last) - (8 - __builtin_args_info(2)) * 8
 * Here it yields a native (x86 cdecl) va_list: the address of the first variadic argument.
 * Consumers must read it natively (4-byte int slots), as the port's formatter does
 * (src/game/runtime/libc_native.c). */
#define __builtin_next_arg(last) ({ __builtin_va_list __gt4_ap; __builtin_va_start(__gt4_ap, last); (char *)__gt4_ap; })
#define __builtin_args_info(n) 8

/* newlib's lrand48 (used by the STL's random algorithms) is not in the Windows CRT;
 * src/game/runtime/rt.c has it. */
#ifdef __cplusplus
extern "C" long lrand48(void);
#else
long lrand48(void);
#endif
