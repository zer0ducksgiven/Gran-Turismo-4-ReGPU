/* The EE side of SIF RPC, natively: calls go straight to the host's IOP servers (src/hal/iop.cpp)
 * instead of through SIF DMA, the IOP and its interrupt. Client layout as func_005B17D0's source
 * has it: +0x10 command, +0x24 server (nonzero once bound). */
typedef void (*gt4_end_fn)(void *);

int gt4_sif_bind(unsigned client, unsigned sid);
int gt4_sif_call(unsigned client, unsigned fno, unsigned mode, void *send, unsigned ssize, void *recv, unsigned rsize);
void gt4_sif_complete(unsigned fn, unsigned arg);

/* 0x005B1028 sceSifInitRpc */
void sif_InitRpc(int mode) __asm__("_func_005B1028");
void sif_InitRpc(int mode) { (void)mode; }

/* 0x005B0BB0 sceSifAddCmdHandler: no SIF commands arrive natively */
void sif_AddCmdHandler(unsigned cmd, void *fn, void *data) __asm__("_func_005B0BB0");
void sif_AddCmdHandler(unsigned cmd, void *fn, void *data) { (void)cmd; (void)fn; (void)data; }

/* 0x005B17D0 sceSifBindRpc(client, server id, mode) */
int sif_BindRpc(unsigned *client, unsigned sid, int mode) __asm__("_func_005B17D0");
int sif_BindRpc(unsigned *client, unsigned sid, int mode)
{
    (void)mode;
    client[0x10 / 4] = 0;
    client[0x24 / 4] = (unsigned)client; /* any nonzero server pointer: the bind loop ends */
    return gt4_sif_bind((unsigned)client, sid);
}

/* 0x005B19B0 sceSifCallRpc(client, fno, mode, send, ssize, recv, rsize, end, arg) */
int sif_CallRpc(unsigned *client, unsigned fno, unsigned mode, void *send, int ssize, void *recv, int rsize, gt4_end_fn end, void *arg)
    __asm__("_func_005B19B0");
int sif_CallRpc(unsigned *client, unsigned fno, unsigned mode, void *send, int ssize, void *recv, int rsize, gt4_end_fn end, void *arg)
{
    const int r = gt4_sif_call((unsigned)client, fno, mode, send, (unsigned)ssize, recv, (unsigned)rsize);
    if (end)
        gt4_sif_complete((unsigned)end, (unsigned)arg); /* runs at the next kernel entry, as the reply interrupt would */
    return r;
}

/* 0x560778: binds the PDI SPU2 sound driver (server 0x046D046D, client 0x873F00), checks its
   version (function 0xC answers 0x010Bxxxx in word 1), creates the driver semaphore (0x654A88)
   and, when 0x654A80 asks for it, uploads the 0x160-byte block at 0x874180 (function 0x12).
   The original spins forever when the driver is missing or the wrong version. */
int sdk_CreateSema(int *sema) __asm__("_func_005ADCA0");
int snd_560778(void) __asm__("_func_00560778");
int snd_560778(void)
{
    unsigned *client = (unsigned *)0x873F00;
    char *buf = (char *)0x873F40;
    sif_InitRpc(0);
    *(unsigned *)0x654A84 = 0x20874300;
    *(unsigned *)0x20874300 = 0;
    while (sif_BindRpc(client, 0x046D046D, 0) < 0 || !client[0x24 / 4])
        ;
    *(unsigned *)(buf + 4) = 0;
    *(unsigned *)(buf + 0x5C) = 0x874300;
    while (sif_CallRpc(client, 0xC, 0, buf, 0x240, buf, 0x240, 0, 0))
        ;
    if ((*(unsigned *)(buf + 4) & 0xFFFF0000u) != 0x010B0000u)
        for (;;)
            ; /* as the original: no usable sound driver */
    if (*(int *)0x654A88 == -1) {
        int sema[6] = {0, 1, 1, 0, 0, 0};
        int id = sdk_CreateSema(sema);
        *(int *)0x654A88 = id;
        if (id == -1)
            for (;;)
                ;
    }
    if (*(int *)0x654A80) {
        unsigned i;
        for (i = 0; i < 0x160; i++)
            ((char *)0x873FB0)[i] = ((char *)0x874180)[i];
        sif_CallRpc(client, 0x12, 0, buf, 0x240, buf, 0x240, 0, 0);
        *(int *)0x654A80 = 0;
    }
    return 0;
}

/* 0x590978: one-time IOP-side init over raw SIF commands (handler 0x80000018, command
   0x80000001, then a spin until SIF register 1 is set by the IOP's reply). The native IOP
   services need none of it, and nothing sets that register here. */
int sif_590978(void) __asm__("_func_00590978");
int sif_590978(void) { return 0; }
