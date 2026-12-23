// Sound output: a thread pulls the SPU2 mix (src/hal/spu2.h) at 48 kHz into the default WASAPI
// device. GT4_AUDIO=0 mutes it; hidden runs (GT4_HIDDEN) never open the device (the mix then runs
// on the clock, unheard). GT4_AUDIO_WAV=file.wav writes the mix to a WAV file as well, for checking
// the sound in scripted runs.
#include "host/audio.h"

#include <windows.h>
#include <audioclient.h>
#include <mmdeviceapi.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <thread>
#include <vector>

#include "hal/spu2.h"
#include "host/log.h"

namespace
{
std::thread g_thread;
std::atomic<bool> g_stop{};

struct Wav
{
    HANDLE file = INVALID_HANDLE_VALUE;
    uint32_t bytes = 0;
    void Open(const char* path)
    {
        file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, 0, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return;
        uint8_t h[44]{};
        Write(h, 44);
    }
    void Write(const void* p, uint32_t n)
    {
        DWORD w = 0;
        WriteFile(file, p, n, &w, nullptr);
    }
    void Add(const int16_t* s, uint32_t frames)
    {
        if (file == INVALID_HANDLE_VALUE)
            return;
        Write(s, frames * 4);
        bytes += frames * 4;
    }
    void Close()
    {
        if (file == INVALID_HANDLE_VALUE)
            return;
        struct
        {
            char riff[4]; uint32_t size; char wave[4]; char fmt[4]; uint32_t fmtSize; uint16_t format, channels;
            uint32_t rate, byteRate; uint16_t align, bits; char data[4]; uint32_t dataSize;
        } h{ { 'R', 'I', 'F', 'F' }, 36 + bytes, { 'W', 'A', 'V', 'E' }, { 'f', 'm', 't', ' ' }, 16, 1, 2, 48000, 48000 * 4, 4, 16,
            { 'd', 'a', 't', 'a' }, bytes };
        SetFilePointer(file, 0, nullptr, FILE_BEGIN);
        Write(&h, 44);
        CloseHandle(file);
        file = INVALID_HANDLE_VALUE;
    }
};

// No device: mix in 10 ms steps on the clock (for the WAV file).
void RunClocked(Wav& wav)
{
    std::vector<int16_t> buf(480 * 2);
    auto next = std::chrono::steady_clock::now();
    while (!g_stop)
    {
        next += std::chrono::milliseconds(10);
        hal::spu2::Mix(buf.data(), 480);
        wav.Add(buf.data(), 480);
        std::this_thread::sleep_until(next);
    }
}

bool RunDevice(Wav& wav)
{
    IMMDeviceEnumerator* en = nullptr;
    IMMDevice* dev = nullptr;
    IAudioClient* client = nullptr;
    IAudioRenderClient* render = nullptr;
    HANDLE ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    bool ok = false;
    WAVEFORMATEX fmt{};
    fmt.wFormatTag = WAVE_FORMAT_PCM, fmt.nChannels = 2, fmt.nSamplesPerSec = 48000, fmt.wBitsPerSample = 16;
    fmt.nBlockAlign = 4, fmt.nAvgBytesPerSec = 48000 * 4;
    UINT32 frames = 0;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&en))) ||
        FAILED(en->GetDefaultAudioEndpoint(eRender, eConsole, &dev)) ||
        FAILED(dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&client))) ||
        FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED,
            AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
            400000 /* 40 ms */, 0, &fmt, nullptr)) ||
        FAILED(client->SetEventHandle(ev)) || FAILED(client->GetBufferSize(&frames)) ||
        FAILED(client->GetService(IID_PPV_ARGS(&render))))
        Log("audio: no output device");
    else
    {
        Log("audio: WASAPI 48 kHz stereo, buffer %u frames", frames);
        client->Start();
        ok = true;
        while (!g_stop)
        {
            WaitForSingleObject(ev, 100);
            UINT32 pad = 0;
            if (FAILED(client->GetCurrentPadding(&pad)))
                break;
            const UINT32 n = frames - pad;
            BYTE* p = nullptr;
            if (n == 0 || FAILED(render->GetBuffer(n, &p)))
                continue;
            hal::spu2::Mix(reinterpret_cast<int16_t*>(p), n);
            wav.Add(reinterpret_cast<int16_t*>(p), n);
            render->ReleaseBuffer(n, 0);
        }
        client->Stop();
    }
    if (render) render->Release();
    if (client) client->Release();
    if (dev) dev->Release();
    if (en) en->Release();
    CloseHandle(ev);
    return ok;
}
}

void AudioStart()
{
    const char* off = getenv("GT4_AUDIO");
    const char* wavPath = getenv("GT4_AUDIO_WAV");
    const bool device = !(off && off[0] == '0') && !getenv("GT4_HIDDEN");
    // Without a device the mix still runs on the clock: the game reads the voices' envelopes back
    // (SDDRV frees a voice when its ENVX falls to 0), so silent runs must play the same way.
    g_thread = std::thread([device, wavPath] {
        SetThreadDescription(GetCurrentThread(), L"gt4 audio");
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        Wav wav;
        if (wavPath)
            wav.Open(wavPath);
        if (!device || !RunDevice(wav))
            RunClocked(wav);
        wav.Close();
        CoUninitialize();
    });
}

void AudioStop()
{
    g_stop = true;
    if (g_thread.joinable())
        g_thread.join();
    // GT4_SPU_DUMP=file: sound RAM at exit (checking what the banks put there)
    if (const char* dump = getenv("GT4_SPU_DUMP"))
    {
        std::vector<uint8_t> ram(2u << 20);
        hal::spu2::ReadRam(0, ram.data(), uint32_t(ram.size()));
        HANDLE h = CreateFileA(dump, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        DWORD w = 0;
        if (h != INVALID_HANDLE_VALUE)
            WriteFile(h, ram.data(), DWORD(ram.size()), &w, nullptr), CloseHandle(h);
    }
}
