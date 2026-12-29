// The loading screen while shaders and pipelines are made (host/boot_screen.h), in the system's own font: boot_screen.cpp
// draws GT4's art with GDI, which a Mac hasn't got.
#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "host/boot_screen.h"

namespace
{
void Text(CGContextRef c, const char* s, double size, bool bold, double x, double y, double grey)
{
    CFStringRef text = CFStringCreateWithCString(nullptr, s, kCFStringEncodingWindowsLatin1);
    CTFontRef font = CTFontCreateUIFontForLanguage(bold ? kCTFontUIFontEmphasizedSystem : kCTFontUIFontSystem, size, nullptr);
    const CGFloat rgba[] = { grey, grey, grey, 1 };
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGColorRef colour = CGColorCreate(space, rgba);
    if (text && font && colour)
    {
        const void* keys[] = { kCTFontAttributeName, kCTForegroundColorAttributeName };
        const void* values[] = { font, colour };
        CFDictionaryRef how = CFDictionaryCreate(nullptr, keys, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFAttributedStringRef styled = CFAttributedStringCreate(nullptr, text, how);
        CTLineRef line = CTLineCreateWithAttributedString(styled);
        const double width = CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr);
        CGContextSetTextPosition(c, x - width / 2, y);
        CTLineDraw(line, c);
        CFRelease(line), CFRelease(styled), CFRelease(how);
    }
    for (CFTypeRef r : { CFTypeRef(text), CFTypeRef(font), CFTypeRef(colour), CFTypeRef(space) })
        if (r)
            CFRelease(r);
}
}

// The cockpit's dials' figures (host/cockpit_dash.cpp): Windows' Bahnschrift is a DIN, and so is this one of macOS
void gt4_mac_text(const char* s, double size, int w, int h, uint8_t* cover)
{
    std::fill_n(cover, size_t(w) * size_t(h), uint8_t(0));
    CGContextRef c = CGBitmapContextCreate(cover, size_t(w), size_t(h), 8, size_t(w), nullptr, uint32_t(kCGImageAlphaOnly));
    CFStringRef text = CFStringCreateWithCString(nullptr, s, kCFStringEncodingWindowsLatin1);
    CTFontRef font = CTFontCreateWithName(CFSTR("DINAlternate-Bold"), size, nullptr); // (the system's own font if it is gone)
    if (c && text && font)
    {
        const void* keys[] = { kCTFontAttributeName };
        const void* values[] = { font };
        CFDictionaryRef how = CFDictionaryCreate(nullptr, keys, values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFAttributedStringRef styled = CFAttributedStringCreate(nullptr, text, how);
        CTLineRef line = CTLineCreateWithAttributedString(styled);
        CGFloat up = 0, down = 0;
        const double width = CTLineGetTypographicBounds(line, &up, &down, nullptr);
        CGContextSetTextPosition(c, (w - width) / 2, (h - (up + down)) / 2 + down);
        CTLineDraw(line, c);
        CFRelease(line), CFRelease(styled), CFRelease(how);
    }
    for (CFTypeRef r : { CFTypeRef(text), CFTypeRef(font), CFTypeRef(c) })
        if (r)
            CFRelease(r);
}

bool BootScreenCompose(uint32_t w, uint32_t h, const char* title, uint32_t done, uint32_t total, const char* detail, double t, std::vector<uint8_t>& rgba)
{
    if (!w || !h)
        return false;
    rgba.resize(size_t(w) * h * 4);
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef c = CGBitmapContextCreate(rgba.data(), w, h, 8, size_t(w) * 4, space, uint32_t(kCGImageAlphaPremultipliedLast) | uint32_t(kCGBitmapByteOrder32Big));
    CGColorSpaceRelease(space);
    if (!c)
        return false;
    // (Core Graphics' y runs up from the bottom)
    const double unit = std::min(w / 16.0, h / 9.0) / 100, cx = w / 2.0, cy = h / 2.0;
    CGContextSetRGBFillColor(c, 0.035, 0.04, 0.055, 1);
    CGContextFillRect(c, CGRectMake(0, 0, w, h));
    Text(c, title, 34 * unit, true, cx, cy + 34 * unit, 0.95);
    const double bw = 560 * unit, bh = 10 * unit, bx = cx - bw / 2, by = cy - bh / 2;
    CGContextSetRGBFillColor(c, 0.16, 0.18, 0.22, 1);
    CGContextFillRect(c, CGRectMake(bx, by, bw, bh));
    const double part = total ? std::min(1.0, double(done) / total) : 0;
    CGContextSetRGBFillColor(c, 0.20, 0.47 + 0.05 * std::sin(t * 5), 0.95, 1);
    CGContextFillRect(c, CGRectMake(bx, by, bw * part, bh));
    Text(c, detail, 19 * unit, false, cx, cy - 44 * unit, 0.62);
    CGContextRelease(c);
    return true;
}
