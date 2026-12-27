// Eingebunden von Platform_mac.mm
#include "FLAudio.h"
#include <atomic>
#include <mutex>
#include <thread>

namespace FLAudio
{
    // Gehoert dem Listener UND dem Arbeits-Thread: so kann das Fenster sofort zugehen, auch wenn macOS noch um Erlaubnis fragt
    struct MacLink
    {
        std::mutex lock; Callback cb; std::atomic<int> state { (int) State::waitingForFL }; std::atomic<bool> gone { false };
        void push (const float* l, const float* r, int n, int step, double sr) { const std::lock_guard<std::mutex> g (lock); if (! gone && cb) cb (l, r, n, step, sr); }
    };

    static pid_t findFLPid()
    {
        for (NSRunningApplication* app in [[NSWorkspace sharedWorkspace] runningApplications])
        {
            if (app.isTerminated) continue;
            NSString* name = app.localizedName; NSString* bundle = app.bundleIdentifier;
            if ((bundle != nil && [bundle caseInsensitiveCompare: @"com.image-line.flstudio"] == NSOrderedSame)
                || (name != nil && [name hasPrefix: @"FL Studio"] && app.activationPolicy == NSApplicationActivationPolicyRegular))
                return app.processIdentifier;
        }
        return 0;
    }

   #if FLAUDIO_TAP
    // Das Audio-Objekt eines Programms gibt es erst, wenn es selbst Ton oeffnet
    API_AVAILABLE(macos(14.2)) static AudioObjectID objectFor (pid_t pid)
    {
        AudioObjectPropertyAddress a { kAudioHardwarePropertyTranslatePIDToProcessObject, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
        AudioObjectID obj = kAudioObjectUnknown; UInt32 size = sizeof (obj);
        return pid > 0 && AudioObjectGetPropertyData (kAudioObjectSystemObject, &a, sizeof (pid), &pid, &size, &obj) == noErr ? obj : (AudioObjectID) kAudioObjectUnknown;
    }

    struct API_AVAILABLE(macos(14.2)) ProcessTap
    {
        explicit ProcessTap (std::shared_ptr<MacLink> l) : link (std::move (l)) {}
        std::shared_ptr<MacLink> link; double rate = 48000.0;
        AudioObjectID tap = kAudioObjectUnknown, device = kAudioObjectUnknown; AudioDeviceIOProcID proc = nullptr;
        ~ProcessTap()
        {
            if (proc != nullptr) { AudioDeviceStop (device, proc); AudioDeviceDestroyIOProcID (device, proc); }
            if (device != kAudioObjectUnknown) AudioHardwareDestroyAggregateDevice (device);
            if (tap != kAudioObjectUnknown) AudioHardwareDestroyProcessTap (tap);
        }
        static OSStatus io (AudioObjectID, const AudioTimeStamp*, const AudioBufferList* in, const AudioTimeStamp*, AudioBufferList*, const AudioTimeStamp*, void* self)
        {
            if (in == nullptr || in->mNumberBuffers == 0) return noErr;
            const auto& first = in->mBuffers[0]; const auto* l = static_cast<const float*> (first.mData);
            if (l == nullptr || first.mNumberChannels == 0) return noErr;
            const int step = (int) first.mNumberChannels, n = (int) (first.mDataByteSize / sizeof (float)) / step;
            const float* r = step > 1 ? l + 1 : l;
            if (step == 1 && in->mNumberBuffers > 1 && in->mBuffers[1].mData != nullptr) r = static_cast<const float*> (in->mBuffers[1].mData);
            auto* t = static_cast<ProcessTap*> (self); t->link->push (l, r, n, step, t->rate);
            return noErr;
        }
        bool open (AudioObjectID process)
        {
            CATapDescription* d = [[CATapDescription alloc] initStereoMixdownOfProcesses: @[ @(process) ]];
            d.name = @"FL Tool Mini-Meter"; d.privateTap = YES; d.muteBehavior = CATapUnmuted;
            if (AudioHardwareCreateProcessTap (d, &tap) != noErr) return false;
            AudioStreamBasicDescription f {}; UInt32 size = sizeof (f);
            AudioObjectPropertyAddress a { kAudioTapPropertyFormat, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
            if (AudioObjectGetPropertyData (tap, &a, 0, nullptr, &size, &f) == noErr && f.mSampleRate > 1000.0) rate = f.mSampleRate;
            NSDictionary* cfg = @{ @(kAudioAggregateDeviceNameKey): @"FL Tool Mini-Meter", @(kAudioAggregateDeviceUIDKey): [[NSUUID UUID] UUIDString],
                                   @(kAudioAggregateDeviceIsPrivateKey): @YES, @(kAudioAggregateDeviceIsStackedKey): @NO, @(kAudioAggregateDeviceTapAutoStartKey): @YES,
                                   @(kAudioAggregateDeviceTapListKey): @[ @{ @(kAudioSubTapUIDKey): d.UUID.UUIDString, @(kAudioSubTapDriftCompensationKey): @YES } ] };
            return AudioHardwareCreateAggregateDevice ((__bridge CFDictionaryRef) cfg, &device) == noErr
                && AudioDeviceCreateIOProcID (device, io, this, &proc) == noErr && AudioDeviceStart (device, proc) == noErr;
        }
    };
   #endif

    struct MacListener final : Listener
    {
        std::shared_ptr<MacLink> link = std::make_shared<MacLink>();
        ~MacListener() override { link->gone = true; const std::lock_guard<std::mutex> g (link->lock); link->cb = nullptr; }
        State state() const override { return (State) link->state.load(); }
    };

    std::unique_ptr<Listener> listen (Callback cb, int testPid)
    {
        auto a = std::make_unique<MacListener>(); a->link->cb = std::move (cb);
       #if FLAUDIO_TAP
        if (@available (macOS 14.2, *))
        {
            std::thread ([link = a->link, testPid]
            {
                auto pause = [&link] (int ms) { for (int i = 0; i < ms / 50 && ! link->gone; ++i) std::this_thread::sleep_for (std::chrono::milliseconds (50)); };
                while (! link->gone)
                {
                    @autoreleasepool
                    {
                        auto pidNow = [testPid] { return testPid > 0 ? (pid_t) testPid : findFLPid(); };
                        const auto process = objectFor (pidNow());
                        if (process == kAudioObjectUnknown) { link->state = (int) State::waitingForFL; pause (1000); continue; }
                        link->state = (int) State::starting;
                        ProcessTap t (link);
                        if (! t.open (process)) { link->state = (int) State::failed; pause (5000); continue; }
                        link->state = (int) State::running;
                        while (! link->gone) { pause (1000); if (objectFor (pidNow()) != process) break; }        // FL beendet oder neu gestartet
                    }
                }
            }).detach();
            return a;
        }
       #endif
        a->link->state = (int) State::unsupported;
        return a;
    }
}
