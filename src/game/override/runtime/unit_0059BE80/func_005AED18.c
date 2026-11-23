/* compiler: ee-gcc2.9-991111 */
/* DelayThread: block the calling thread for `microseconds` on a temporary semaphore that an alarm
 * signals.
 *
 * Port: on the EE the alarm comes from libkernel's software timer (func_005B8F38 -> func_005B8C60 /
 * func_005B8B68), which runs on the EE timer hardware (T3 compare interrupts) the port does not
 * emulate. The kernel's own SetAlarm (syscall 0x18, in hsync lines, from the host timer thread)
 * signals the semaphore instead, re-armed for delays past its 16-bit range.
 * The EE also reads COP0 Status here and fails (0x80008008) with interrupts disabled; game threads
 * run with them enabled. The import turns that mfc0 into 0, which made every DelayThread return at
 * once: Photo Lab's media thread (func_001D2C08, prio 64, polling every 16 ms) then spun and starved
 * libstream's prio-65 loader, and the screen never left its loading spinner. */
typedef struct {
    int count, max_count, initial_count, waiting_threads;
    unsigned int attributes;
    const char *option;
} SemaParameters;
extern const char D_006D2378[];
extern int func_005ADCA0(SemaParameters *); /* CreateSema */
extern int func_005ADCB0(int);              /* DeleteSema */
extern int func_005ADCD0(int);              /* iSignalSema */
extern int func_005ADCE0(int);              /* WaitSema */
extern int gt4_syscall(int number, int a0, int a1, int a2, int a3);

static void __cdecl DelayAlarm(int id, unsigned short time, unsigned int semaphore)
{
    (void)id;
    (void)time;
    func_005ADCD0((int)semaphore);
}

int func_005AED18(unsigned int microseconds)
{
    SemaParameters semaphore;
    int semaphore_id, alarm_id;
    unsigned long long hsyncs = (unsigned long long)microseconds * 1573426 / 100000000; /* 15734.26 Hz */
    semaphore.max_count = 1;
    semaphore.option = D_006D2378;
    semaphore.initial_count = 0;
    semaphore_id = func_005ADCA0(&semaphore);
    if (semaphore_id < 0)
        return (int)0x80008003U;
    if (hsyncs == 0)
        hsyncs = 1;
    while (hsyncs) {
        const unsigned int chunk = hsyncs > 0xFFFF ? 0xFFFF : (unsigned int)hsyncs;
        hsyncs -= chunk;
        alarm_id = gt4_syscall(0x18, (int)chunk, (int)(unsigned long)DelayAlarm, semaphore_id, 0);
        if (alarm_id < 0) {
            func_005ADCB0(semaphore_id);
            return alarm_id;
        }
        func_005ADCE0(semaphore_id);
    }
    func_005ADCB0(semaphore_id);
    return 0;
}
