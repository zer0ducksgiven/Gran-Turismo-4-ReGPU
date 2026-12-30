// From GT4 Revisited: campaign_event_art of src/gt4r/app/mod_car_pictures.cpp. MIT, see ../LICENSE.
#include "hal/campaign/editor/event_art.h"

#include "hal/campaign/core/png.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace camp::gt4r {
namespace {

using gt3r::u32;
using gt3r::u8;

std::string base64(const u8* data, size_t size) {
    static constexpr char k[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((size + 2) / 3 * 4);
    for (size_t i = 0; i < size; i += 3) {
        const u32 n = u32(data[i]) << 16 | (i + 1 < size ? u32(data[i + 1]) << 8 : 0) | (i + 2 < size ? u32(data[i + 2]) : 0);
        out += k[n >> 18], out += k[n >> 12 & 63];
        out += i + 1 < size ? k[n >> 6 & 63] : '=';
        out += i + 2 < size ? k[n & 63] : '=';
    }
    return out;
}

// GT4R's backdrop, at half its 1280 x 570 (the pane shows it far smaller); the same for every event.
const std::string& backdrop() {
    static const std::string url = [] {
        constexpr int w = 640, h = 285;
        std::vector<u32> rgba(size_t(w) * h);
        for (int py = 0; py < h; ++py)
            for (int px = 0; px < w; ++px) {
                const int x = px * 2, y = py * 2;
                const int slant = x + y * 5 / 8;
                const int light = (x + y) / 28 + std::max(0, 80 - std::abs(y - 435)) / 3;
                int stripe = 0;
                if (slant > 970) stripe = ((slant / 76 + y / 76) % 2 ? 22 : 8);
                if (slant > 913 && slant < 944) stripe = 64;
                if (slant > 897 && slant < 903) stripe = 126;
                const int r = 7 + light / 2 + stripe, g = 22 + light + stripe, b = 45 + 2 * light + stripe / 2;
                rgba[size_t(py) * w + px] = 0xff000000u | u32(r | (g << 8) | (b << 16));
            }
        const auto png = gt3r::encode_png(w, h, rgba);
        return "data:image/png;base64," + base64(png.data(), png.size());
    }();
    return url;
}

// The letter size that fits `value` in `space`, from rough widths of a sans-serif.
int fit(int em, std::string_view value, int space) {
    float width = 0;
    for (const char c : value) {
        if ((static_cast<unsigned char>(c) & 0xC0) == 0x80) continue; // (the rest of a letter)
        width += std::string_view("ijl.,:;'!| ").find(c) != std::string_view::npos ? 0.3f
                 : std::string_view("mwMW@").find(c) != std::string_view::npos    ? 0.92f
                 : (c >= 'A' && c <= 'Z') ? 0.72f
                                          : 0.57f;
    }
    width *= float(em);
    return width > float(space) ? std::max(1, int(float(em) * float(space) / width)) : em;
}

std::string escaped(std::string_view text) {
    std::string out;
    for (const char c : text)
        if (c == '&') out += "&amp;";
        else if (c == '<') out += "&lt;";
        else if (c == '>') out += "&gt;";
        else if (static_cast<unsigned char>(c) >= 0x20) out += c;
    return out;
}

} // namespace

std::string campaign_event_art_url(std::string_view name, std::string_view title, bool ticket) {
    const auto text = [](int x, int y, int size, const char* weight, const char* fill, std::string_view value) {
        return "<text x=\"" + std::to_string(x) + "\" y=\"" + std::to_string(y) + "\" font-family=\"Segoe UI, Helvetica, Arial, sans-serif\" font-size=\"" +
               std::to_string(size) + "\" font-weight=\"" + weight + "\" fill=\"" + fill + "\">" + escaped(value) + "</text>";
    };
    const std::string svg = std::string("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"") + (ticket ? "296\" height=\"132" : "640\" height=\"285") +
                            "\" viewBox=\"0 0 1280 570\" preserveAspectRatio=\"none\"><image width=\"1280\" height=\"570\" href=\"" + backdrop() +
                            "\"/><rect x=\"72\" y=\"162\" width=\"10\" height=\"37\" fill=\"#ffbe30\"/>" +
                            text(102, 197, fit(47, name, 650), "400", "#bfe3ff", name) +
                            text(68, ticket ? 379 : 327, fit(ticket ? 158 : 120, title, ticket ? 1100 : 656), "700", "#ffffff", title) + "</svg>";
    return "data:image/svg+xml;base64," + base64(reinterpret_cast<const u8*>(svg.data()), svg.size());
}

} // namespace camp::gt4r
