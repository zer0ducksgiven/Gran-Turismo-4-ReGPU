// The subset of Win32 the host code uses, on macOS (POSIX + Mach). Grown from the compiler's
// complaints: tools/macos/build_host.py lists what each file still misses. Behaviour follows Win32
// where the host relies on it (auto-reset events, handle waits, file sharing ignored); anything
// Windows-only by nature (thread contexts, CPU sets, debug registers) reports failure, and the host
// code that needs it is under #if !GT4_MACOS.
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <ctime>
#include <strings.h>
#include <unistd.h>
#include <sched.h>

#ifndef GT4_MACOS
#define GT4_MACOS 1
#endif

// ---- types ---------------------------------------------------------------------------------------
typedef uint8_t BYTE, UCHAR, *PUCHAR, *PBYTE, *LPBYTE, BOOLEAN;
typedef uint16_t WORD, USHORT;
typedef uint32_t DWORD, *LPDWORD, *PDWORD, UINT, ULONG, *PULONG;
typedef int32_t LONG, INT, *PLONG;
typedef int64_t LONGLONG, LONG64, INT64;
typedef uint64_t ULONGLONG, DWORD64, ULONG64, UINT64, DWORD_PTR;
typedef uintptr_t ULONG_PTR, UINT_PTR, SIZE_T, *PSIZE_T;
typedef intptr_t LONG_PTR, INT_PTR, SSIZE_T;
typedef int BOOL;
typedef void VOID, *PVOID, *LPVOID;
typedef const void* LPCVOID;
typedef char CHAR, *LPSTR;
typedef const char* LPCSTR;
typedef wchar_t WCHAR, *LPWSTR;
typedef const wchar_t* LPCWSTR;
typedef void* HANDLE;
typedef HANDLE HMODULE, HINSTANCE, HGDIOBJ, HWND, HKEY;
typedef long HRESULT;
typedef HANDLE HGLOBAL;

typedef union _LARGE_INTEGER {
    struct { DWORD LowPart; LONG HighPart; };
    struct { DWORD LowPart; LONG HighPart; } u;
    LONGLONG QuadPart;
} LARGE_INTEGER, *PLARGE_INTEGER;
typedef union _ULARGE_INTEGER {
    struct { DWORD LowPart; DWORD HighPart; };
    ULONGLONG QuadPart;
} ULARGE_INTEGER;
typedef struct _FILETIME { DWORD dwLowDateTime, dwHighDateTime; } FILETIME, *LPFILETIME;
typedef struct _SYSTEMTIME { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; } SYSTEMTIME;
typedef struct _OVERLAPPED { ULONG_PTR Internal, InternalHigh; DWORD Offset, OffsetHigh; HANDLE hEvent; } OVERLAPPED, *LPOVERLAPPED;
typedef struct _MEMORY_BASIC_INFORMATION {
    PVOID BaseAddress, AllocationBase; DWORD AllocationProtect; SIZE_T RegionSize; DWORD State, Protect, Type;
} MEMORY_BASIC_INFORMATION;
typedef struct _WIN32_FILE_ATTRIBUTE_DATA {
    DWORD dwFileAttributes; FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime; DWORD nFileSizeHigh, nFileSizeLow;
} WIN32_FILE_ATTRIBUTE_DATA;
typedef enum { GetFileExInfoStandard } GET_FILEEX_INFO_LEVELS;
typedef DWORD (*LPTHREAD_START_ROUTINE)(LPVOID);
typedef struct _SECURITY_ATTRIBUTES { DWORD nLength; LPVOID lpSecurityDescriptor; BOOL bInheritHandle; } SECURITY_ATTRIBUTES, *LPSECURITY_ATTRIBUTES;

#define WINAPI
#define APIENTRY
#define CALLBACK
#define __stdcall
#define __cdecl
#ifndef __forceinline
#define __forceinline inline __attribute__((always_inline))
#endif
#define __declspec(x)
#define TRUE 1
#define FALSE 0
#define INFINITE 0xFFFFFFFFu
#define WAIT_OBJECT_0 0u
#define WAIT_TIMEOUT 258u
#define WAIT_FAILED 0xFFFFFFFFu
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define INVALID_FILE_SIZE 0xFFFFFFFFu
#define INVALID_SET_FILE_POINTER 0xFFFFFFFFu
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFu
#define MAX_PATH 1024
#define ERROR_SUCCESS 0
#define ERROR_FILE_NOT_FOUND 2
#define ERROR_NO_MORE_FILES 18
#define ERROR_PATH_NOT_FOUND 3
#define ERROR_ACCESS_DENIED 5
#define ERROR_ALREADY_EXISTS 183
#define ERROR_ENVVAR_NOT_FOUND 203
#define ERROR_IO_PENDING 997
#define _TRUNCATE ((size_t)-1)
#define CF_TEXT 1
#define GMEM_MOVEABLE 2
#define S_OK 0
// (long is 64 bits here: by its low 32, or 0x80004005 and all the others would count as successes)
#define SUCCEEDED(hr) ((int)(hr) >= 0)
#define FAILED(hr) ((int)(hr) < 0)
#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ 1u
#define FILE_SHARE_WRITE 2u
#define FILE_SHARE_DELETE 4u
#define CREATE_NEW 1u
#define CREATE_ALWAYS 2u
#define OPEN_EXISTING 3u
#define OPEN_ALWAYS 4u
#define TRUNCATE_EXISTING 5u
#define FILE_ATTRIBUTE_READONLY 0x1u
#define FILE_ATTRIBUTE_DIRECTORY 0x10u
#define FILE_ATTRIBUTE_NORMAL 0x80u
#define FILE_FLAG_SEQUENTIAL_SCAN 0x08000000u
#define FILE_FLAG_OVERLAPPED 0x40000000u
#define FILE_FLAG_NO_BUFFERING 0x20000000u
#define FILE_FLAG_RANDOM_ACCESS 0x10000000u
#define FILE_BEGIN 0u
#define FILE_CURRENT 1u
#define FILE_END 2u
#define MOVEFILE_REPLACE_EXISTING 1u
#define MOVEFILE_WRITE_THROUGH 8u
#define PAGE_NOACCESS 0x01u
#define PAGE_READONLY 0x02u
#define PAGE_READWRITE 0x04u
#define PAGE_EXECUTE 0x10u
#define PAGE_EXECUTE_READ 0x20u
#define PAGE_EXECUTE_READWRITE 0x40u
#define PAGE_GUARD 0x100u
#define MEM_COMMIT 0x1000u
#define MEM_RESERVE 0x2000u
#define MEM_DECOMMIT 0x4000u
#define MEM_RELEASE 0x8000u
#define MEM_FREE 0x10000u
#define MEM_PRIVATE 0x20000u
#define MEM_MAPPED 0x40000u
#define MEM_IMAGE 0x1000000u
#define CP_UTF8 65001u
#define CP_ACP 0u
#define _TRUNCATE ((size_t)-1)
#define THREAD_PRIORITY_NORMAL 0
#define THREAD_PRIORITY_ABOVE_NORMAL 1
#define THREAD_PRIORITY_HIGHEST 2
#define THREAD_PRIORITY_TIME_CRITICAL 15
#define THREAD_PRIORITY_BELOW_NORMAL (-1)
#define THREAD_PRIORITY_LOWEST (-2)
#define CREATE_SUSPENDED 0x4u
#define STACK_SIZE_PARAM_IS_A_RESERVATION 0x10000u
#define STD_INPUT_HANDLE ((DWORD)-10)
#define STD_OUTPUT_HANDLE ((DWORD)-11)
#define STD_ERROR_HANDLE ((DWORD)-12)
#define MB_OK 0u
#define MB_ICONERROR 0x10u
#define MB_ICONWARNING 0x30u

#define LOWORD(l) ((WORD)((DWORD_PTR)(l) & 0xffff))
#define HIWORD(l) ((WORD)(((DWORD_PTR)(l) >> 16) & 0xffff))
static inline void gt4_mac_yield(void) { __asm__ __volatile__("yield"); }
#define YieldProcessor() gt4_mac_yield() // (an expression, as on Windows)
#define MemoryBarrier() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#define _ReadWriteBarrier() __atomic_signal_fence(__ATOMIC_SEQ_CST)
#define _ReturnAddress() __builtin_return_address(0)
#define _AddressOfReturnAddress() ((void*)((char*)__builtin_frame_address(0) + sizeof(void*)))
#define UNREFERENCED_PARAMETER(x) (void)(x)

// ---- intrinsics ------------------------------------------------------------------------------
#if defined(__aarch64__)
static inline uint64_t __rdtsc(void) { uint64_t v; __asm__ __volatile__("mrs %0, cntvct_el0" : "=r"(v)); return v; }
#endif
static inline uint64_t _byteswap_uint64(uint64_t v) { return __builtin_bswap64(v); }
static inline uint32_t _byteswap_ulong(uint32_t v) { return __builtin_bswap32(v); }
static inline uint16_t _byteswap_ushort(uint16_t v) { return __builtin_bswap16(v); }
static inline unsigned char _BitScanForward(unsigned long* i, unsigned long m) { if (!m) return 0; *i = __builtin_ctzl(m); return 1; }
static inline unsigned char _BitScanReverse(unsigned long* i, unsigned long m) { if (!m) return 0; *i = 63 - __builtin_clzl(m); return 1; }
static inline unsigned char _BitScanForward64(unsigned long* i, uint64_t m) { if (!m) return 0; *i = __builtin_ctzll(m); return 1; }
static inline unsigned char _BitScanReverse64(unsigned long* i, uint64_t m) { if (!m) return 0; *i = 63 - __builtin_clzll(m); return 1; }
static inline unsigned __popcnt(unsigned v) { return __builtin_popcount(v); }
static inline uint64_t __popcnt64(uint64_t v) { return __builtin_popcountll(v); }
static inline uint32_t _rotl(uint32_t v, int s) { return (v << (s & 31)) | (v >> ((32 - s) & 31)); }
static inline uint32_t _rotr(uint32_t v, int s) { return (v >> (s & 31)) | (v << ((32 - s) & 31)); }
static inline uint64_t _rotl64(uint64_t v, int s) { return (v << (s & 63)) | (v >> ((64 - s) & 63)); }
#define InterlockedExchange(p, v) __atomic_exchange_n((p), (v), __ATOMIC_SEQ_CST)
#define InterlockedExchange64(p, v) __atomic_exchange_n((p), (v), __ATOMIC_SEQ_CST)
#define InterlockedExchangePointer(p, v) __atomic_exchange_n((p), (v), __ATOMIC_SEQ_CST)
#define InterlockedIncrement(p) __atomic_add_fetch((p), 1, __ATOMIC_SEQ_CST)
#define InterlockedDecrement(p) __atomic_sub_fetch((p), 1, __ATOMIC_SEQ_CST)
#define InterlockedIncrement64(p) __atomic_add_fetch((p), 1, __ATOMIC_SEQ_CST)
#define InterlockedDecrement64(p) __atomic_sub_fetch((p), 1, __ATOMIC_SEQ_CST)
#define InterlockedExchangeAdd(p, v) __atomic_fetch_add((p), (v), __ATOMIC_SEQ_CST)
#define InterlockedExchangeAdd64(p, v) __atomic_fetch_add((p), (v), __ATOMIC_SEQ_CST)
#define InterlockedAdd(p, v) __atomic_add_fetch((p), (v), __ATOMIC_SEQ_CST)
#define InterlockedAdd64(p, v) __atomic_add_fetch((p), (v), __ATOMIC_SEQ_CST)
#define InterlockedOr(p, v) __atomic_fetch_or((p), (v), __ATOMIC_SEQ_CST)
#define InterlockedAnd(p, v) __atomic_fetch_and((p), (v), __ATOMIC_SEQ_CST)
#define _InterlockedOr(p, v) __atomic_fetch_or((p), (v), __ATOMIC_SEQ_CST)
#define _InterlockedAnd(p, v) __atomic_fetch_and((p), (v), __ATOMIC_SEQ_CST)
#define _InterlockedExchange(p, v) __atomic_exchange_n((p), (v), __ATOMIC_SEQ_CST)
#define _InterlockedIncrement(p) __atomic_add_fetch((p), 1, __ATOMIC_SEQ_CST)
#define _InterlockedDecrement(p) __atomic_sub_fetch((p), 1, __ATOMIC_SEQ_CST)
#define _InterlockedExchangeAdd(p, v) __atomic_fetch_add((p), (v), __ATOMIC_SEQ_CST)
template <class T, class V, class C> static inline T InterlockedCompareExchange(volatile T* p, V v, C c)
{
    T expected = (T)c;
    __atomic_compare_exchange_n(p, &expected, (T)v, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return expected;
}
#define InterlockedCompareExchange64 InterlockedCompareExchange
#define _InterlockedCompareExchange InterlockedCompareExchange
static inline void* InterlockedCompareExchangePointer(void* volatile* p, void* v, void* c)
{
    void* expected = c;
    __atomic_compare_exchange_n(p, &expected, v, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return expected;
}

// ---- C runtime names -------------------------------------------------------------------------
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define stricmp strcasecmp
#define _strdup strdup
#define _wcsdup wcsdup
#define _snprintf snprintf
#define _vsnprintf vsnprintf
#define _snwprintf swprintf
#define _fseeki64 fseeko
#define _ftelli64 ftello
#define _getpid getpid
#define _access access
#define _isnan isnan
#define _finite isfinite
#define strtok_s strtok_r
#define wcstok_s wcstok
#define _aligned_malloc(size, align) gt4_aligned_malloc((size), (align))
#define _aligned_free free
static inline void* gt4_aligned_malloc(size_t size, size_t align) { void* p = nullptr; return posix_memalign(&p, align < sizeof(void*) ? sizeof(void*) : align, size) ? nullptr : p; }
static inline int localtime_s(struct tm* out, const time_t* t) { return localtime_r(t, out) ? 0 : 1; }
static inline int gmtime_s(struct tm* out, const time_t* t) { return gmtime_r(t, out) ? 0 : 1; }
static inline int fopen_s(FILE** f, const char* name, const char* mode) { *f = fopen(name, mode); return *f ? 0 : 1; }
int strcpy_s(char* d, size_t n, const char* s);
int strncpy_s(char* d, size_t n, const char* s, size_t count);
int strcat_s(char* d, size_t n, const char* s);
int wcscpy_s(wchar_t* d, size_t n, const wchar_t* s);
int wcscat_s(wchar_t* d, size_t n, const wchar_t* s);
int wcsncpy_s(wchar_t* d, size_t n, const wchar_t* s, size_t count);
int _wfopen_s(FILE** f, const wchar_t* name, const wchar_t* mode);
FILE* _wfopen(const wchar_t* name, const wchar_t* mode);
int _wremove(const wchar_t* name);
#define sprintf_s(buf, n, ...) snprintf((buf), (n), __VA_ARGS__)
#define vsprintf_s(buf, n, fmt, ap) vsnprintf((buf), (n), (fmt), (ap))
#define _snprintf_s(buf, n, count, ...) snprintf((buf), (n), __VA_ARGS__)
#define _vsnprintf_s(buf, n, count, fmt, ap) vsnprintf((buf), (n), (fmt), (ap))
#define swprintf_s(buf, n, ...) swprintf((buf), (n), __VA_ARGS__)
#define sscanf_s sscanf
template <size_t N> static inline int strcpy_s(char (&d)[N], const char* s) { return strcpy_s(d, N, s); }
template <size_t N> static inline int strcat_s(char (&d)[N], const char* s) { return strcat_s(d, N, s); }
template <size_t N> static inline int wcscpy_s(wchar_t (&d)[N], const wchar_t* s) { return wcscpy_s(d, N, s); }
template <size_t N> static inline int strncpy_s(char (&d)[N], const char* s, size_t c) { return strncpy_s(d, N, s, c); }
int strncat_s(char* d, size_t n, const char* s, size_t count);
template <size_t N> static inline int strncat_s(char (&d)[N], const char* s, size_t c) { return strncat_s(d, N, s, c); }
template <size_t N, class... A> static inline int sprintf_s_arr(char (&d)[N], const char* f, A... a) { return snprintf(d, N, f, a...); }

// ---- errors, process -------------------------------------------------------------------------
DWORD GetLastError(void);
void SetLastError(DWORD);
HANDLE GetCurrentProcess(void);
DWORD GetCurrentProcessId(void);
[[noreturn]] void ExitProcess(UINT code);
BOOL TerminateProcess(HANDLE, UINT code);
LPWSTR GetCommandLineW(void);
HMODULE GetModuleHandleW(LPCWSTR);
HMODULE GetModuleHandleA(LPCSTR);
DWORD GetModuleFileNameW(HMODULE, LPWSTR, DWORD);
DWORD GetModuleFileNameA(HMODULE, LPSTR, DWORD);
void OutputDebugStringA(LPCSTR);
void OutputDebugStringW(LPCWSTR);
int MessageBoxW(HWND, LPCWSTR text, LPCWSTR caption, UINT);
int MessageBoxA(HWND, LPCSTR text, LPCSTR caption, UINT);
BOOL IsDebuggerPresent(void);
BOOL IsBadReadPtr(const void*, UINT_PTR);

// ---- environment -----------------------------------------------------------------------------
DWORD GetEnvironmentVariableA(LPCSTR name, LPSTR buf, DWORD size);
DWORD GetEnvironmentVariableW(LPCWSTR name, LPWSTR buf, DWORD size);
BOOL SetEnvironmentVariableA(LPCSTR name, LPCSTR value);
BOOL SetEnvironmentVariableW(LPCWSTR name, LPCWSTR value);
// the clipboard (web_mac.mm)
BOOL OpenClipboard(HWND);
BOOL CloseClipboard(void);
BOOL EmptyClipboard(void);
HANDLE GetClipboardData(UINT format);
HANDLE SetClipboardData(UINT format, HANDLE text);
static inline HGLOBAL GlobalAlloc(UINT, SIZE_T n) { return malloc(n); }
static inline void* GlobalLock(HGLOBAL h) { return h; }
static inline BOOL GlobalUnlock(HGLOBAL) { return 1; }
static inline HGLOBAL GlobalFree(HGLOBAL h) { return free(h), nullptr; }
int WideCharToMultiByte(UINT cp, DWORD flags, LPCWSTR w, int wn, LPSTR s, int sn, LPCSTR, BOOL*);
int MultiByteToWideChar(UINT cp, DWORD flags, LPCSTR s, int sn, LPWSTR w, int wn);

// ---- time ------------------------------------------------------------------------------------
BOOL QueryPerformanceCounter(LARGE_INTEGER*);
BOOL QueryPerformanceFrequency(LARGE_INTEGER*);
DWORD GetTickCount(void);
ULONGLONG GetTickCount64(void);
void GetSystemTimeAsFileTime(LPFILETIME);
void GetSystemTimePreciseAsFileTime(LPFILETIME);
void GetLocalTime(SYSTEMTIME*);
void GetSystemTime(SYSTEMTIME*);
void Sleep(DWORD ms);
DWORD SleepEx(DWORD ms, BOOL);
static inline UINT timeBeginPeriod(UINT) { return 0; }
static inline UINT timeEndPeriod(UINT) { return 0; }

// ---- handles: events, threads, waits ---------------------------------------------------------
BOOL CloseHandle(HANDLE);
HANDLE CreateEventW(LPSECURITY_ATTRIBUTES, BOOL manualReset, BOOL initialState, LPCWSTR name);
HANDLE CreateEventA(LPSECURITY_ATTRIBUTES, BOOL manualReset, BOOL initialState, LPCSTR name);
BOOL SetEvent(HANDLE);
BOOL ResetEvent(HANDLE);
DWORD WaitForSingleObject(HANDLE, DWORD ms);
DWORD WaitForMultipleObjects(DWORD count, const HANDLE* handles, BOOL waitAll, DWORD ms);
HANDLE CreateThread(LPSECURITY_ATTRIBUTES, SIZE_T stack, LPTHREAD_START_ROUTINE fn, LPVOID arg, DWORD flags, LPDWORD id);
[[noreturn]] void ExitThread(DWORD code);
HANDLE GetCurrentThread(void);
DWORD GetCurrentThreadId(void);
DWORD GetThreadId(HANDLE);
BOOL SwitchToThread(void);
BOOL SetThreadPriority(HANDLE, int);
int GetThreadPriority(HANDLE);
HRESULT SetThreadDescription(HANDLE, LPCWSTR);
DWORD SuspendThread(HANDLE);
DWORD ResumeThread(HANDLE);
BOOL TerminateThread(HANDLE, DWORD);
BOOL GetExitCodeThread(HANDLE, LPDWORD);
BOOL SetThreadStackGuarantee(PULONG);
BOOL SetPriorityClass(HANDLE, DWORD);
BOOL DuplicateHandle(HANDLE, HANDLE src, HANDLE, HANDLE* out, DWORD, BOOL, DWORD);
#define DUPLICATE_SAME_ACCESS 2u
#define HIGH_PRIORITY_CLASS 0x80u
#define ABOVE_NORMAL_PRIORITY_CLASS 0x8000u
#define NORMAL_PRIORITY_CLASS 0x20u
// waitable timers (high resolution on Windows; a sleeping thread here)
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 2u
#define CREATE_WAITABLE_TIMER_MANUAL_RESET 1u
#define TIMER_ALL_ACCESS 0x1F0003u
HANDLE CreateWaitableTimerExW(LPSECURITY_ATTRIBUTES, LPCWSTR, DWORD flags, DWORD access);
HANDLE CreateWaitableTimerW(LPSECURITY_ATTRIBUTES, BOOL manualReset, LPCWSTR);
BOOL SetWaitableTimer(HANDLE, const LARGE_INTEGER* due, LONG period, void*, void*, BOOL);
BOOL SetWaitableTimerEx(HANDLE, const LARGE_INTEGER* due, LONG period, void*, void*, void*, ULONG);

// critical sections and slim locks
typedef struct _CRITICAL_SECTION { void* impl; } CRITICAL_SECTION, *LPCRITICAL_SECTION;
void InitializeCriticalSection(LPCRITICAL_SECTION);
BOOL InitializeCriticalSectionAndSpinCount(LPCRITICAL_SECTION, DWORD);
void DeleteCriticalSection(LPCRITICAL_SECTION);
void EnterCriticalSection(LPCRITICAL_SECTION);
void LeaveCriticalSection(LPCRITICAL_SECTION);
BOOL TryEnterCriticalSection(LPCRITICAL_SECTION);
typedef struct _SRWLOCK { void* impl; } SRWLOCK, *PSRWLOCK;
#define SRWLOCK_INIT {nullptr}
void InitializeSRWLock(PSRWLOCK);
void AcquireSRWLockExclusive(PSRWLOCK);
void ReleaseSRWLockExclusive(PSRWLOCK);
void AcquireSRWLockShared(PSRWLOCK);
void ReleaseSRWLockShared(PSRWLOCK);
BOOLEAN TryAcquireSRWLockExclusive(PSRWLOCK);
typedef struct _CONDITION_VARIABLE { void* impl; } CONDITION_VARIABLE, *PCONDITION_VARIABLE;
#define CONDITION_VARIABLE_INIT {nullptr}
void InitializeConditionVariable(PCONDITION_VARIABLE);
BOOL SleepConditionVariableSRW(PCONDITION_VARIABLE, PSRWLOCK, DWORD ms, ULONG flags);
BOOL SleepConditionVariableCS(PCONDITION_VARIABLE, LPCRITICAL_SECTION, DWORD ms);
void WakeConditionVariable(PCONDITION_VARIABLE);
void WakeAllConditionVariable(PCONDITION_VARIABLE);

// ---- files -----------------------------------------------------------------------------------
HANDLE CreateFileW(LPCWSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES, DWORD disposition, DWORD flags, HANDLE);
HANDLE CreateFileA(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES, DWORD disposition, DWORD flags, HANDLE);
BOOL ReadFile(HANDLE, LPVOID buf, DWORD n, LPDWORD got, LPOVERLAPPED);
BOOL WriteFile(HANDLE, LPCVOID buf, DWORD n, LPDWORD put, LPOVERLAPPED);
BOOL GetOverlappedResult(HANDLE, LPOVERLAPPED, LPDWORD, BOOL);
DWORD SetFilePointer(HANDLE, LONG lo, PLONG hi, DWORD method);
BOOL SetFilePointerEx(HANDLE, LARGE_INTEGER to, PLARGE_INTEGER out, DWORD method);
BOOL SetEndOfFile(HANDLE);
DWORD GetFileSize(HANDLE, LPDWORD hi);
BOOL GetFileSizeEx(HANDLE, PLARGE_INTEGER);
BOOL FlushFileBuffers(HANDLE);
DWORD GetFileAttributesW(LPCWSTR);
DWORD GetFileAttributesA(LPCSTR);
BOOL GetFileAttributesExW(LPCWSTR, GET_FILEEX_INFO_LEVELS, LPVOID);
BOOL GetFileAttributesExA(LPCSTR, GET_FILEEX_INFO_LEVELS, LPVOID);
LONG CompareFileTime(const FILETIME*, const FILETIME*);
BOOL DeleteFileW(LPCWSTR);
BOOL DeleteFileA(LPCSTR);
BOOL MoveFileExW(LPCWSTR from, LPCWSTR to, DWORD flags);
BOOL MoveFileW(LPCWSTR from, LPCWSTR to);
BOOL CopyFileW(LPCWSTR from, LPCWSTR to, BOOL failIfExists);
BOOL CreateDirectoryW(LPCWSTR, LPSECURITY_ATTRIBUTES);
BOOL CreateDirectoryA(LPCSTR, LPSECURITY_ATTRIBUTES);
typedef struct _WIN32_FIND_DATAW {
    DWORD dwFileAttributes; FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime; DWORD nFileSizeHigh, nFileSizeLow;
    WCHAR cFileName[MAX_PATH];
} WIN32_FIND_DATAW;
HANDLE FindFirstFileW(LPCWSTR pattern, WIN32_FIND_DATAW*); // (the pattern's * and ? in the last part only)
BOOL FindNextFileW(HANDLE, WIN32_FIND_DATAW*);
BOOL FindClose(HANDLE);
#define SW_SHOWNORMAL 1
HINSTANCE ShellExecuteW(HWND, LPCWSTR verb, LPCWSTR file, LPCWSTR args, LPCWSTR folder, int show); // (only opens a folder, in Finder)
HANDLE GetStdHandle(DWORD);
UINT GetPrivateProfileIntW(LPCWSTR section, LPCWSTR key, int fallback, LPCWSTR file);

// ---- memory ----------------------------------------------------------------------------------
LPVOID VirtualAlloc(LPVOID at, SIZE_T size, DWORD type, DWORD protect);
BOOL VirtualFree(LPVOID at, SIZE_T size, DWORD type);
BOOL VirtualProtect(LPVOID at, SIZE_T size, DWORD protect, PDWORD old);
SIZE_T VirtualQuery(LPCVOID at, MEMORY_BASIC_INFORMATION* out, SIZE_T size);
BOOL FlushInstructionCache(HANDLE, LPCVOID, SIZE_T);


// ---- odds and ends the host uses -------------------------------------------------------------
#define FILE_APPEND_DATA 4u
#define FILE_WRITE_DATA 2u
#define FILE_READ_DATA 1u
#define WAIT_ABANDONED 0x80u
#define STILL_ACTIVE 259u
static inline double _wtof(const wchar_t* s) { return wcstod(s, nullptr); }
static inline int _wtoi(const wchar_t* s) { return int(wcstol(s, nullptr, 10)); }
BOOL CancelWaitableTimer(HANDLE);
BOOL SystemTimeToFileTime(const SYSTEMTIME*, LPFILETIME);
BOOL FileTimeToSystemTime(const FILETIME*, SYSTEMTIME*);
typedef struct _MEMORYSTATUSEX {
    DWORD dwLength, dwMemoryLoad; ULONGLONG ullTotalPhys, ullAvailPhys, ullTotalPageFile, ullAvailPageFile, ullTotalVirtual, ullAvailVirtual, ullAvailExtendedVirtual;
} MEMORYSTATUSEX;
BOOL GlobalMemoryStatusEx(MEMORYSTATUSEX*);
typedef void* FARPROC;
FARPROC GetProcAddress(HMODULE module, LPCSTR name); // only the XInput stand-in (src/platform/macos/sdl_host.cpp) answers
HANDLE GetProcessHeap(void);
LPVOID HeapAlloc(HANDLE, DWORD, SIZE_T);
BOOL HeapFree(HANDLE, DWORD, LPVOID);
#define HEAP_ZERO_MEMORY 8u

#ifdef __cplusplus
// std::filesystem::path::c_str() is char on the Mac: the W calls take narrow (UTF-8) paths too
HANDLE CreateFileW(const char* name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES, DWORD disposition, DWORD flags, HANDLE);
DWORD GetFileAttributesW(const char*);
BOOL GetFileAttributesExW(const char*, GET_FILEEX_INFO_LEVELS, LPVOID);
BOOL DeleteFileW(const char*);
BOOL MoveFileExW(const char* from, const char* to, DWORD flags);
BOOL CopyFileW(const char* from, const char* to, BOOL failIfExists);
BOOL CreateDirectoryW(const char*, LPSECURITY_ATTRIBUTES);
UINT GetPrivateProfileIntW(LPCWSTR section, LPCWSTR key, int fallback, const char* file);
FILE* _wfopen(const char* name, const wchar_t* mode);
int _wfopen_s(FILE** f, const char* name, const wchar_t* mode);
int _wremove(const char* name);
#endif

// ---- keyboard and mouse: the Mac window (SDL3) answers these -------------------------------
typedef int16_t SHORT;
typedef uintptr_t WPARAM;
typedef intptr_t LPARAM, LRESULT;
typedef struct tagRECT { LONG left, top, right, bottom; } RECT;
typedef struct tagPOINT { LONG x, y; } POINT;
#define MAKELPARAM(l, h) ((LPARAM)(DWORD)(((WORD)(l)) | (((DWORD)(WORD)(h)) << 16)))
#define WM_MOUSEMOVE 0x0200u
#define WM_LBUTTONDOWN 0x0201u
#define WM_LBUTTONUP 0x0202u
#define WM_RBUTTONDOWN 0x0204u
#define WM_RBUTTONUP 0x0205u
#define MK_LBUTTON 1u
#define MK_RBUTTON 2u
#define VK_BACK 0x08
#define VK_TAB 0x09
#define VK_RETURN 0x0D
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_MENU 0x12
#define VK_PAUSE 0x13
#define VK_ESCAPE 0x1B
#define VK_SPACE 0x20
#define VK_PRIOR 0x21
#define VK_NEXT 0x22
#define VK_END 0x23
#define VK_HOME 0x24
#define VK_LEFT 0x25
#define VK_UP 0x26
#define VK_RIGHT 0x27
#define VK_DOWN 0x28
#define VK_INSERT 0x2D
#define VK_DELETE 0x2E
#define VK_NUMPAD0 0x60
#define VK_F1 0x70
#define VK_F2 0x71
#define VK_F3 0x72
#define VK_F4 0x73
#define VK_F5 0x74
#define VK_F6 0x75
#define VK_F7 0x76
#define VK_F8 0x77
#define VK_F9 0x78
#define VK_F10 0x79
#define VK_F11 0x7A
#define VK_F12 0x7B
#define VK_LSHIFT 0xA0
#define VK_RSHIFT 0xA1
#define VK_LCONTROL 0xA2
#define VK_RCONTROL 0xA3
#define VK_OEM_PLUS 0xBB
#define VK_OEM_COMMA 0xBC
#define VK_OEM_MINUS 0xBD
#define VK_OEM_PERIOD 0xBE
SHORT GetAsyncKeyState(int vk);
BOOL GetClientRect(HWND, RECT*);
DWORD GetWindowThreadProcessId(HWND, LPDWORD pid);
HMODULE LoadLibraryW(LPCWSTR);
// macOS window glue (src/platform/macos): the window and its focus, and key state by Windows key code
void gt4_mac_window_set(HWND w, bool focused);
void gt4_mac_key(int vk, bool down);
HWND GetForegroundWindow(void);
BOOL PostMessageW(HWND, UINT, WPARAM, LPARAM);

// ---- thread contexts and exceptions: crash reports only (no x86 registers to read here) --------
typedef struct _M128A { uint64_t Low; int64_t High; } M128A;
typedef struct _XSAVE_FORMAT { M128A XmmRegisters[16]; } XSAVE_FORMAT;
typedef struct _CONTEXT {
    DWORD ContextFlags, MxCsr, EFlags;
    DWORD64 Dr0, Dr1, Dr2, Dr3, Dr6, Dr7;
    DWORD64 Rax, Rcx, Rdx, Rbx, Rsp, Rbp, Rsi, Rdi, R8, R9, R10, R11, R12, R13, R14, R15, Rip;
    XSAVE_FORMAT FltSave;
    DWORD64 Pc, Sp, Lr, X[29]; // the arm64 registers, filled from the signal's context
} CONTEXT, *PCONTEXT;
#define CONTEXT_CONTROL 1u
#define CONTEXT_INTEGER 2u
#define CONTEXT_FLOATING_POINT 8u
#define CONTEXT_DEBUG_REGISTERS 0x10u
#define CONTEXT_FULL 0xBu
#define CONTEXT_ALL 0x1Fu
#define EXCEPTION_MAXIMUM_PARAMETERS 15
typedef struct _EXCEPTION_RECORD {
    DWORD ExceptionCode, ExceptionFlags; struct _EXCEPTION_RECORD* ExceptionRecord; PVOID ExceptionAddress; DWORD NumberParameters;
    ULONG_PTR ExceptionInformation[EXCEPTION_MAXIMUM_PARAMETERS];
} EXCEPTION_RECORD;
typedef struct _EXCEPTION_POINTERS { EXCEPTION_RECORD* ExceptionRecord; CONTEXT* ContextRecord; } EXCEPTION_POINTERS, *PEXCEPTION_POINTERS;
typedef LONG (*PVECTORED_EXCEPTION_HANDLER)(EXCEPTION_POINTERS*);
#define EXCEPTION_ACCESS_VIOLATION 0xC0000005u
#define EXCEPTION_ILLEGAL_INSTRUCTION 0xC000001Du
#define EXCEPTION_PRIV_INSTRUCTION 0xC0000096u
#define EXCEPTION_INT_DIVIDE_BY_ZERO 0xC0000094u
#define EXCEPTION_FLT_INVALID_OPERATION 0xC0000090u
#define EXCEPTION_FLT_DIVIDE_BY_ZERO 0xC000008Eu
#define EXCEPTION_STACK_OVERFLOW 0xC00000FDu
#define EXCEPTION_BREAKPOINT 0x80000003u
#define EXCEPTION_SINGLE_STEP 0x80000004u
#define EXCEPTION_GUARD_PAGE 0x80000001u
#define EXCEPTION_CONTINUE_EXECUTION (-1)
#define EXCEPTION_CONTINUE_SEARCH 0
#define EXCEPTION_EXECUTE_HANDLER 1
PVOID AddVectoredExceptionHandler(ULONG first, PVECTORED_EXCEPTION_HANDLER h);
ULONG RemoveVectoredExceptionHandler(PVOID);
BOOL GetThreadContext(HANDLE, CONTEXT*);
BOOL SetThreadContext(HANDLE, const CONTEXT*);
void RaiseException(DWORD code, DWORD flags, DWORD n, const ULONG_PTR* args);
USHORT RtlCaptureStackBackTrace(ULONG skip, ULONG n, PVOID* frames, PULONG hash);
BOOL GetThreadTimes(HANDLE, LPFILETIME, LPFILETIME, LPFILETIME kernel, LPFILETIME user);

BOOL PeekNamedPipe(HANDLE, LPVOID, DWORD, LPDWORD, LPDWORD avail, LPDWORD);
// macOS only: a file handle over a descriptor of the caller's (a socket, say); CloseHandle closes it
HANDLE gt4_file_from_fd(int fd);

// macOS only: a thread on a stack the caller placed (game threads' stacks lie inside the guest window)
HANDLE gt4_create_thread_on_stack(void* stack, SIZE_T size, LPTHREAD_START_ROUTINE fn, LPVOID arg);

static inline char* lstrcpynA(char* d, const char* s, int n)
{
    if (n > 0) { const size_t l = strnlen(s, size_t(n) - 1); memcpy(d, s, l); d[l] = 0; }
    return d;
}
#define wsprintfA sprintf
static inline int _wcsicmp(const wchar_t* a, const wchar_t* b) { return wcscasecmp(a, b); }
static inline int _wcsnicmp(const wchar_t* a, const wchar_t* b, size_t n) { return wcsncasecmp(a, b, n); }
#ifdef __cplusplus
int _wcsicmp(const char* a, const wchar_t* b); // a std::filesystem::path's c_str() against a wide literal
int _wcsicmp(const char* a, const char* b);
// NT_TIB's stack bounds, from pthreads
typedef struct _NT_TIB { void* ExceptionList; void* StackBase; void* StackLimit; } NT_TIB;
void* NtCurrentTeb(void);
#endif

// UTF-8 <-> wide helpers for the shim and the Mac platform code
#ifdef __cplusplus
#include <string>
std::string gt4_narrow(const wchar_t* w);
std::wstring gt4_widen(const char* s);
#endif
