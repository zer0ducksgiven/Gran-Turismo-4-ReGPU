/* snprintf for co-op's game-side files (coop_menu.c, coop_lobby.c, coop_rules.c). The 64-bit game side has no C
   runtime (docs/X64.md): there it formats through the host's gt4_host_sprintf (src/hal/game_host.cpp, up to 1 KB)
   and copies what fits. */
#ifndef GT4_COOP_FMT_H
#define GT4_COOP_FMT_H
#if GT4_X64
int gt4_host_sprintf(char *out, const char *fmt, ...);
static __inline__ int coop_fmt_put(char *to, unsigned n, const char *from)
{
    unsigned i = 0;
    if (!n) return 0;
    for (; i + 1 < n && from[i]; i++) to[i] = from[i];
    to[i] = 0;
    return (int)i;
}
#define snprintf(to, n, ...) ({ char coop_fmt_[1024]; gt4_host_sprintf(coop_fmt_, __VA_ARGS__); coop_fmt_put((to), (unsigned)(n), coop_fmt_); })
#else
int snprintf(char *, unsigned, const char *, ...);
#endif
#endif
