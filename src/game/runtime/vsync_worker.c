/* 0x0055EB50: the per-VBLANK worker thread that func_0055EC60 starts. It creates a semaphore
 * (0x654A40), installs 0x55EB08 as a VBLANK-start handler (which signals it, with a pending count
 * at 0x654A3C capped at 2), then, while 0x654A38 stays set, waits for each VBLANK and runs the
 * per-frame updates func_00547B58 and func_00568080 (pad state among them). On exit it drains the
 * last signal, removes the handler and deletes the semaphore. Translated from the asm. */
int func_005782E8(int a0, int a1, int, int, int, int, int, int); /* create sema (a0, max) */
int func_00578500(int sema, int, int, int, int, int, int, int);  /* wait sema */
int func_005783A0(int sema, int, int, int, int, int, int, int);  /* delete sema */
int func_005B72A8(void);                                       /* DIntr: 1 when they were enabled */
int func_005AD980(int cause, int handler, int next, int arg);  /* AddIntcHandler */
int func_005AD9A0(int cause, int id, int, int);                /* RemoveIntcHandler */
int func_0055EB08(void);
void func_00547B58(void);
void func_00568080(int, int, int, int, int, int, int);

void game_55EB50(void) __asm__("_func_0055EB50");
void game_55EB50(void)
{
    volatile int *running = (volatile int *)0x00654A38;
    volatile int *pending = (volatile int *)0x00654A3C;
    int *sema = (int *)0x00654A40;
    int handler;

    *sema = func_005782E8(0, 0xFF, 0, 0, 0, 0, 0, 0);
    handler = func_005AD980(2, (int)func_0055EB08, -1, 0);
    while (*running)
    {
        func_00578500(*sema, 0, 0, 0, 0, 0, 0, 0);
        func_005B72A8(); /* the original's ei after this is a no-op natively */
        (*pending)--;
        func_00547B58();
        func_00568080(0, 0, 0, 0, 0, 0, 0);
    }
    func_00578500(*sema, 0, 0, 0, 0, 0, 0, 0);
    func_005B72A8();
    (*pending)--;
    func_005AD9A0(2, handler, 0, 0);
    func_005783A0(*sema, 0, 0, 0, 0, 0, 0, 0);
}
