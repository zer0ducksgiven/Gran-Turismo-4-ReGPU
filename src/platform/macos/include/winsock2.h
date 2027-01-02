// Winsock on the Mac: BSD sockets under the Windows names the host uses
#pragma once
#include "platform/macos/win32.h"
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <fcntl.h>
#include <poll.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <cerrno>
typedef int SOCKET;
typedef struct WSAData { WORD wVersion, wHighVersion; char szDescription[257], szSystemStatus[129]; } WSADATA;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define SD_SEND SHUT_WR
#define SD_RECEIVE SHUT_RD
#define SD_BOTH SHUT_RDWR
#define WSAEWOULDBLOCK EWOULDBLOCK
#define WSAEINPROGRESS EINPROGRESS
#define WSAECONNRESET ECONNRESET
#define WSAEINTR EINTR
#define MAKEWORD(a, b) ((WORD)(((BYTE)(a)) | ((WORD)((BYTE)(b))) << 8))
#define WSAPoll poll
typedef struct pollfd WSAPOLLFD;
static inline int WSAStartup(WORD, WSADATA*) { return 0; }
static inline int WSACleanup(void) { return 0; }
static inline int WSAGetLastError(void) { return errno; }
static inline int closesocket(SOCKET s) { return close(s); }
static inline int ioctlsocket(SOCKET s, long cmd, u_long* arg)
{
    if (cmd == (long)FIONBIO)
    {
        int f = fcntl(s, F_GETFL, 0);
        return fcntl(s, F_SETFL, *arg ? (f | O_NONBLOCK) : (f & ~O_NONBLOCK));
    }
    return ioctl(s, (unsigned long)cmd, arg);
}
// (its one use turns off a Windows-only error of receives)
#define IOC_VENDOR 0x18000000
#define _WSAIOW(x, y) ((x) | (y))
static inline int WSAIoctl(SOCKET, DWORD, void*, DWORD, void*, DWORD, DWORD*, void*, void*) { return 0; }
#ifdef __cplusplus
static inline int getsockname(SOCKET s, struct sockaddr* a, int* n) { socklen_t l = socklen_t(*n); int r = ::getsockname(s, a, &l); *n = int(l); return r; }
static inline int getpeername(SOCKET s, struct sockaddr* a, int* n) { socklen_t l = socklen_t(*n); int r = ::getpeername(s, a, &l); *n = int(l); return r; }
static inline int recvfrom(SOCKET s, char* b, int len, int f, struct sockaddr* a, int* n) { socklen_t l = n ? socklen_t(*n) : 0; int r = int(::recvfrom(s, b, size_t(len), f, a, n ? &l : nullptr)); if (n) *n = int(l); return r; }
static inline int getsockopt(SOCKET s, int lvl, int name, char* v, int* n) { socklen_t l = socklen_t(*n); int r = ::getsockopt(s, lvl, name, v, &l); *n = int(l); return r; }
#endif
