/* The EE side of SIF RPC (sceSifInitRpc, BindRpc, CallRpc, ...) for the Spec II build. As in the retail
 * build (src/game/runtime/sif_native.c) the IOP is native: a call goes straight to its server
 * (src/hal/iop.cpp) and the end callback runs at the next kernel entry, as the reply interrupt would.
 * Addresses: the Spec II twins of the retail natives (D:/GT4_specii/measure/remap.csv). */
#include "../ee_ctx.h"

extern int gt4_sif_bind(uint32_t client, uint32_t sid);
extern int gt4_sif_call(uint32_t client, uint32_t fno, uint32_t mode, void *send, uint32_t ssize, void *recv, uint32_t rsize);
extern void gt4_sif_complete(uint32_t fn, uint32_t arg);
extern int gt4_envflag(const char *name);
extern void gt4_dbg(const char *fmt, ...);

/* 0x005DD570 sceSifInitRpc (retail 0x005B1028) */
void f_005DD570(EeCtx *c) { GP(2) = 0; }
/* 0x005DD0F8 sceSifAddCmdHandler (retail 0x005B0BB0): no SIF commands arrive natively */
void f_005DD0F8(EeCtx *c) { GP(2) = 0; }
/* 0x005DD4C0 (retail 0x005B0F78, a no-op stub there) */
void f_005DD4C0(EeCtx *c) { (void)c; }

/* 0x005DDD18 sceSifBindRpc(client, server id, mode) (retail 0x005B17D0) */
void f_005DDD18(EeCtx *c)
{
    uint32_t *client = (uint32_t *)E_PTR(G32(4));
    client[0x10 / 4] = 0;
    client[0x24 / 4] = G32(4); /* any nonzero server pointer: the bind loop ends */
    GP(2) = SX((uint32_t)gt4_sif_bind(G32(4), G32(5)));
}

/* 0x005DDEF8 sceSifCallRpc(client, fno, mode, send, ssize, recv, rsize, end, arg) (retail 0x005B19B0):
   eight arguments in a0-a3, t0-t3, the ninth on the stack */
void f_005DDEF8(EeCtx *c)
{
    const uint32_t end = G32(11), arg = *(uint32_t *)E_PTR(G32(29));
    const int r = gt4_sif_call(G32(4), G32(5), G32(6), E_PTR(G32(7)), G32(8), E_PTR(G32(9)), G32(10));
    static int logging = -1, lines;
    if (logging < 0)
        logging = gt4_envflag("GT4_SIF_LOG");
    if (logging && lines < 600) { /* GT4_SIF_LOG=1: every call, its first words out and back */
        const uint32_t *sw = (const uint32_t *)E_PTR(G32(7)), *rw = (const uint32_t *)E_PTR(G32(9));
        lines++;
        gt4_dbg("sif: client %08X fn %08X mode %u send %u [%08X %08X %08X %08X] recv %u [%08X %08X %08X %08X] end %08X ra %08X",
                G32(4), G32(5), G32(6), G32(8), G32(8) > 0 ? sw[0] : 0, G32(8) > 4 ? sw[1] : 0, G32(8) > 8 ? sw[2] : 0,
                G32(8) > 12 ? sw[3] : 0, G32(10), G32(10) > 0 ? rw[0] : 0, G32(10) > 4 ? rw[1] : 0, G32(10) > 8 ? rw[2] : 0,
                G32(10) > 12 ? rw[3] : 0, end, G32(31));
    }
    if (end)
        gt4_sif_complete(end, arg);
    GP(2) = SX((uint32_t)r);
}

/* 0x005BC478 (retail 0x00590978): one-time IOP-side init over raw SIF commands that spins until the
   IOP's reply sets SIF register 1; the native IOP services need none of it */
void f_005BC478(EeCtx *c) { GP(2) = 0; }
