// macOS implementation of src/platform/macos/win32.h.
//
// Waitable objects (events, threads, timers) share one lock; each waiting thread has its own
// condition variable that the objects it waits on notify, so WaitForMultipleObjects behaves as on
// Windows without waking every waiter on every signal.
#include "platform/macos/win32.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <crt_externs.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <memory>
#include <spawn.h>
#include <sys/wait.h>
#include <thread>
#include <filesystem>
#include <mach-o/dyld.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/mach_vm.h>
#include <map>
#include <mutex>
#include <pthread.h>
#include <shared_mutex>
#include <string>
#include <cwctype>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/sysctl.h>
#include <sys/ioctl.h>
#include <execinfo.h>
#include <atomic>
#include <mach/mach.h>
#include <sys/socket.h>
#include <vector>

namespace
{
thread_local DWORD t_lastError = 0;

// ---- strings -----------------------------------------------------------------------------------
void PutUtf8(std::string& out, uint32_t c)
{
    if (c < 0x80)
        out += char(c);
    else if (c < 0x800)
        out += char(0xC0 | (c >> 6)), out += char(0x80 | (c & 0x3F));
    else if (c < 0x10000)
        out += char(0xE0 | (c >> 12)), out += char(0x80 | ((c >> 6) & 0x3F)), out += char(0x80 | (c & 0x3F));
    else
        out += char(0xF0 | (c >> 18)), out += char(0x80 | ((c >> 12) & 0x3F)), out += char(0x80 | ((c >> 6) & 0x3F)), out += char(0x80 | (c & 0x3F));
}
std::wstring Widen(const char* s, size_t n)
{
    std::wstring out;
    for (size_t i = 0; i < n;)
    {
        uint8_t b = uint8_t(s[i]);
        uint32_t c;
        int extra;
        if (b < 0x80) c = b, extra = 0;
        else if ((b & 0xE0) == 0xC0) c = b & 0x1F, extra = 1;
        else if ((b & 0xF0) == 0xE0) c = b & 0x0F, extra = 2;
        else c = b & 0x07, extra = 3;
        i++;
        for (int k = 0; k < extra && i < n; k++, i++)
            c = (c << 6) | (uint8_t(s[i]) & 0x3F);
        out += wchar_t(c);
    }
    return out;
}

// ---- waitable objects ------------------------------------------------------------------------
std::mutex g_lock;
struct Waiter
{
    std::condition_variable cv;
};
enum Kind { kEvent = 1, kThread, kTimer, kFile, kProcess };
struct Object
{
    int kind;
    std::vector<Waiter*> waiters;
    explicit Object(int k) : kind(k) {}
    virtual ~Object() = default;
    virtual bool Signaled() const { return false; }
    virtual void Consume() {}
    void Notify()
    {
        for (Waiter* w : waiters)
            w->cv.notify_one();
    }
};
struct Event : Object
{
    bool manual, state;
    Event(bool m, bool s) : Object(kEvent), manual(m), state(s) {}
    bool Signaled() const override { return state; }
    void Consume() override
    {
        if (!manual)
            state = false;
    }
};
struct Thread : Object
{
    pthread_t pt{};
    LPTHREAD_START_ROUTINE fn = nullptr;
    void* arg = nullptr;
    DWORD id = 0, exitCode = 259; // STILL_ACTIVE
    bool done = false, started = true;
    std::atomic<int> refs{1};
    Thread() : Object(kThread) {}
    bool Signaled() const override { return done; }
};
struct Timer : Object
{
    bool manual;
    bool armed = false;
    std::chrono::steady_clock::time_point due{};
    Timer(bool m) : Object(kTimer), manual(m) {}
    bool Signaled() const override { return armed && std::chrono::steady_clock::now() >= due; }
    void Consume() override
    {
        if (!manual)
            armed = false;
    }
};
struct File : Object
{
    int fd;
    bool own;
    File(int f, bool o = true) : Object(kFile), fd(f), own(o) {}
    ~File() override
    {
        if (own && fd >= 0)
            close(fd);
    }
};

std::atomic<DWORD> g_nextThreadId{1000};
thread_local Thread* t_self = nullptr;

Thread* Self()
{
    if (!t_self)
    {
        t_self = new Thread;
        t_self->pt = pthread_self();
        t_self->id = g_nextThreadId++;
        t_self->refs = 1 << 20; // never freed: the thread is not ours
    }
    return t_self;
}

Object* Obj(HANDLE h)
{
    if (!h || h == INVALID_HANDLE_VALUE)
        return nullptr;
    if (h == (HANDLE)(intptr_t)-2) // GetCurrentThread's pseudo handle
        return Self();
    return static_cast<Object*>(h);
}

void* ThreadEntry(void* p)
{
    Thread* t = static_cast<Thread*>(p);
    t_self = t;
    {
        std::unique_lock lk(g_lock);
        Waiter w;
        while (!t->started)
        {
            t->waiters.push_back(&w);
            w.cv.wait(lk);
            t->waiters.erase(std::find(t->waiters.begin(), t->waiters.end(), &w));
        }
    }
    DWORD code = t->fn(t->arg);
    std::lock_guard lk(g_lock);
    t->exitCode = code;
    t->done = true;
    t->Notify();
    return nullptr;
}

DWORD Wait(DWORD n, const HANDLE* hs, bool all, DWORD ms)
{
    std::vector<Object*> objs(n);
    for (DWORD i = 0; i < n; i++)
        if (!(objs[i] = Obj(hs[i])))
            return t_lastError = 6, WAIT_FAILED;
    using clock = std::chrono::steady_clock;
    const auto deadline = ms == INFINITE ? clock::time_point::max() : clock::now() + std::chrono::milliseconds(ms);
    std::unique_lock lk(g_lock);
    Waiter w;
    bool registered = false;
    auto unregister = [&] {
        if (registered)
            for (Object* o : objs)
                o->waiters.erase(std::find(o->waiters.begin(), o->waiters.end(), &w));
    };
    for (;;)
    {
        DWORD result = WAIT_TIMEOUT;
        if (all)
        {
            if (std::all_of(objs.begin(), objs.end(), [](Object* o) { return o->Signaled(); }))
            {
                for (Object* o : objs)
                    o->Consume();
                result = WAIT_OBJECT_0;
            }
        }
        else
            for (DWORD i = 0; i < n; i++)
                if (objs[i]->Signaled())
                {
                    objs[i]->Consume();
                    result = WAIT_OBJECT_0 + i;
                    break;
                }
        if (result != WAIT_TIMEOUT || clock::now() >= deadline)
        {
            unregister();
            return result;
        }
        if (!registered)
        {
            for (Object* o : objs)
                o->waiters.push_back(&w);
            registered = true;
        }
        // a timer becomes signaled by time passing, not by a notify
        auto until = deadline;
        for (Object* o : objs)
            if (o->kind == kTimer && static_cast<Timer*>(o)->armed)
                until = std::min(until, static_cast<Timer*>(o)->due);
        if (until == clock::time_point::max())
            w.cv.wait(lk);
        else
            w.cv.wait_until(lk, until);
    }
}

int OpenFlags(DWORD access, DWORD disposition)
{
    int f = (access & GENERIC_WRITE) ? ((access & GENERIC_READ) ? O_RDWR : O_WRONLY) : O_RDONLY;
    switch (disposition)
    {
    case CREATE_NEW: f |= O_CREAT | O_EXCL; break;
    case CREATE_ALWAYS: f |= O_CREAT | O_TRUNC; break;
    case OPEN_ALWAYS: f |= O_CREAT; break;
    case TRUNCATE_EXISTING: f |= O_TRUNC; break;
    default: break;
    }
    return f | O_CLOEXEC;
}

DWORD ErrnoToWin(int e)
{
    switch (e)
    {
    case ENOENT: return ERROR_FILE_NOT_FOUND;
    case ENOTDIR: return ERROR_PATH_NOT_FOUND;
    case EACCES: case EPERM: return ERROR_ACCESS_DENIED;
    case EEXIST: return ERROR_ALREADY_EXISTS;
    default: return 31; // ERROR_GEN_FAILURE
    }
}

int Prot(DWORD p)
{
    switch (p & 0xFF)
    {
    case PAGE_NOACCESS: return PROT_NONE;
    case PAGE_READONLY: return PROT_READ;
    case PAGE_EXECUTE: case PAGE_EXECUTE_READ: return PROT_READ | PROT_EXEC;
    case PAGE_EXECUTE_READWRITE: return PROT_READ | PROT_WRITE | PROT_EXEC;
    default: return PROT_READ | PROT_WRITE;
    }
}
std::mutex g_vmLock;
std::map<uintptr_t, size_t> g_vm; // VirtualAlloc reservations: base -> size
} // namespace

std::string gt4_narrow(const wchar_t* w)
{
    std::string out;
    if (w)
        for (; *w; w++)
            PutUtf8(out, uint32_t(*w));
    return out;
}
std::wstring gt4_widen(const char* s) { return s ? Widen(s, strlen(s)) : std::wstring(); }

// ---- C runtime ---------------------------------------------------------------------------------
int strcpy_s(char* d, size_t n, const char* s)
{
    if (!d || !n) return 22;
    size_t l = strlen(s);
    if (l >= n) { d[0] = 0; return 34; }
    memcpy(d, s, l + 1);
    return 0;
}
int strncpy_s(char* d, size_t n, const char* s, size_t count)
{
    if (!d || !n) return 22;
    size_t l = strnlen(s, count == _TRUNCATE ? n - 1 : count);
    if (l >= n) l = n - 1;
    memcpy(d, s, l);
    d[l] = 0;
    return 0;
}
int strcat_s(char* d, size_t n, const char* s)
{
    size_t l = strnlen(d, n);
    return l >= n ? 22 : strcpy_s(d + l, n - l, s);
}
int wcscpy_s(wchar_t* d, size_t n, const wchar_t* s)
{
    if (!d || !n) return 22;
    size_t l = wcslen(s);
    if (l >= n) { d[0] = 0; return 34; }
    wmemcpy(d, s, l + 1);
    return 0;
}
int wcscat_s(wchar_t* d, size_t n, const wchar_t* s)
{
    size_t l = wcsnlen(d, n);
    return l >= n ? 22 : wcscpy_s(d + l, n - l, s);
}
int wcsncpy_s(wchar_t* d, size_t n, const wchar_t* s, size_t count)
{
    if (!d || !n) return 22;
    size_t l = wcsnlen(s, count == _TRUNCATE ? n - 1 : count);
    if (l >= n) l = n - 1;
    wmemcpy(d, s, l);
    d[l] = 0;
    return 0;
}
FILE* _wfopen(const wchar_t* name, const wchar_t* mode) { return fopen(gt4_narrow(name).c_str(), gt4_narrow(mode).c_str()); }
int _wfopen_s(FILE** f, const wchar_t* name, const wchar_t* mode) { *f = _wfopen(name, mode); return *f ? 0 : errno; }
int _wremove(const wchar_t* name) { return remove(gt4_narrow(name).c_str()); }

// ---- errors, process ---------------------------------------------------------------------------
DWORD GetLastError(void) { return t_lastError; }
void SetLastError(DWORD e) { t_lastError = e; }
HANDLE GetCurrentProcess(void) { return (HANDLE)(intptr_t)-1; }
DWORD GetCurrentProcessId(void) { return DWORD(getpid()); }
void ExitProcess(UINT code) { fflush(nullptr); _exit(int(code)); }
BOOL TerminateProcess(HANDLE, UINT code) { ExitProcess(code); }
LPWSTR GetCommandLineW(void)
{
    static std::wstring line = L"gt4pc"; // the Mac main builds argv itself (src/platform/macos)
    return line.data();
}
HMODULE GetModuleHandleW(LPCWSTR) { return (HMODULE)&t_lastError; }
HMODULE GetModuleHandleA(LPCSTR) { return (HMODULE)&t_lastError; }
DWORD GetModuleFileNameA(HMODULE, LPSTR buf, DWORD size)
{
    char raw[4096];
    uint32_t n = sizeof raw;
    if (_NSGetExecutablePath(raw, &n) != 0)
        return 0;
    char real[PATH_MAX];
    const char* p = realpath(raw, real) ? real : raw;
    size_t l = strlen(p);
    if (!size) return 0;
    if (l >= size) l = size - 1;
    memcpy(buf, p, l);
    buf[l] = 0;
    return DWORD(l);
}
DWORD GetModuleFileNameW(HMODULE m, LPWSTR buf, DWORD size)
{
    char path[4096];
    if (!GetModuleFileNameA(m, path, sizeof path) || !size)
        return 0;
    std::wstring w = gt4_widen(path);
    size_t l = std::min<size_t>(w.size(), size - 1);
    wmemcpy(buf, w.c_str(), l);
    buf[l] = 0;
    return DWORD(l);
}
void OutputDebugStringA(LPCSTR s) { fputs(s, stderr); }
void OutputDebugStringW(LPCWSTR s) { fputs(gt4_narrow(s).c_str(), stderr); }
int MessageBoxA(HWND, LPCSTR text, LPCSTR caption, UINT)
{
    fprintf(stderr, "%s: %s\n", caption ? caption : "", text ? text : "");
    return 1;
}
int MessageBoxW(HWND, LPCWSTR text, LPCWSTR caption, UINT) { return MessageBoxA(nullptr, gt4_narrow(text).c_str(), gt4_narrow(caption).c_str(), 0); }
BOOL IsDebuggerPresent(void) { return FALSE; }
BOOL IsBadReadPtr(const void* p, UINT_PTR n)
{
    if (!p) return TRUE;
    mach_vm_address_t a = mach_vm_address_t(uintptr_t(p));
    mach_vm_size_t size = 0;
    vm_region_basic_info_data_64_t info;
    mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t obj;
    if (mach_vm_region(mach_task_self(), &a, &size, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info, &count, &obj) != KERN_SUCCESS)
        return TRUE;
    return a > uintptr_t(p) || uintptr_t(p) + n > a + size || !(info.protection & VM_PROT_READ);
}

// ---- environment -------------------------------------------------------------------------------
DWORD GetEnvironmentVariableA(LPCSTR name, LPSTR buf, DWORD size)
{
    const char* v = getenv(name);
    if (!v) { t_lastError = 203; return 0; } // ERROR_ENVVAR_NOT_FOUND
    size_t l = strlen(v);
    if (l + 1 > size) return DWORD(l + 1);
    memcpy(buf, v, l + 1);
    return DWORD(l);
}
DWORD GetEnvironmentVariableW(LPCWSTR name, LPWSTR buf, DWORD size)
{
    const char* v = getenv(gt4_narrow(name).c_str());
    if (!v) { t_lastError = 203; return 0; }
    std::wstring w = gt4_widen(v);
    if (w.size() + 1 > size) return DWORD(w.size() + 1);
    wmemcpy(buf, w.c_str(), w.size() + 1);
    return DWORD(w.size());
}
BOOL SetEnvironmentVariableA(LPCSTR name, LPCSTR value) { return (value ? setenv(name, value, 1) : unsetenv(name)) == 0; }
BOOL SetEnvironmentVariableW(LPCWSTR name, LPCWSTR value)
{
    return SetEnvironmentVariableA(gt4_narrow(name).c_str(), value ? gt4_narrow(value).c_str() : nullptr);
}
int WideCharToMultiByte(UINT, DWORD, LPCWSTR w, int wn, LPSTR s, int sn, LPCSTR, BOOL*)
{
    std::string out;
    size_t n = wn < 0 ? wcslen(w) + 1 : size_t(wn);
    for (size_t i = 0; i < n; i++)
        PutUtf8(out, uint32_t(w[i]));
    if (!sn) return int(out.size());
    if (int(out.size()) > sn) return 0;
    memcpy(s, out.data(), out.size());
    return int(out.size());
}
int MultiByteToWideChar(UINT, DWORD, LPCSTR s, int sn, LPWSTR w, int wn)
{
    std::wstring out = Widen(s, sn < 0 ? strlen(s) + 1 : size_t(sn));
    if (!wn) return int(out.size());
    if (int(out.size()) > wn) return 0;
    wmemcpy(w, out.data(), out.size());
    return int(out.size());
}

// ---- time --------------------------------------------------------------------------------------
BOOL QueryPerformanceCounter(LARGE_INTEGER* c)
{
    c->QuadPart = LONGLONG(mach_absolute_time());
    return TRUE;
}
BOOL QueryPerformanceFrequency(LARGE_INTEGER* f)
{
    static const LONGLONG freq = [] {
        mach_timebase_info_data_t tb;
        mach_timebase_info(&tb);
        return LONGLONG(1000000000.0 * tb.denom / tb.numer + 0.5);
    }();
    f->QuadPart = freq;
    return TRUE;
}
ULONGLONG GetTickCount64(void) { return ULONGLONG(clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000000); }
DWORD GetTickCount(void) { return DWORD(GetTickCount64()); }
void GetSystemTimeAsFileTime(LPFILETIME ft)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    uint64_t t = (uint64_t(ts.tv_sec) + 11644473600ull) * 10000000ull + uint64_t(ts.tv_nsec) / 100;
    ft->dwLowDateTime = DWORD(t);
    ft->dwHighDateTime = DWORD(t >> 32);
}
void GetSystemTimePreciseAsFileTime(LPFILETIME ft) { GetSystemTimeAsFileTime(ft); }
static void FillSystemTime(SYSTEMTIME* st, bool local)
{
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    time_t t = tv.tv_sec;
    struct tm tm;
    local ? localtime_r(&t, &tm) : gmtime_r(&t, &tm);
    st->wYear = WORD(tm.tm_year + 1900);
    st->wMonth = WORD(tm.tm_mon + 1);
    st->wDayOfWeek = WORD(tm.tm_wday);
    st->wDay = WORD(tm.tm_mday);
    st->wHour = WORD(tm.tm_hour);
    st->wMinute = WORD(tm.tm_min);
    st->wSecond = WORD(tm.tm_sec);
    st->wMilliseconds = WORD(tv.tv_usec / 1000);
}
void GetLocalTime(SYSTEMTIME* st) { FillSystemTime(st, true); }
void GetSystemTime(SYSTEMTIME* st) { FillSystemTime(st, false); }
void Sleep(DWORD ms)
{
    if (ms == 0)
        sched_yield();
    else
        usleep(useconds_t(ms) * 1000);
}
DWORD SleepEx(DWORD ms, BOOL) { Sleep(ms); return 0; }

// ---- handles -----------------------------------------------------------------------------------
BOOL CloseHandle(HANDLE h)
{
    Object* o = Obj(h);
    if (!o || o == t_self || h == GetCurrentProcess())
        return o != nullptr;
    if (o->kind == kThread)
    {
        Thread* t = static_cast<Thread*>(o);
        if (--t->refs == 0)
        {
            // a running thread keeps its object (ThreadEntry writes to it); finished ones go
            std::lock_guard lk(g_lock);
            if (t->done)
            {
                pthread_detach(t->pt);
                delete t;
            }
            else
                pthread_detach(t->pt);
        }
        return TRUE;
    }
    std::lock_guard lk(g_lock);
    delete o;
    return TRUE;
}
HANDLE CreateEventW(LPSECURITY_ATTRIBUTES, BOOL manual, BOOL initial, LPCWSTR) { return new Event(manual, initial); }
HANDLE CreateEventA(LPSECURITY_ATTRIBUTES, BOOL manual, BOOL initial, LPCSTR) { return new Event(manual, initial); }
BOOL SetEvent(HANDLE h)
{
    std::lock_guard lk(g_lock);
    Event* e = static_cast<Event*>(Obj(h));
    if (!e || e->kind != kEvent) return FALSE;
    e->state = true;
    e->Notify();
    return TRUE;
}
BOOL ResetEvent(HANDLE h)
{
    std::lock_guard lk(g_lock);
    Event* e = static_cast<Event*>(Obj(h));
    if (!e || e->kind != kEvent) return FALSE;
    e->state = false;
    return TRUE;
}
DWORD WaitForSingleObject(HANDLE h, DWORD ms) { return Wait(1, &h, false, ms); }
DWORD WaitForMultipleObjects(DWORD n, const HANDLE* hs, BOOL all, DWORD ms) { return Wait(n, hs, all, ms); }
HANDLE CreateThread(LPSECURITY_ATTRIBUTES, SIZE_T stack, LPTHREAD_START_ROUTINE fn, LPVOID arg, DWORD flags, LPDWORD id)
{
    Thread* t = new Thread;
    t->fn = fn;
    t->arg = arg;
    t->id = g_nextThreadId++;
    t->started = !(flags & CREATE_SUSPENDED);
    t->refs = 2; // the caller's handle and the running thread
    pthread_attr_t a;
    pthread_attr_init(&a);
    size_t size = std::max<size_t>(stack ? stack : (1u << 20), 512u << 10);
    size = (size + 16383) & ~size_t(16383);
    pthread_attr_setstacksize(&a, size);
    int rc = pthread_create(&t->pt, &a, ThreadEntry, t);
    pthread_attr_destroy(&a);
    if (rc)
    {
        delete t;
        t_lastError = 8; // ERROR_NOT_ENOUGH_MEMORY
        return nullptr;
    }
    if (id)
        *id = t->id;
    return t;
}
HANDLE gt4_create_thread_on_stack(void* stack, SIZE_T size, LPTHREAD_START_ROUTINE fn, LPVOID arg)
{
    Thread* t = new Thread;
    t->fn = fn;
    t->arg = arg;
    t->id = g_nextThreadId++;
    t->refs = 2;
    pthread_attr_t a;
    pthread_attr_init(&a);
    pthread_attr_setstack(&a, stack, size);
    int rc = pthread_create(&t->pt, &a, ThreadEntry, t);
    pthread_attr_destroy(&a);
    if (rc)
    {
        delete t;
        return nullptr;
    }
    return t;
}
void ExitThread(DWORD code)
{
    Thread* t = Self();
    {
        std::lock_guard lk(g_lock);
        t->exitCode = code;
        t->done = true;
        t->Notify();
    }
    pthread_exit(nullptr);
}
HANDLE GetCurrentThread(void) { return (HANDLE)(intptr_t)-2; }
DWORD GetCurrentThreadId(void) { return Self()->id; }
DWORD GetThreadId(HANDLE h)
{
    Object* o = Obj(h);
    return o && o->kind == kThread ? static_cast<Thread*>(o)->id : 0;
}
BOOL SwitchToThread(void) { sched_yield(); return TRUE; }
// Only a thread that asks for less, for itself: macOS then keeps it off the fast cores while the game wants them
// (GT4_MAC_BACKGROUND=0: not). The busy threads ask for more through hal::BusyThread.
BOOL SetThreadPriority(HANDLE h, int priority)
{
    static const bool on = !(getenv("GT4_MAC_BACKGROUND") && atoi(getenv("GT4_MAC_BACKGROUND")) == 0);
    if (on && priority < 0 && h == GetCurrentThread())
        pthread_set_qos_class_self_np(QOS_CLASS_UTILITY, 0);
    return TRUE;
}
int GetThreadPriority(HANDLE) { return 0; }
HRESULT SetThreadDescription(HANDLE h, LPCWSTR name)
{
    if (Obj(h) == Self())
        pthread_setname_np(gt4_narrow(name).substr(0, 63).c_str());
    return S_OK;
}
DWORD ResumeThread(HANDLE h)
{
    Object* o = Obj(h);
    if (!o || o->kind != kThread) return DWORD(-1);
    std::lock_guard lk(g_lock);
    Thread* t = static_cast<Thread*>(o);
    DWORD was = t->started ? 0 : 1;
    t->started = true;
    t->Notify();
    return was;
}
DWORD SuspendThread(HANDLE) { t_lastError = 50; return DWORD(-1); } // ERROR_NOT_SUPPORTED
BOOL TerminateThread(HANDLE, DWORD) { t_lastError = 50; return FALSE; }
BOOL GetExitCodeThread(HANDLE h, LPDWORD code)
{
    Object* o = Obj(h);
    if (!o || o->kind != kThread) return FALSE;
    std::lock_guard lk(g_lock);
    *code = static_cast<Thread*>(o)->exitCode;
    return TRUE;
}
BOOL SetThreadStackGuarantee(PULONG) { return TRUE; }
BOOL SetPriorityClass(HANDLE, DWORD) { return TRUE; }
BOOL DuplicateHandle(HANDLE, HANDLE src, HANDLE, HANDLE* out, DWORD, BOOL, DWORD)
{
    Object* o = Obj(src);
    if (!o) return FALSE;
    if (o->kind == kThread)
        static_cast<Thread*>(o)->refs++;
    *out = o;
    return TRUE;
}
HANDLE CreateWaitableTimerExW(LPSECURITY_ATTRIBUTES, LPCWSTR, DWORD flags, DWORD) { return new Timer(flags & CREATE_WAITABLE_TIMER_MANUAL_RESET); }
HANDLE CreateWaitableTimerW(LPSECURITY_ATTRIBUTES, BOOL manual, LPCWSTR) { return new Timer(manual); }
BOOL SetWaitableTimer(HANDLE h, const LARGE_INTEGER* due, LONG, void*, void*, BOOL)
{
    Timer* t = static_cast<Timer*>(Obj(h));
    if (!t || t->kind != kTimer) return FALSE;
    std::lock_guard lk(g_lock);
    // negative: relative, in 100 ns units; positive: absolute FILETIME
    auto now = std::chrono::steady_clock::now();
    if (due->QuadPart < 0)
        t->due = now + std::chrono::nanoseconds(-due->QuadPart * 100);
    else
    {
        FILETIME ft;
        GetSystemTimeAsFileTime(&ft);
        int64_t nowFt = (int64_t(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
        t->due = now + std::chrono::nanoseconds(std::max<int64_t>(0, due->QuadPart - nowFt) * 100);
    }
    t->armed = true;
    t->Notify();
    return TRUE;
}
BOOL SetWaitableTimerEx(HANDLE h, const LARGE_INTEGER* due, LONG period, void* a, void* b, void*, ULONG)
{
    return SetWaitableTimer(h, due, period, a, b, FALSE);
}

// ---- locks -------------------------------------------------------------------------------------
void InitializeCriticalSection(LPCRITICAL_SECTION cs) { cs->impl = new std::recursive_mutex; }
BOOL InitializeCriticalSectionAndSpinCount(LPCRITICAL_SECTION cs, DWORD) { InitializeCriticalSection(cs); return TRUE; }
void DeleteCriticalSection(LPCRITICAL_SECTION cs) { delete static_cast<std::recursive_mutex*>(cs->impl); cs->impl = nullptr; }
void EnterCriticalSection(LPCRITICAL_SECTION cs) { static_cast<std::recursive_mutex*>(cs->impl)->lock(); }
void LeaveCriticalSection(LPCRITICAL_SECTION cs) { static_cast<std::recursive_mutex*>(cs->impl)->unlock(); }
BOOL TryEnterCriticalSection(LPCRITICAL_SECTION cs) { return static_cast<std::recursive_mutex*>(cs->impl)->try_lock(); }
static std::shared_mutex* Srw(PSRWLOCK l)
{
    // SRWLOCK_INIT is all zero and needs no call: made on first use
    void* p = __atomic_load_n(&l->impl, __ATOMIC_ACQUIRE);
    if (p) return static_cast<std::shared_mutex*>(p);
    auto* m = new std::shared_mutex;
    void* expected = nullptr;
    if (__atomic_compare_exchange_n(&l->impl, &expected, (void*)m, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        return m;
    delete m;
    return static_cast<std::shared_mutex*>(expected);
}
void InitializeSRWLock(PSRWLOCK l) { l->impl = nullptr; }
void AcquireSRWLockExclusive(PSRWLOCK l) { Srw(l)->lock(); }
void ReleaseSRWLockExclusive(PSRWLOCK l) { Srw(l)->unlock(); }
void AcquireSRWLockShared(PSRWLOCK l) { Srw(l)->lock_shared(); }
void ReleaseSRWLockShared(PSRWLOCK l) { Srw(l)->unlock_shared(); }
BOOLEAN TryAcquireSRWLockExclusive(PSRWLOCK l) { return Srw(l)->try_lock(); }
static std::condition_variable_any* Cv(PCONDITION_VARIABLE c)
{
    void* p = __atomic_load_n(&c->impl, __ATOMIC_ACQUIRE);
    if (p) return static_cast<std::condition_variable_any*>(p);
    auto* v = new std::condition_variable_any;
    void* expected = nullptr;
    if (__atomic_compare_exchange_n(&c->impl, &expected, (void*)v, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        return v;
    delete v;
    return static_cast<std::condition_variable_any*>(expected);
}
void InitializeConditionVariable(PCONDITION_VARIABLE c) { c->impl = nullptr; }
BOOL SleepConditionVariableSRW(PCONDITION_VARIABLE c, PSRWLOCK l, DWORD ms, ULONG flags)
{
    std::shared_mutex* m = Srw(l);
    bool shared = flags & 1; // CONDITION_VARIABLE_LOCKMODE_SHARED
    if (shared)
    {
        std::shared_lock<std::shared_mutex> lk(*m, std::adopt_lock);
        bool ok = ms == INFINITE ? (Cv(c)->wait(lk), true) : Cv(c)->wait_for(lk, std::chrono::milliseconds(ms)) == std::cv_status::no_timeout;
        lk.release();
        if (!ok) t_lastError = 1460; // ERROR_TIMEOUT
        return ok;
    }
    std::unique_lock<std::shared_mutex> lk(*m, std::adopt_lock);
    bool ok = ms == INFINITE ? (Cv(c)->wait(lk), true) : Cv(c)->wait_for(lk, std::chrono::milliseconds(ms)) == std::cv_status::no_timeout;
    lk.release();
    if (!ok) t_lastError = 1460;
    return ok;
}
BOOL SleepConditionVariableCS(PCONDITION_VARIABLE c, LPCRITICAL_SECTION cs, DWORD ms)
{
    auto* m = static_cast<std::recursive_mutex*>(cs->impl);
    std::unique_lock<std::recursive_mutex> lk(*m, std::adopt_lock);
    bool ok = ms == INFINITE ? (Cv(c)->wait(lk), true) : Cv(c)->wait_for(lk, std::chrono::milliseconds(ms)) == std::cv_status::no_timeout;
    lk.release();
    if (!ok) t_lastError = 1460;
    return ok;
}
void WakeConditionVariable(PCONDITION_VARIABLE c) { Cv(c)->notify_one(); }
void WakeAllConditionVariable(PCONDITION_VARIABLE c) { Cv(c)->notify_all(); }

// ---- files -------------------------------------------------------------------------------------
HANDLE CreateFileA(LPCSTR name, DWORD access, DWORD, LPSECURITY_ATTRIBUTES, DWORD disposition, DWORD, HANDLE)
{
    struct stat st;
    if (!stat(name, &st) && S_ISDIR(st.st_mode))
    {
        t_lastError = ERROR_ACCESS_DENIED;
        return INVALID_HANDLE_VALUE;
    }
    int fd = open(name, OpenFlags(access, disposition), 0644);
    if (fd < 0)
    {
        t_lastError = ErrnoToWin(errno);
        return INVALID_HANDLE_VALUE;
    }
    t_lastError = (disposition == OPEN_ALWAYS || disposition == CREATE_ALWAYS) ? 0 : 0;
    return new File(fd);
}
HANDLE CreateFileW(LPCWSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disposition, DWORD flags, HANDLE t)
{
    return CreateFileA(gt4_narrow(name).c_str(), access, share, sa, disposition, flags, t);
}
static File* AsFile(HANDLE h)
{
    Object* o = Obj(h);
    return o && o->kind == kFile ? static_cast<File*>(o) : nullptr;
}
BOOL ReadFile(HANDLE h, LPVOID buf, DWORD n, LPDWORD got, LPOVERLAPPED ov)
{
    File* f = AsFile(h);
    if (got) *got = 0;
    if (!f) return FALSE;
    size_t done = 0;
    off_t at = ov ? off_t((uint64_t(ov->OffsetHigh) << 32) | ov->Offset) : -1;
    while (done < n)
    {
        ssize_t r = at >= 0 ? pread(f->fd, (char*)buf + done, n - done, at + off_t(done)) : read(f->fd, (char*)buf + done, n - done);
        if (r < 0 && errno == EINTR) continue;
        if (r < 0) { t_lastError = ErrnoToWin(errno); return FALSE; }
        if (r == 0) break;
        done += size_t(r);
    }
    if (got) *got = DWORD(done);
    if (ov) ov->InternalHigh = done;
    return TRUE;
}
BOOL WriteFile(HANDLE h, LPCVOID buf, DWORD n, LPDWORD put, LPOVERLAPPED ov)
{
    File* f = AsFile(h);
    if (put) *put = 0;
    if (!f) return FALSE;
    size_t done = 0;
    off_t at = ov ? off_t((uint64_t(ov->OffsetHigh) << 32) | ov->Offset) : -1;
    while (done < n)
    {
        ssize_t r = at >= 0 ? pwrite(f->fd, (const char*)buf + done, n - done, at + off_t(done)) : write(f->fd, (const char*)buf + done, n - done);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) { t_lastError = ErrnoToWin(errno); return FALSE; }
        done += size_t(r);
    }
    if (put) *put = DWORD(done);
    if (ov) ov->InternalHigh = done;
    return TRUE;
}
BOOL GetOverlappedResult(HANDLE, LPOVERLAPPED ov, LPDWORD n, BOOL)
{
    if (n) *n = DWORD(ov->InternalHigh);
    return TRUE;
}
BOOL SetFilePointerEx(HANDLE h, LARGE_INTEGER to, PLARGE_INTEGER out, DWORD method)
{
    File* f = AsFile(h);
    if (!f) return FALSE;
    off_t r = lseek(f->fd, off_t(to.QuadPart), method == FILE_END ? SEEK_END : method == FILE_CURRENT ? SEEK_CUR : SEEK_SET);
    if (r < 0) { t_lastError = ErrnoToWin(errno); return FALSE; }
    if (out) out->QuadPart = r;
    return TRUE;
}
DWORD SetFilePointer(HANDLE h, LONG lo, PLONG hi, DWORD method)
{
    LARGE_INTEGER to, out;
    to.QuadPart = hi ? (LONGLONG(*hi) << 32) | DWORD(lo) : LONGLONG(lo);
    if (!SetFilePointerEx(h, to, &out, method)) return INVALID_SET_FILE_POINTER;
    if (hi) *hi = LONG(out.QuadPart >> 32);
    return DWORD(out.QuadPart);
}
BOOL SetEndOfFile(HANDLE h)
{
    File* f = AsFile(h);
    if (!f) return FALSE;
    return ftruncate(f->fd, lseek(f->fd, 0, SEEK_CUR)) == 0;
}
BOOL GetFileSizeEx(HANDLE h, PLARGE_INTEGER size)
{
    File* f = AsFile(h);
    struct stat st;
    if (!f || fstat(f->fd, &st)) return FALSE;
    size->QuadPart = st.st_size;
    return TRUE;
}
DWORD GetFileSize(HANDLE h, LPDWORD hi)
{
    LARGE_INTEGER s;
    if (!GetFileSizeEx(h, &s)) return INVALID_FILE_SIZE;
    if (hi) *hi = DWORD(s.QuadPart >> 32);
    return DWORD(s.QuadPart);
}
BOOL FlushFileBuffers(HANDLE h)
{
    File* f = AsFile(h);
    return f && fsync(f->fd) == 0;
}
DWORD GetFileAttributesA(LPCSTR name)
{
    struct stat st;
    if (stat(name, &st)) { t_lastError = ErrnoToWin(errno); return INVALID_FILE_ATTRIBUTES; }
    return S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}
DWORD GetFileAttributesW(LPCWSTR name) { return GetFileAttributesA(gt4_narrow(name).c_str()); }
BOOL GetFileAttributesExW(LPCWSTR name, GET_FILEEX_INFO_LEVELS l, LPVOID out) { return GetFileAttributesExA(gt4_narrow(name).c_str(), l, out); }
LONG CompareFileTime(const FILETIME* a, const FILETIME* b)
{
    const uint64_t x = uint64_t(a->dwHighDateTime) << 32 | a->dwLowDateTime, y = uint64_t(b->dwHighDateTime) << 32 | b->dwLowDateTime;
    return x < y ? -1 : x > y;
}
BOOL GetFileAttributesExA(LPCSTR name, GET_FILEEX_INFO_LEVELS, LPVOID out)
{
    struct stat st;
    if (stat(name, &st)) { t_lastError = ErrnoToWin(errno); return FALSE; }
    auto* d = static_cast<WIN32_FILE_ATTRIBUTE_DATA*>(out);
    memset(d, 0, sizeof *d);
    d->dwFileAttributes = S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
    d->nFileSizeHigh = DWORD(uint64_t(st.st_size) >> 32);
    d->nFileSizeLow = DWORD(st.st_size);
    uint64_t t = (uint64_t(st.st_mtimespec.tv_sec) + 11644473600ull) * 10000000ull + uint64_t(st.st_mtimespec.tv_nsec) / 100;
    d->ftLastWriteTime = {DWORD(t), DWORD(t >> 32)};
    d->ftCreationTime = d->ftLastAccessTime = d->ftLastWriteTime;
    return TRUE;
}
BOOL DeleteFileA(LPCSTR name) { return unlink(name) == 0 || (t_lastError = ErrnoToWin(errno), FALSE); }
BOOL DeleteFileW(LPCWSTR name) { return DeleteFileA(gt4_narrow(name).c_str()); }
BOOL MoveFileExW(LPCWSTR from, LPCWSTR to, DWORD flags)
{
    std::string t = gt4_narrow(to);
    if (!(flags & MOVEFILE_REPLACE_EXISTING) && access(t.c_str(), F_OK) == 0)
    {
        t_lastError = ERROR_ALREADY_EXISTS;
        return FALSE;
    }
    return rename(gt4_narrow(from).c_str(), t.c_str()) == 0 || (t_lastError = ErrnoToWin(errno), FALSE);
}
BOOL MoveFileW(LPCWSTR from, LPCWSTR to) { return MoveFileExW(from, to, 0); }
BOOL CopyFileW(LPCWSTR from, LPCWSTR to, BOOL failIfExists)
{
    std::error_code ec;
    std::filesystem::copy_file(gt4_narrow(from), gt4_narrow(to),
                               failIfExists ? std::filesystem::copy_options::none : std::filesystem::copy_options::overwrite_existing, ec);
    return !ec;
}
BOOL CreateDirectoryA(LPCSTR name, LPSECURITY_ATTRIBUTES)
{
    if (mkdir(name, 0755) == 0) return TRUE;
    t_lastError = ErrnoToWin(errno);
    return FALSE;
}
BOOL CreateDirectoryW(LPCWSTR name, LPSECURITY_ATTRIBUTES sa) { return CreateDirectoryA(gt4_narrow(name).c_str(), sa); }
namespace
{
struct FoundFiles
{
    std::vector<std::pair<std::wstring, std::string>> files; // the name, the path
    size_t next = 0;
};
}
BOOL FindNextFileW(HANDLE h, WIN32_FIND_DATAW* out)
{
    auto* f = static_cast<FoundFiles*>(h);
    while (f->next < f->files.size())
    {
        const auto& [name, path] = f->files[f->next++];
        WIN32_FILE_ATTRIBUTE_DATA a;
        if (name.size() >= MAX_PATH || !GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &a))
            continue; // (gone meanwhile)
        *out = {};
        out->dwFileAttributes = a.dwFileAttributes, out->nFileSizeHigh = a.nFileSizeHigh, out->nFileSizeLow = a.nFileSizeLow;
        out->ftCreationTime = a.ftCreationTime, out->ftLastAccessTime = a.ftLastAccessTime, out->ftLastWriteTime = a.ftLastWriteTime;
        wmemcpy(out->cFileName, name.c_str(), name.size() + 1);
        return TRUE;
    }
    t_lastError = ERROR_NO_MORE_FILES;
    return FALSE;
}
HANDLE FindFirstFileW(LPCWSTR pattern, WIN32_FIND_DATAW* out)
{
    const std::filesystem::path p(gt4_narrow(pattern)); // (its folder with slashes: gt4_narrow leaves backslashes as they are)
    const std::string match = p.filename().string();
    auto f = std::make_unique<FoundFiles>();
    std::error_code ec;
    for (std::filesystem::directory_iterator it(p.parent_path(), ec), end; !ec && it != end; it.increment(ec))
        if (const std::string name = it->path().filename().string(); fnmatch(match.c_str(), name.c_str(), FNM_CASEFOLD) == 0)
            f->files.push_back({ gt4_widen(name.c_str()), it->path().string() });
    std::sort(f->files.begin(), f->files.end()); // (NTFS gives them by name)
    if (!FindNextFileW(f.get(), out))
    {
        t_lastError = ERROR_FILE_NOT_FOUND;
        return INVALID_HANDLE_VALUE;
    }
    return f.release();
}
BOOL FindClose(HANDLE h) { delete static_cast<FoundFiles*>(h); return TRUE; }
HINSTANCE ShellExecuteW(HWND, LPCWSTR, LPCWSTR file, LPCWSTR, LPCWSTR, int)
{
    std::string path = gt4_narrow(file);
    std::error_code ec;
    if (!std::filesystem::is_directory(path, ec))
        return nullptr;
    char open[] = "/usr/bin/open";
    char* args[] = { open, path.data(), nullptr };
    pid_t pid = 0;
    if (posix_spawn(&pid, open, nullptr, nullptr, args, *_NSGetEnviron()) != 0)
        return nullptr;
    std::thread([pid] { waitpid(pid, nullptr, 0); }).detach();
    return HINSTANCE(intptr_t(33)); // (above 32: opened)
}
HANDLE GetStdHandle(DWORD which)
{
    static File in(0, false), out(1, false), err(2, false);
    return which == STD_INPUT_HANDLE ? (HANDLE)&in : which == STD_OUTPUT_HANDLE ? (HANDLE)&out : which == STD_ERROR_HANDLE ? (HANDLE)&err : nullptr;
}
UINT GetPrivateProfileIntW(LPCWSTR section, LPCWSTR key, int fallback, LPCWSTR file)
{
    FILE* f = fopen(gt4_narrow(file).c_str(), "r");
    if (!f) return UINT(fallback);
    std::string want = "[" + gt4_narrow(section) + "]", k = gt4_narrow(key);
    char line[1024];
    bool in = false;
    int value = fallback;
    while (fgets(line, sizeof line, f))
    {
        char* p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '[')
        {
            in = !strncasecmp(p, want.c_str(), want.size());
            continue;
        }
        if (in && !strncasecmp(p, k.c_str(), k.size()))
        {
            char* q = p + k.size();
            while (*q == ' ' || *q == '\t') q++;
            if (*q == '=')
            {
                value = atoi(q + 1);
                break;
            }
        }
    }
    fclose(f);
    return UINT(value);
}

// ---- memory ------------------------------------------------------------------------------------
LPVOID VirtualAlloc(LPVOID at, SIZE_T size, DWORD type, DWORD protect)
{
    size = (size + 16383) & ~SIZE_T(16383);
    if (at && (type & MEM_COMMIT) && !(type & MEM_RESERVE))
    {
        // commit inside an earlier reservation
        uintptr_t a = uintptr_t(at) & ~uintptr_t(16383);
        return mprotect((void*)a, size, Prot(protect)) == 0 ? at : nullptr;
    }
    int prot = (type & MEM_COMMIT) ? Prot(protect) : PROT_NONE;
    void* p = mmap(at, size, prot, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (p == MAP_FAILED)
    {
        t_lastError = 8;
        return nullptr;
    }
    if (at && p != at)
    {
        munmap(p, size); // Windows fails rather than placing it elsewhere
        t_lastError = 487; // ERROR_INVALID_ADDRESS
        return nullptr;
    }
    std::lock_guard lk(g_vmLock);
    g_vm[uintptr_t(p)] = size;
    return p;
}
BOOL VirtualFree(LPVOID at, SIZE_T size, DWORD type)
{
    if (type & MEM_RELEASE)
    {
        std::lock_guard lk(g_vmLock);
        auto it = g_vm.find(uintptr_t(at));
        if (it == g_vm.end()) return FALSE;
        munmap(at, it->second);
        g_vm.erase(it);
        return TRUE;
    }
    // decommit: give the pages back, keep the range reserved
    return mmap(at, size, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0) != MAP_FAILED;
}
BOOL VirtualProtect(LPVOID at, SIZE_T size, DWORD protect, PDWORD old)
{
    if (old) *old = PAGE_READWRITE;
    uintptr_t a = uintptr_t(at) & ~uintptr_t(16383);
    size_t n = (uintptr_t(at) + size - a + 16383) & ~size_t(16383);
    return mprotect((void*)a, n, Prot(protect)) == 0;
}
SIZE_T VirtualQuery(LPCVOID at, MEMORY_BASIC_INFORMATION* out, SIZE_T)
{
    mach_vm_address_t a = mach_vm_address_t(uintptr_t(at));
    mach_vm_size_t size = 0;
    vm_region_basic_info_data_64_t info;
    mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t obj;
    memset(out, 0, sizeof *out);
    if (mach_vm_region(mach_task_self(), &a, &size, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info, &count, &obj) != KERN_SUCCESS || a > uintptr_t(at))
    {
        out->BaseAddress = (PVOID)(uintptr_t(at) & ~uintptr_t(16383));
        out->RegionSize = a > uintptr_t(at) ? SIZE_T(a - uintptr_t(at)) : 16384;
        out->State = MEM_FREE;
        out->Protect = PAGE_NOACCESS;
        return sizeof *out;
    }
    out->BaseAddress = out->AllocationBase = (PVOID)uintptr_t(a);
    out->RegionSize = SIZE_T(size);
    out->State = info.protection ? MEM_COMMIT : MEM_RESERVE;
    out->Protect = !info.protection ? PAGE_NOACCESS
                   : (info.protection & VM_PROT_WRITE) ? ((info.protection & VM_PROT_EXECUTE) ? PAGE_EXECUTE_READWRITE : PAGE_READWRITE)
                   : (info.protection & VM_PROT_EXECUTE) ? PAGE_EXECUTE_READ : PAGE_READONLY;
    out->Type = info.shared ? MEM_MAPPED : MEM_PRIVATE;
    return sizeof *out;
}
BOOL FlushInstructionCache(HANDLE, LPCVOID p, SIZE_T n)
{
    __builtin___clear_cache((char*)p, (char*)p + n);
    return TRUE;
}

// ---- odds and ends -----------------------------------------------------------------------------
int strncat_s(char* d, size_t n, const char* s, size_t count)
{
    size_t l = strnlen(d, n);
    if (l >= n) return 22;
    return strncpy_s(d + l, n - l, s, count);
}
BOOL CancelWaitableTimer(HANDLE h)
{
    Timer* t = static_cast<Timer*>(Obj(h));
    if (!t || t->kind != kTimer) return FALSE;
    std::lock_guard lk(g_lock);
    t->armed = false;
    return TRUE;
}
BOOL SystemTimeToFileTime(const SYSTEMTIME* st, LPFILETIME ft)
{
    struct tm tm = {};
    tm.tm_year = st->wYear - 1900;
    tm.tm_mon = st->wMonth - 1;
    tm.tm_mday = st->wDay;
    tm.tm_hour = st->wHour;
    tm.tm_min = st->wMinute;
    tm.tm_sec = st->wSecond;
    uint64_t t = (uint64_t(timegm(&tm)) + 11644473600ull) * 10000000ull + uint64_t(st->wMilliseconds) * 10000ull;
    ft->dwLowDateTime = DWORD(t);
    ft->dwHighDateTime = DWORD(t >> 32);
    return TRUE;
}
BOOL FileTimeToSystemTime(const FILETIME* ft, SYSTEMTIME* st)
{
    uint64_t t = (uint64_t(ft->dwHighDateTime) << 32) | ft->dwLowDateTime;
    time_t secs = time_t(t / 10000000ull - 11644473600ull);
    struct tm tm;
    gmtime_r(&secs, &tm);
    st->wYear = WORD(tm.tm_year + 1900);
    st->wMonth = WORD(tm.tm_mon + 1);
    st->wDayOfWeek = WORD(tm.tm_wday);
    st->wDay = WORD(tm.tm_mday);
    st->wHour = WORD(tm.tm_hour);
    st->wMinute = WORD(tm.tm_min);
    st->wSecond = WORD(tm.tm_sec);
    st->wMilliseconds = WORD((t / 10000ull) % 1000);
    return TRUE;
}
BOOL GlobalMemoryStatusEx(MEMORYSTATUSEX* m)
{
    uint64_t total = 0;
    size_t len = sizeof total;
    sysctlbyname("hw.memsize", &total, &len, nullptr, 0);
    vm_statistics64_data_t vm;
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    uint64_t avail = 0;
    if (host_statistics64(mach_host_self(), HOST_VM_INFO64, (host_info64_t)&vm, &count) == KERN_SUCCESS)
        avail = uint64_t(vm.free_count + vm.inactive_count) * uint64_t(vm_page_size);
    m->ullTotalPhys = total;
    m->ullAvailPhys = avail;
    m->dwMemoryLoad = total ? DWORD(100 - avail * 100 / total) : 0;
    m->ullTotalPageFile = m->ullAvailPageFile = 0;
    m->ullTotalVirtual = m->ullAvailVirtual = 1ull << 47;
    m->ullAvailExtendedVirtual = 0;
    return TRUE;
}
HANDLE GetProcessHeap(void) { return (HANDLE)&g_vm; }
LPVOID HeapAlloc(HANDLE, DWORD flags, SIZE_T n) { return (flags & HEAP_ZERO_MEMORY) ? calloc(1, n) : malloc(n); }
BOOL HeapFree(HANDLE, DWORD, LPVOID p) { free(p); return TRUE; }

HANDLE CreateFileW(const char* name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disposition, DWORD flags, HANDLE t)
{
    return CreateFileA(name, access, share, sa, disposition, flags, t);
}
DWORD GetFileAttributesW(const char* name) { return GetFileAttributesA(name); }
BOOL GetFileAttributesExW(const char* name, GET_FILEEX_INFO_LEVELS l, LPVOID out) { return GetFileAttributesExW(gt4_widen(name).c_str(), l, out); }
BOOL DeleteFileW(const char* name) { return DeleteFileA(name); }
BOOL MoveFileExW(const char* from, const char* to, DWORD flags) { return MoveFileExW(gt4_widen(from).c_str(), gt4_widen(to).c_str(), flags); }
BOOL CopyFileW(const char* from, const char* to, BOOL failIfExists) { return CopyFileW(gt4_widen(from).c_str(), gt4_widen(to).c_str(), failIfExists); }
BOOL CreateDirectoryW(const char* name, LPSECURITY_ATTRIBUTES sa) { return CreateDirectoryA(name, sa); }
UINT GetPrivateProfileIntW(LPCWSTR section, LPCWSTR key, int fallback, const char* file) { return GetPrivateProfileIntW(section, key, fallback, gt4_widen(file).c_str()); }
FILE* _wfopen(const char* name, const wchar_t* mode) { return fopen(name, gt4_narrow(mode).c_str()); }
int _wfopen_s(FILE** f, const char* name, const wchar_t* mode) { *f = _wfopen(name, mode); return *f ? 0 : errno; }
int _wremove(const char* name) { return remove(name); }

int _wcsicmp(const char* a, const wchar_t* b) { return strcasecmp(a, gt4_narrow(b).c_str()); }
int _wcsicmp(const char* a, const char* b) { return strcasecmp(a, b); }
void* NtCurrentTeb(void)
{
    thread_local NT_TIB tib = [] {
        NT_TIB t{};
        pthread_t self = pthread_self();
        t.StackBase = pthread_get_stackaddr_np(self); // the top: stacks grow down
        t.StackLimit = (char*)t.StackBase - pthread_get_stacksize_np(self);
        return t;
    }();
    return &tib;
}

BOOL PeekNamedPipe(HANDLE h, LPVOID, DWORD, LPDWORD, LPDWORD avail, LPDWORD)
{
    File* f = AsFile(h);
    int n = 0;
    if (!f || ioctl(f->fd, FIONREAD, &n) < 0)
        return FALSE;
    char probe;
    if (n == 0 && recv(f->fd, &probe, 1, MSG_PEEK | MSG_DONTWAIT) == 0)
        return FALSE; // the other end has gone
    if (avail) *avail = DWORD(n);
    return TRUE;
}
HANDLE gt4_file_from_fd(int fd) { return fd >= 0 ? new File(fd) : INVALID_HANDLE_VALUE; }

// The Mac window (src/platform/macos, SDL3) sets these; until it exists, no window and no keys
static std::atomic<HWND> g_window{ nullptr };
static std::atomic<bool> g_focused{ false };
static std::atomic<uint8_t> g_keys[256];
void gt4_mac_window_set(HWND w, bool focused) { g_window = w, g_focused = focused; }
void gt4_mac_key(int vk, bool down) { if (vk >= 0 && vk < 256) g_keys[vk] = down; }
SHORT GetAsyncKeyState(int vk) { return vk >= 0 && vk < 256 && g_keys[vk] ? SHORT(0x8000) : 0; }
HWND GetForegroundWindow(void) { return g_focused ? g_window.load() : nullptr; }
BOOL PostMessageW(HWND, UINT, WPARAM, LPARAM) { return FALSE; }
BOOL GetClientRect(HWND, RECT* r) { *r = { 0, 0, 640, 448 }; return TRUE; }
DWORD GetWindowThreadProcessId(HWND w, LPDWORD pid) { if (pid) *pid = w ? GetCurrentProcessId() : 0; return 0; }
// XInput's library is the SDL3 gamepad stand-in (src/platform/macos/sdl_host.cpp); nothing else loads
HMODULE gt4_mac_xinput_module() { static char tag; return reinterpret_cast<HMODULE>(&tag); }
HMODULE LoadLibraryW(LPCWSTR name)
{
    if (!name)
        return nullptr;
    std::wstring n(name);
    for (auto& c : n)
        c = wchar_t(towlower(c));
    return n.rfind(L"xinput", 0) == 0 ? gt4_mac_xinput_module() : nullptr;
}
PVOID AddVectoredExceptionHandler(ULONG, PVECTORED_EXCEPTION_HANDLER h) { return (PVOID)h; }
ULONG RemoveVectoredExceptionHandler(PVOID) { return 1; }
BOOL GetThreadContext(HANDLE, CONTEXT*) { return FALSE; }
BOOL SetThreadContext(HANDLE, const CONTEXT*) { return FALSE; }
void RaiseException(DWORD code, DWORD, DWORD, const ULONG_PTR*) { fprintf(stderr, "RaiseException 0x%X\n", unsigned(code)); abort(); }
USHORT RtlCaptureStackBackTrace(ULONG skip, ULONG n, PVOID* frames, PULONG)
{
    void* all[128];
    int got = backtrace(all, 128);
    USHORT k = 0;
    for (int i = int(skip) + 1; i < got && k < n; i++)
        frames[k++] = all[i];
    return k;
}
BOOL GetThreadTimes(HANDLE, LPFILETIME, LPFILETIME, LPFILETIME kernel, LPFILETIME user)
{
    // the calling thread's times only (the profiler's use)
    mach_msg_type_number_t count = THREAD_BASIC_INFO_COUNT;
    thread_basic_info_data_t info{};
    if (thread_info(mach_thread_self(), THREAD_BASIC_INFO, (thread_info_t)&info, &count) != KERN_SUCCESS)
        return FALSE;
    auto put = [](LPFILETIME f, time_value_t t) {
        if (!f) return;
        const uint64_t v = (uint64_t(t.seconds) * 1000000 + uint64_t(t.microseconds)) * 10;
        f->dwLowDateTime = DWORD(v), f->dwHighDateTime = DWORD(v >> 32);
    };
    put(kernel, info.system_time), put(user, info.user_time);
    return TRUE;
}
