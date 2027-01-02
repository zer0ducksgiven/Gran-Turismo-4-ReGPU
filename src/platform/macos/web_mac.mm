// Co-op's web socket (include/winhttp.h) over NSURLSession, and the clipboard (win32.h). Built with ARC.
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
// (Foundation's BOOL is a bool, win32.h's an int)
#define BOOL WINBOOL
#include <winhttp.h>

#include <chrono>
#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>

namespace
{
struct Link // one request and the web socket it becomes: one set of events for all its handles
{
    std::mutex m;
    std::condition_variable wake;
    NSURLSession* session = nil;
    NSURLSessionWebSocketTask* task = nil;
    bool open = false, over = false;
    int status = 0;
    std::string host, url;
    std::deque<std::string> heard;
    size_t part = 0; // of the first, already handed over
    NSTimeInterval alive = 0;
};
std::mutex g_m;
std::map<uintptr_t, std::shared_ptr<Link>> g_links; // by handle
uintptr_t g_next = 0x1000;

HINTERNET Add(std::shared_ptr<Link> l)
{
    std::lock_guard lock(g_m);
    return g_links[++g_next] = std::move(l), reinterpret_cast<HINTERNET>(g_next);
}
std::shared_ptr<Link> Of(HINTERNET h)
{
    std::lock_guard lock(g_m);
    const auto it = g_links.find(reinterpret_cast<uintptr_t>(h));
    return it == g_links.end() ? nullptr : it->second;
}
std::string Narrow(LPCWSTR w) { std::string s; for (; w && *w; w++) s += char(*w); return s; } // (plain ASCII)
bool Copy(const std::string& s, LPWSTR to, DWORD& room)
{
    if (s.size() + 1 > room)
        return false;
    for (size_t i = 0; i <= s.size(); i++)
        to[i] = wchar_t(s.c_str()[i]);
    return room = DWORD(s.size()), true;
}
void Over(const std::shared_ptr<Link>& l, int status)
{
    std::lock_guard lock(l->m);
    if (!l->open && !l->over)
        l->status = status;
    l->over = true;
    l->wake.notify_all();
}
void Listen(std::shared_ptr<Link> l, NSURLSessionWebSocketTask* task) // (by value: a block keeps a reference as one, and it outlives the call)
{
    [task receiveMessageWithCompletionHandler:^(NSURLSessionWebSocketMessage* message, NSError* error) {
        if (error || !message)
            return Over(l, 0);
        std::string text;
        if (message.type == NSURLSessionWebSocketMessageTypeString)
            text = message.string.UTF8String ?: "";
        else
            text.assign(static_cast<const char*>(message.data.bytes), message.data.length);
        {
            std::lock_guard lock(l->m);
            l->heard.push_back(text);
            l->wake.notify_all();
        }
        Listen(l, task);
    }];
}
void KeepAlive(std::weak_ptr<Link> weak, NSTimeInterval every)
{
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, int64_t(every * NSEC_PER_SEC)), dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
        const auto l = weak.lock();
        if (!l)
            return;
        NSURLSessionWebSocketTask* task;
        {
            std::lock_guard lock(l->m);
            if (l->over)
                return;
            task = l->task;
        }
        [task sendPingWithPongReceiveHandler:^(NSError* error) { if (error) Over(l, 0); }];
        KeepAlive(weak, every);
    });
}
}

@interface GT4WebSocket : NSObject <NSURLSessionWebSocketDelegate>
{
@public
    std::weak_ptr<Link> link;
}
@end
@implementation GT4WebSocket
- (void)URLSession:(NSURLSession*)session webSocketTask:(NSURLSessionWebSocketTask*)task didOpenWithProtocol:(NSString*)protocol
{
    if (const auto l = link.lock())
    {
        {
            std::lock_guard lock(l->m);
            l->open = true, l->status = 101;
            l->wake.notify_all();
        }
        Listen(l, task);
    }
}
- (void)URLSession:(NSURLSession*)session webSocketTask:(NSURLSessionWebSocketTask*)task didCloseWithCode:(NSURLSessionWebSocketCloseCode)code reason:(NSData*)reason
{
    if (const auto l = link.lock())
        Over(l, 0);
}
- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didCompleteWithError:(NSError*)error
{
    if (const auto l = link.lock())
        Over(l, [task.response isKindOfClass:NSHTTPURLResponse.class] ? int(static_cast<NSHTTPURLResponse*>(task.response).statusCode) : 0);
    [session finishTasksAndInvalidate];
}
@end

BOOL WinHttpCrackUrl(LPCWSTR url, DWORD, DWORD, URL_COMPONENTS* u)
{
    const std::string s = Narrow(url);
    const size_t at = s.find("://");
    if (at == std::string::npos)
        return FALSE;
    const bool tls = s.compare(0, at, "https") == 0;
    const size_t path = s.find('/', at + 3);
    std::string host = s.substr(at + 3, path == std::string::npos ? std::string::npos : path - at - 3);
    u->nScheme = tls ? INTERNET_SCHEME_HTTPS : INTERNET_SCHEME_HTTP, u->nPort = tls ? 443 : 80;
    if (const size_t colon = host.rfind(':'); colon != std::string::npos)
        u->nPort = INTERNET_PORT(atoi(host.c_str() + colon + 1)), host.resize(colon);
    return Copy(host, u->lpszHostName, u->dwHostNameLength) && Copy(path == std::string::npos ? "/" : s.substr(path), u->lpszUrlPath, u->dwUrlPathLength);
}
HINTERNET WinHttpOpen(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD) { return Add(std::make_shared<Link>()); }
BOOL WinHttpSetTimeouts(HINTERNET, int, int, int, int) { return TRUE; } // (8 s, in WinHttpReceiveResponse)
HINTERNET WinHttpConnect(HINTERNET session, LPCWSTR host, INTERNET_PORT port, DWORD)
{
    const auto l = Of(session);
    if (!l)
        return nullptr;
    l->host = Narrow(host) + ":" + std::to_string(port);
    return Add(l);
}
HINTERNET WinHttpOpenRequest(HINTERNET connect, LPCWSTR, LPCWSTR path, LPCWSTR, LPCWSTR, LPCWSTR*, DWORD flags)
{
    const auto l = Of(connect);
    if (!l)
        return nullptr;
    l->url = (flags & WINHTTP_FLAG_SECURE ? "wss://" : "ws://") + l->host + Narrow(path);
    return Add(l);
}
BOOL WinHttpSetOption(HINTERNET h, DWORD option, void* value, DWORD)
{
    const auto l = Of(h);
    if (l && option == WINHTTP_OPTION_WEB_SOCKET_KEEPALIVE_INTERVAL)
        KeepAlive(l, *static_cast<DWORD*>(value) / 1000.0);
    return l != nullptr;
}
BOOL WinHttpSendRequest(HINTERNET h, LPCWSTR, DWORD, void*, DWORD, DWORD, DWORD_PTR)
{
    @autoreleasepool
    {
        const auto l = Of(h);
        NSURL* url = l ? [NSURL URLWithString:@(l->url.c_str())] : nil;
        if (!url)
            return FALSE;
        GT4WebSocket* events = [GT4WebSocket new];
        events->link = l;
        NSURLSessionConfiguration* how = NSURLSessionConfiguration.ephemeralSessionConfiguration;
        how.HTTPAdditionalHeaders = @{ @"User-Agent" : @"GT4ReGPU-coop" };
        NSURLSessionWebSocketTask* task;
        {
            std::lock_guard lock(l->m);
            l->session = [NSURLSession sessionWithConfiguration:how delegate:events delegateQueue:nil];
            l->task = task = [l->session webSocketTaskWithURL:url];
        }
        [task resume];
        return TRUE;
    }
}
BOOL WinHttpReceiveResponse(HINTERNET h, void*)
{
    const auto l = Of(h);
    if (!l)
        return FALSE;
    std::unique_lock lock(l->m);
    l->wake.wait_for(lock, std::chrono::seconds(10), [&] { return l->open || l->over; });
    return l->open || l->status;
}
BOOL WinHttpQueryHeaders(HINTERNET h, DWORD, LPCWSTR, void* to, DWORD*, DWORD*)
{
    const auto l = Of(h);
    if (!l)
        return FALSE;
    std::lock_guard lock(l->m);
    return *static_cast<DWORD*>(to) = DWORD(l->status), TRUE;
}
HINTERNET WinHttpWebSocketCompleteUpgrade(HINTERNET request, DWORD_PTR)
{
    const auto l = Of(request);
    return l ? Add(l) : nullptr;
}
DWORD WinHttpWebSocketReceive(HINTERNET h, void* to, DWORD room, DWORD* got, WINHTTP_WEB_SOCKET_BUFFER_TYPE* type)
{
    const auto l = Of(h);
    if (!l)
        return ERROR_INVALID_OPERATION;
    std::unique_lock lock(l->m);
    l->wake.wait(lock, [&] { return l->over || !l->heard.empty(); });
    if (l->heard.empty())
        return *got = 0, *type = WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE, NO_ERROR;
    const std::string& s = l->heard.front();
    const size_t n = std::min(size_t(room), s.size() - l->part);
    memcpy(to, s.data() + l->part, n);
    l->part += n, *got = DWORD(n);
    const bool whole = l->part == s.size();
    *type = whole ? WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE : WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE;
    if (whole)
        l->heard.pop_front(), l->part = 0;
    return NO_ERROR;
}
DWORD WinHttpWebSocketSend(HINTERNET h, WINHTTP_WEB_SOCKET_BUFFER_TYPE, void* data, DWORD n)
{
    @autoreleasepool
    {
        const auto l = Of(h);
        if (!l)
            return ERROR_INVALID_OPERATION;
        NSString* text = [[NSString alloc] initWithBytes:data length:n encoding:NSUTF8StringEncoding];
        dispatch_semaphore_t sent = dispatch_semaphore_create(0);
        NSURLSessionWebSocketTask* task;
        {
            std::lock_guard lock(l->m);
            task = l->over ? nil : l->task;
        }
        if (!task || !text)
            return ERROR_INVALID_OPERATION + 1;
        __block bool failed = false;
        [task sendMessage:[[NSURLSessionWebSocketMessage alloc] initWithString:text] completionHandler:^(NSError* error) { failed = error != nil, dispatch_semaphore_signal(sent); }];
        if (dispatch_semaphore_wait(sent, dispatch_time(DISPATCH_TIME_NOW, 10 * int64_t(NSEC_PER_SEC))))
            return ERROR_INVALID_OPERATION + 1;
        return failed ? ERROR_INVALID_OPERATION + 1 : NO_ERROR;
    }
}
// Any of its handles closed ends it, as Windows' do for whoever waits on one
BOOL WinHttpCloseHandle(HINTERNET h)
{
    std::shared_ptr<Link> l;
    {
        std::lock_guard lock(g_m);
        const auto it = g_links.find(reinterpret_cast<uintptr_t>(h));
        if (it == g_links.end())
            return FALSE;
        l = it->second, g_links.erase(it);
    }
    NSURLSessionWebSocketTask* task;
    {
        std::lock_guard lock(l->m);
        task = l->task, l->task = nil, l->over = true;
        l->wake.notify_all();
    }
    [task cancelWithCloseCode:NSURLSessionWebSocketCloseCodeNormalClosure reason:nil];
    return TRUE;
}

// ---- the clipboard ----
static std::string g_pasted;
BOOL OpenClipboard(HWND) { return TRUE; }
BOOL CloseClipboard(void) { return TRUE; }
BOOL EmptyClipboard(void) { return [NSPasteboard.generalPasteboard clearContents], TRUE; }
HANDLE GetClipboardData(UINT)
{
    @autoreleasepool
    {
        NSString* s = [NSPasteboard.generalPasteboard stringForType:NSPasteboardTypeString];
        g_pasted = s ? s.UTF8String ?: "" : "";
        return s ? g_pasted.data() : nullptr;
    }
}
HANDLE SetClipboardData(UINT, HANDLE text)
{
    @autoreleasepool
    {
        NSString* s = @(static_cast<const char*>(text));
        if (!s || ![NSPasteboard.generalPasteboard setString:s forType:NSPasteboardTypeString])
            return nullptr;
        free(text); // (the system's from here on)
        return reinterpret_cast<HANDLE>(1);
    }
}
