// The sound lab: sliders for the simulated engine of the straight-six Skylines, heard as they move. It keeps them in
// engine_lab.txt beside itself; a game in the same folder follows that file (src/hal/engine_synth.cpp).
// A page (page.html) on this computer's own address, and the sound from here. Build: tools/engine-lab/build.sh
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <mmsystem.h>
#include <shellapi.h>
#undef near
#undef far
#define FIRING_ORDER_NO_APP
#include "../../third_party/firing-order/firing-order.cpp"
#include "../../src/hal/engine_shape.h"
#include "../../src/hal/engine_body.h"

#include <filesystem>
#include <fstream>
#include <future>
#include <thread>

static const char kPage[] =
#include "page.inc"
    ;

static std::mutex g_m;
static hal::ShapeSheet g_sheet;
static std::string g_notes;
static std::string g_play = "stop"; // stop, drive, idle, hold
static float g_rpm = 5000, g_gas = 1;
static bool g_even = true;
static int g_heard = -1; // a stage to hear in place of the one in hand (the "hear stock" button), -1: none
static std::atomic<float> g_shownRpm{ 0 };
static std::filesystem::path g_file;

static void Save() // (whole or not at all: the game reads it as it changes)
{
    const auto temp = std::filesystem::path(g_file).replace_extension(".new");
    {
        std::ofstream out(temp, std::ios::binary);
        out << g_sheet.Text();
        std::string notes = g_notes;
        for (char& c : notes)
            if (c == '\n' || c == '\r')
                c = ' ';
        out << "notes " << notes << "\n";
        if (!out)
            return;
    }
    for (int i = 0; i < 20 && !MoveFileExW(temp.c_str(), g_file.c_str(), MOVEFILE_REPLACE_EXISTING); i++)
        Sleep(5);
}
static void Read(std::istream& in, bool all)
{
    for (std::string line; std::getline(in, line);)
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (g_sheet.Line(line))
            continue;
        const size_t gap = line.find(' ');
        const std::string key = line.substr(0, gap), value = gap == std::string::npos ? "" : line.substr(gap + 1);
        const auto number = [&](float low, float high) { const float v = float(atof(value.c_str())); return std::isfinite(v) ? std::clamp(v, low, high) : low; };
        if (key == "notes")
            g_notes = value.substr(0, 4000);
        else if (!all)
            continue;
        else if (key == "play")
            g_play = value;
        else if (key == "rpm")
            g_rpm = number(700, 9000);
        else if (key == "gas")
            g_gas = number(0, 1);
        else if (key == "even")
            g_even = value == "1";
        else if (key == "heard")
            g_heard = int(number(-1, hal::kStages - 1));
    }
}

static EngineSpec Skyline()
{
    EngineSpec s = makeEngines().at(7);
    s.litres = 2.6, s.idle = 800, s.redline = 8400; // (as the game has the GT-R's)
    return s;
}
struct Voice
{
    hal::MadeEngine made;
    float level = 1; // to the loudness of the others, measured flat out
};
static Voice Build(const hal::Shaping& v)
{
    flushDenormals();
    EngineSpec s = Skyline();
    hal::ShapeEngine(s, v);
    return { hal::MakeEngine(s) };
}
// How loud it is on full throttle through the revs, tone and all, on an engine of its own
static float Loudness(const hal::Shaping& v)
{
    flushDenormals();
    EngineSpec s = Skyline();
    hal::ShapeEngine(s, v);
    hal::MadeEngine m = hal::MakeEngine(s);
    hal::ShapeTone tone;
    hal::EngineBody body;
    hal::Soften soft;
    hal::Wide wide;
    tone.Set(v);
    double sum = 0, low = 0;
    float out[960];
    for (int b = 0; b < 110; b++)
    {
        m.engine->hold(3500 + b * 40, 1, false, true, 0.01);
        m.studio->render(*m.engine, out, 480);
        tone.Run(out, 480);
        body.Run(out, 480);
        soft.Run(out, 480);
        wide.Run(out, 480);
        body.Together(out, 480);
        for (int i = 0; b >= 20 && i < 960; i++) // (bass counts for less, as it is heard)
            low += (out[i] - low) * 0.012, sum += (out[i] - 0.8 * low) * (out[i] - 0.8 * low);
    }
    const double rms = std::sqrt(sum / (90 * 960));
    return std::isfinite(rms) && rms > 1e-6 ? float(0.075 / rms) : 0;
}

// Through the gears flat out, off the throttle, down two gears, and again
static void Drive(double t, float& rpm, float& gas, int& gear)
{
    static const double up[4] = { 2.0, 2.6, 3.4, 4.2 };
    t = std::fmod(t, 18.0);
    if (t < 1.2)
    {
        rpm = 1000, gas = 0, gear = 1;
        return;
    }
    t -= 1.2;
    double from = 1500;
    for (int g = 0; g < 4; g++)
    {
        if (t < up[g])
        {
            const double x = t / up[g];
            rpm = float(from + (8150 - from) * (1 - (1 - x) * (1 - x) * 0.45 - (1 - x) * 0.55)), gas = 1, gear = g + 1;
            return;
        }
        t -= up[g];
        if (t < 0.18)
        {
            rpm = float(8150 - (8150 - 5300) * t / 0.18), gas = 0, gear = g + 1;
            if (g < 3)
                return;
        }
        if (g < 3)
            t -= 0.18, from = 5300;
    }
    gas = 0, gear = 4;
    rpm = float(std::max(1000.0, 8150 - 1650 * t));
    if (t > 1.6)
        rpm = float(std::max(1000.0, 7000 - 1650 * (t - 1.6))), gear = 3;
}

static void Sound()
{
    flushDenormals();
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    WAVEFORMATEX f{ WAVE_FORMAT_PCM, 2, 48000, 192000, 4, 16, 0 };
    HWAVEOUT dev = nullptr;
    const HANDLE done = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (waveOutOpen(&dev, WAVE_MAPPER, &f, DWORD_PTR(done), 0, CALLBACK_EVENT) != MMSYSERR_NOERROR)
        dev = nullptr;
    constexpr int kBuffers = 6, kFrames = 480;
    static int16_t pcm[kBuffers][kFrames * 2];
    static WAVEHDR head[kBuffers];
    for (int i = 0; dev && i < kBuffers; i++)
        head[i] = { LPSTR(pcm[i]), sizeof pcm[i] }, waveOutPrepareHeader(dev, &head[i], sizeof head[i]), head[i].dwFlags |= WHDR_DONE;

    Voice voice;
    std::future<Voice> next;
    std::future<float> measure;
    hal::Shaping shape{}, measured{}, measuring{};
    hal::ShapeTone tone;
    hal::Edge edge;
    hal::EngineBody body;
    hal::Soften soft;
    hal::Wide wide;
    double t = 0;
    float rpm = 800, gas = 0, gain = 0, level = 0;
    int gear = 1, was = 1;
    std::string last;
    for (int at = 0;; at = (at + 1) % kBuffers)
    {
        while (dev && !(head[at].dwFlags & WHDR_DONE))
            WaitForSingleObject(done, 20);
        if (!dev)
            Sleep(10);
        hal::Shaping want;
        std::string play;
        float holdRpm, holdGas;
        bool even;
        {
            std::lock_guard lock(g_m);
            want = g_sheet.at[g_heard >= 0 ? g_heard : g_sheet.stage], play = g_play, holdRpm = g_rpm, holdGas = g_gas, even = g_even;
        }
        if (want != shape || !voice.made.engine)
        {
            const bool same = voice.made.engine && hal::SameEngine(want, shape);
            if (same || !next.valid())
            {
                tone.Set(want);
                if (!same)
                    next = std::async(std::launch::async, Build, want);
                shape = want;
                if (!voice.made.engine)
                    voice = next.get(), next = {};
            }
        }
        if (measured != want && !measure.valid())
            measuring = want, measure = std::async(std::launch::async, Loudness, want);
        if (measure.valid() && measure.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
            level = measure.get(), measured = measuring;

        if (play != last)
            t = 0, last = play;
        if (play == "drive")
            Drive(t, rpm, gas, gear), t += 0.01;
        else
        {
            const float toRpm = play == "hold" ? holdRpm : 850, toGas = play == "hold" ? holdGas : 0;
            rpm += (toRpm - rpm) * 0.06f, gas += (toGas - gas) * 0.3f;
        }
        g_shownRpm = play == "stop" ? 0 : rpm;
        float out[kFrames * 2] = {};
        if (play != "stop" || gain > 0.0001f)
        {
            if (gear != was)
                was = gear, voice.made.engine->click();
            voice.made.engine->hold(rpm, gas, false, true, 0.01);
            voice.made.studio->render(*voice.made.engine, out, kFrames);
            if (next.valid() && next.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
            {
                Voice v = next.get();
                float in[kFrames * 2];
                v.made.engine->hold(rpm, gas, false, true, 0.01);
                v.made.studio->render(*v.made.engine, in, kFrames);
                for (int i = 0; i < kFrames * 2; i++)
                    out[i] += (in[i] - out[i]) * float(i / 2) / kFrames;
                voice = std::move(v), edge.Reset(), body = {};
            }
            tone.Run(out, kFrames);
            body.Run(out, kFrames);
            edge.Run(out, kFrames, gas);
            soft.Run(out, kFrames);
            wide.Run(out, kFrames);
            body.Together(out, kFrames);
        }
        const float to = play == "stop" ? 0 : level * (even ? 1 : std::pow(10.0f, want[hal::kVolume] / 20));
        for (int i = 0; i < kFrames; i++)
        {
            gain += (to - gain) * 0.0012f;
            for (int c = 0; c < 2; c++)
            {
                float x = out[i * 2 + c] * gain;
                if (!std::isfinite(x))
                    x = 0;
                if (const float over = (std::abs(x) - 0.4f) / 0.5f; over > 0) // (as the game rounds its sharpest pulses)
                    x = std::copysign(0.4f + 0.5f * over / std::sqrt(1 + over * over), x);
                pcm[at][i * 2 + c] = int16_t(x * 32000);
            }
        }
        if (dev)
            waveOutWrite(dev, &head[at], sizeof head[at]);
    }
}

static std::string State()
{
    std::lock_guard lock(g_m);
    std::string s = g_sheet.Text() + "notes " + g_notes + "\nrpmnow " + std::to_string(int(g_shownRpm)) + "\n";
    hal::ShapeSheet fresh;
    for (int k = 0; k < hal::kShapes; k++)
    {
        s += std::string("range ") + hal::kShapeInfo[k].key + ' ' + std::to_string(hal::kShapeInfo[k].low) + ' ' + std::to_string(hal::kShapeInfo[k].high);
        for (int i = 0; i < hal::kStages; i++)
            s += ' ' + std::to_string(fresh.at[i][k]);
        s += '\n';
    }
    return s;
}

static int Check() // every slider at both ends, and all together: does the engine stand it?
{
    int bad = 0;
    std::vector<std::pair<std::string, hal::Shaping>> tries;
    const hal::ShapeSheet sheet;
    for (int s = 0; s < hal::kStages; s++)
        tries.push_back({ "stage " + std::to_string(s), sheet.at[s] });
    for (int k = 0; k < hal::kShapes; k++)
        for (int end = 0; end < 2; end++)
        {
            hal::Shaping v = sheet.at[3];
            v[k] = end ? hal::kShapeInfo[k].high : hal::kShapeInfo[k].low;
            tries.push_back({ std::string(hal::kShapeInfo[k].key) + (end ? " most" : " least"), v });
        }
    hal::Shaping low, high;
    for (int k = 0; k < hal::kShapes; k++)
        low[k] = hal::kShapeInfo[k].low, high[k] = hal::kShapeInfo[k].high;
    tries.push_back({ "all least", low }), tries.push_back({ "all most", high });
    std::vector<std::future<std::string>> jobs(tries.size());
    std::atomic<size_t> turn{ 0 };
    std::vector<std::string> said(tries.size());
    std::vector<std::vector<float>> heard(tries.size());
    std::vector<std::thread> pool;
    for (int w = 0; w < 6; w++)
        pool.emplace_back([&] {
            for (size_t j; (j = turn++) < tries.size();)
            {
                const auto& [name, v] = tries[j];
                Voice voice = Build(v);
                hal::ShapeTone tone;
                hal::Edge edge;
                hal::EngineBody body;
                hal::Soften soft;
                hal::Wide wide;
                tone.Set(v);
                const float level = Loudness(v);
                double sum[4] = {}, z[3] = {}, top = 0;
                bool ok = true;
                std::vector<float>& mine = heard[j];
                mine.reserve(700 * 480);
                float out[960];
                for (int b = 0; b < 700; b++)
                {
                    float rpm, gas;
                    int gear;
                    Drive(1.2 + b * 0.01, rpm, gas, gear);
                    voice.made.engine->hold(rpm, gas, false, true, 0.01);
                    voice.made.studio->render(*voice.made.engine, out, 480);
                    tone.Run(out, 480);
                    body.Run(out, 480);
                    edge.Run(out, 480, gas);
                    soft.Run(out, 480);
                    wide.Run(out, 480);
                    body.Together(out, 480);
                    for (int i = 0; i < 960; i += 2)
                    {
                        const double x = out[i] * level;
                        ok &= std::isfinite(x), mine.push_back(float(x));
                        top = std::max(top, std::abs(x));
                        z[0] += (x - z[0]) * 0.026, z[1] += (x - z[1]) * 0.10, z[2] += (x - z[2]) * 0.41; // 200, 800, 4000 Hz
                        const double band[4] = { z[0], z[1] - z[0], z[2] - z[1], x - z[2] };
                        for (int q = 0; q < 4; q++)
                            sum[q] += band[q] * band[q];
                    }
                }
                const double all = sum[0] + sum[1] + sum[2] + sum[3];
                ok &= level > 0 && all > 0;
                char line[200];
                snprintf(line, sizeof line, "%s %-14s level %7.1f peak %.2f | bass %4.1f%% growl %4.1f%% rasp %4.1f%% hiss %4.1f%%", ok ? "ok " : "BAD", name.c_str(), level, top, 100 * sum[0] / all, 100 * sum[1] / all, 100 * sum[2] / all, 100 * sum[3] / all);
                said[j] = line;
            }
        });
    for (auto& t : pool)
        t.join();
    for (const auto& s : said)
    {
        const size_t j = size_t(&s - said.data()); // (against the racing exhaust, by windows' loudness in three bands)
        const auto far = [&](const std::vector<float>& a, const std::vector<float>& b) {
            double sum = 0, n = 0;
            for (int band = 0; band < 3; band++)
            {
                double za = 0, zb = 0, ya = 0, yb = 0, ea = 0, eb = 0;
                const double k1[3] = { 0.03, 0.23, 1 }, k2[3] = { 0.002, 0.03, 0.33 };
                for (size_t i = 0; i < a.size(); i++)
                {
                    za += (a[i] - za) * k1[band], zb += (b[i] - zb) * k1[band], ya += (za - ya) * k2[band], yb += (zb - yb) * k2[band];
                    ea += (za - ya) * (za - ya), eb += (zb - yb) * (zb - yb);
                    if (i % 2400 == 2399)
                        sum += std::abs(10 * std::log10((ea + 1e-9) / (eb + 1e-9))), n++, ea = eb = 0;
                }
            }
            return sum / n;
        };
        printf("%s | %4.1f dB from racing\n", s.c_str(), far(heard[j], heard[3])), bad += s[0] == 'B';
    }
    printf("%d bad of %zu\n", bad, said.size());
    return bad;
}

static void Serve(SOCKET c, const std::string& home, std::atomic<int64_t>& seen, std::atomic<bool>& bye)
{
    DWORD wait = 3000;
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<char*>(&wait), sizeof wait);
    std::string in;
    char buf[8192];
    size_t head = std::string::npos, length = 0;
    while (in.size() < 200000)
    {
        const int n = recv(c, buf, sizeof buf, 0);
        if (n <= 0)
            break;
        in.append(buf, size_t(n));
        if (head == std::string::npos && (head = in.find("\r\n\r\n")) != std::string::npos)
        {
            std::string low = in.substr(0, head);
            for (char& ch : low)
                ch = char(tolower(static_cast<unsigned char>(ch)));
            if (const size_t l = low.find("content-length:"); l != std::string::npos)
                length = size_t(std::clamp(atol(low.c_str() + l + 15), 0L, 150000L));
        }
        if (head != std::string::npos && in.size() >= head + 4 + length)
            break;
    }
    std::string code = "200 OK", type = "text/plain", body;
    const std::string top = in.substr(0, head);
    // Only this page: another site's cannot send its own address as Host, nor a post without its Origin
    const size_t origin = top.find("\r\nOrigin: ");
    if (head == std::string::npos || top.find("\r\nHost: " + home + "\r\n") == std::string::npos || (origin != std::string::npos && top.compare(origin + 10, home.size() + 7, "http://" + home) != 0))
        code = "403 Forbidden";
    else if (in.starts_with("GET / "))
        type = "text/html; charset=utf-8", body = kPage;
    else if (in.starts_with("GET /state "))
        body = State();
    else if (in.starts_with("POST /set "))
    {
        std::istringstream lines(in.substr(head + 4));
        std::lock_guard lock(g_m);
        Read(lines, true);
        Save();
    }
    else if (in.starts_with("POST /bye "))
        bye = true;
    else
        code = "404 Not Found";
    if (code[0] == '2')
    {
        seen = int64_t(GetTickCount64());
        if (!in.starts_with("POST /bye "))
            bye = false;
    }
    const std::string out = "HTTP/1.1 " + code + "\r\nContent-Type: " + type + "\r\nContent-Length: " + std::to_string(body.size()) + "\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n" + body;
    for (size_t at = 0; at < out.size();)
    {
        const int n = send(c, out.data() + at, int(out.size() - at), 0);
        if (n <= 0)
            break;
        at += size_t(n);
    }
    shutdown(c, SD_SEND);
    closesocket(c);
}

int main(int argc, char** argv)
{
    if (argc > 1 && !strcmp(argv[1], "--check"))
        return Check();
    const bool quiet = argc > 1 && !strcmp(argv[1], "--no-window"); // (a test)
    wchar_t path[1024];
    g_file = std::filesystem::path(std::wstring(path, GetModuleFileNameW(nullptr, path, 1024))).parent_path() / "engine_lab.txt";
    if (std::ifstream in(g_file); in)
        Read(in, false);
    g_sheet.follow = true;
    Save();
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
    const SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    BOOL own = TRUE;
    setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<char*>(&own), sizeof own);
    sockaddr_in a{};
    a.sin_family = AF_INET, a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int port = 8747;
    for (a.sin_port = htons(u_short(port)); bind(s, reinterpret_cast<sockaddr*>(&a), sizeof a) && port < 8760; a.sin_port = htons(u_short(port)))
        port++;
    if (listen(s, 8))
        return MessageBoxW(nullptr, L"The sound lab could not start: no free port.", L"Engine Lab", MB_ICONERROR), 1;
    const std::string home = "127.0.0.1:" + std::to_string(port);
    std::thread(Sound).detach();
    static std::atomic<int64_t> seen{ int64_t(GetTickCount64()) };
    static std::atomic<bool> bye{ false };
    const std::wstring url = L"http://127.0.0.1:" + std::to_wstring(port) + L"/";
    if (!quiet && INT_PTR(ShellExecuteW(nullptr, L"open", L"msedge", (L"--app=" + url + L" --window-size=1320,900").c_str(), nullptr, SW_SHOWNORMAL)) <= 32)
        ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    std::thread([&] { // gone a little after its page is. (A page out of sight asks once a minute.)
        for (;; Sleep(500))
            if (const int64_t since = int64_t(GetTickCount64()) - seen; since > 200000 || (bye && since > 3000))
            {
                std::lock_guard lock(g_m);
                g_sheet.follow = false; // (the game goes by the car's own parts again)
                Save();
                ExitProcess(0);
            }
    }).detach();
    for (;;)
        if (const SOCKET c = accept(s, nullptr, nullptr); c != INVALID_SOCKET)
            std::thread([c, home] { Serve(c, home, seen, bye); }).detach();
}
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) { return main(__argc, __argv); }
