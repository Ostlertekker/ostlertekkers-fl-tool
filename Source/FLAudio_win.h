// Eingebunden von Platform_win.cpp (nutzt isFLProcess von dort)
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <audioclientactivationparams.h>
#include <tlhelp32.h>
#include <atomic>
#include <thread>
#include <vector>
#include "FLAudio.h"
#pragma comment(lib, "Mmdevapi.lib")
#pragma comment(lib, "Ole32.lib")

namespace FLAudio
{
    static DWORD findFLPid()
    {
        PidCache cache; DWORD hit = 0;
        HANDLE snap = CreateToolhelp32Snapshot (TH32CS_SNAPPROCESS, 0);
        if (snap == INVALID_HANDLE_VALUE) return 0;
        PROCESSENTRY32W e {}; e.dwSize = sizeof (e);
        for (BOOL ok = Process32FirstW (snap, &e); ok && hit == 0; ok = Process32NextW (snap, &e))
            if (juce::String (e.szExeFile).startsWithIgnoreCase ("fl") && isFLProcess (e.th32ProcessID, cache)) hit = e.th32ProcessID;
        CloseHandle (snap);
        return hit;
    }
    static bool alive (DWORD pid)
    {
        HANDLE h = OpenProcess (SYNCHRONIZE, FALSE, pid);
        if (h == nullptr) return false;
        const bool yes = WaitForSingleObject (h, 0) == WAIT_TIMEOUT; CloseHandle (h);
        return yes;
    }

    // Rueckmeldung von ActivateAudioInterfaceAsync. Muss "agil" sein (IAgileObject), sonst lehnt Windows sie ab
    struct Activation final : IActivateAudioInterfaceCompletionHandler, IAgileObject
    {
        HANDLE done = CreateEventW (nullptr, TRUE, FALSE, nullptr); IAudioClient* client = nullptr; std::atomic<ULONG> refs { 1 };
        virtual ~Activation() { if (client) client->Release(); CloseHandle (done); }
        ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
        ULONG STDMETHODCALLTYPE Release() override { const auto n = --refs; if (n == 0) delete this; return n; }
        HRESULT STDMETHODCALLTYPE QueryInterface (REFIID id, void** out) override
        {
            if (id == __uuidof (IUnknown) || id == __uuidof (IActivateAudioInterfaceCompletionHandler)) *out = static_cast<IActivateAudioInterfaceCompletionHandler*> (this);
            else if (id == __uuidof (IAgileObject)) *out = static_cast<IAgileObject*> (this);
            else { *out = nullptr; return E_NOINTERFACE; }
            AddRef(); return S_OK;
        }
        HRESULT STDMETHODCALLTYPE ActivateCompleted (IActivateAudioInterfaceAsyncOperation* op) override
        {
            HRESULT hr = E_FAIL; IUnknown* u = nullptr;
            if (SUCCEEDED (op->GetActivateResult (&hr, &u)) && SUCCEEDED (hr) && u != nullptr) u->QueryInterface (__uuidof (IAudioClient), (void**) &client);
            if (u) u->Release();
            SetEvent (done); return S_OK;
        }
    };

    struct WinListener final : Listener
    {
        Callback cb; int testPid = 0; std::thread worker; std::atomic<bool> quit { false }; std::atomic<int> st { (int) State::waitingForFL };
        ~WinListener() override { quit = true; if (worker.joinable()) worker.join(); }
        State state() const override { return (State) st.load(); }

        static IAudioClient* clientFor (DWORD pid)
        {
            // Erst ab Windows 10 2004 gueltig; die Funktion selbst gibt es ab Windows 8
            AUDIOCLIENT_ACTIVATION_PARAMS p {}; p.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
            p.ProcessLoopbackParams.TargetProcessId = pid; p.ProcessLoopbackParams.ProcessLoopbackMode = PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE;
            PROPVARIANT v {}; v.vt = VT_BLOB; v.blob.cbSize = sizeof (p); v.blob.pBlobData = (BYTE*) &p;
            auto* a = new Activation(); IActivateAudioInterfaceAsyncOperation* op = nullptr; IAudioClient* c = nullptr;
            if (SUCCEEDED (ActivateAudioInterfaceAsync (VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK, __uuidof (IAudioClient), &v, a, &op)) && WaitForSingleObject (a->done, 3000) == WAIT_OBJECT_0 && a->client != nullptr)
            { c = a->client; c->AddRef(); }
            if (op) op->Release();
            a->Release();
            return c;
        }
        // Liest, bis FL weg ist. false = liess sich gar nicht oeffnen
        bool readFrom (IAudioClient* c, const WAVEFORMATEX& f, DWORD pid)
        {
            IAudioCaptureClient* cap = nullptr;
            if (FAILED (c->Initialize (AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK, 1000000, 0, &f, nullptr))
                || FAILED (c->GetService (__uuidof (IAudioCaptureClient), (void**) &cap)) || FAILED (c->Start())) { if (cap) cap->Release(); return false; }
            st = (int) State::running;
            const int ch = f.nChannels; std::vector<float> zero; auto lastLook = GetTickCount64();
            while (! quit)
            {
                if (GetTickCount64() - lastLook > 1000) { lastLook = GetTickCount64(); if (! alive (pid)) break; }
                UINT32 n = 0; if (FAILED (cap->GetNextPacketSize (&n))) break;
                if (n == 0) { Sleep (8); continue; }
                BYTE* d = nullptr; DWORD flags = 0; if (FAILED (cap->GetBuffer (&d, &n, &flags, nullptr, nullptr))) break;
                const float* p = (const float*) d;
                if (flags & AUDCLNT_BUFFERFLAGS_SILENT) { zero.assign ((size_t) n * (size_t) ch, 0.0f); p = zero.data(); }
                cb (p, ch > 1 ? p + 1 : p, (int) n, ch, (double) f.nSamplesPerSec);
                cap->ReleaseBuffer (n);
            }
            c->Stop(); cap->Release();
            return true;
        }
        bool onlyFL (DWORD pid)
        {
            WAVEFORMATEX f {}; f.wFormatTag = 3 /* WAVE_FORMAT_IEEE_FLOAT */; f.nChannels = 2; f.nSamplesPerSec = 48000; f.wBitsPerSample = 32;
            f.nBlockAlign = 8; f.nAvgBytesPerSec = 48000 * 8;
            auto* c = clientFor (pid); if (c == nullptr) return false;
            const bool ok = readFrom (c, f, pid); c->Release(); return ok;
        }
        bool wholeOutput (DWORD pid)                      // aelteres Windows: alles, was der Rechner ausgibt
        {
            IMMDeviceEnumerator* en = nullptr; IMMDevice* dev = nullptr; IAudioClient* c = nullptr; WAVEFORMATEX* f = nullptr; bool ok = false;
            if (SUCCEEDED (CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof (IMMDeviceEnumerator), (void**) &en))
                && SUCCEEDED (en->GetDefaultAudioEndpoint (eRender, eMultimedia, &dev)) && SUCCEEDED (dev->Activate (__uuidof (IAudioClient), CLSCTX_ALL, nullptr, (void**) &c))
                && SUCCEEDED (c->GetMixFormat (&f)) && f->wBitsPerSample == 32) ok = readFrom (c, *f, pid);
            if (f) CoTaskMemFree (f); if (c) c->Release(); if (dev) dev->Release(); if (en) en->Release();
            return ok;
        }
        void run()
        {
            const bool com = SUCCEEDED (CoInitializeEx (nullptr, COINIT_MULTITHREADED));
            auto pause = [this] (int ms) { for (int i = 0; i < ms / 50 && ! quit; ++i) Sleep (50); };
            while (! quit)
            {
                const DWORD pid = testPid > 0 ? (DWORD) testPid : findFLPid();
                if (pid == 0 || ! alive (pid)) { st = (int) State::waitingForFL; pause (1000); continue; }
                st = (int) State::starting;
                if (! onlyFL (pid) && ! wholeOutput (pid)) { st = (int) State::failed; pause (4000); }
            }
            if (com) CoUninitialize();
        }
    };

    std::unique_ptr<Listener> listen (Callback cb, int testPid)
    {
        auto l = std::make_unique<WinListener>(); l->cb = std::move (cb); l->testPid = testPid;
        l->worker = std::thread ([p = l.get()] { p->run(); });
        return l;
    }
}
