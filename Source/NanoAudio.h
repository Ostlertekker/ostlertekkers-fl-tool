#pragma once
#include <JuceHeader.h>
#include "NanoStudio.h"

// Audio-reaktive LEDs (CHASE = "AUDIO"). Dieselbe Rechnung steht im FL-Skript (audio_update) -
// tests/data/audio_masks.json prueft, dass beide exakt dasselbe Muster liefern.
//
// In FL:   Pegel vom Master oder einem Insert (mixer.getTrackPeaks), "Spektrum" = Inserts 1-8.
// Ohne FL: Audio-Eingang des Rechners (Mikrofon, Line-In, BlackHole auf dem Mac, Stereomix /
//          VB-Cable unter Windows). Spektrum = 8 Frequenzbaender per FFT.
namespace Nano::Audio
{
    inline const juce::StringArray& modes() { static juce::StringArray m { "KICK", "BASS", "DROP", "RAVE", "SPECTRUM", "BEAT" }; return m; }
    inline juce::String modeLabel (const juce::String& m)
    {
        if (m == "KICK") return "Kick Flash";
        if (m == "BASS") return "Bass Pulse";
        if (m == "DROP") return "Drop Mode";
        if (m == "RAVE") return "Rave Strobe";
        if (m == "SPECTRUM") return "Full Spectrum";
        return "Beat Sync";
    }

    struct State
    {
        double t = 0, avg = 0, last = -1e9, quiet = 0, dropUntil = -1e9;
        int step = 0;
    };

    inline Studio::Mask bit (int i) { return (Studio::Mask) 1u << i; }

    // Ein Schritt: level 0..1 (Spitzenpegel), bands[8] 0..1, dt in ms. Gibt die 30 LEDs zurueck.
    inline Studio::Mask update (State& st, const juce::String& mode, double gain, double level, const double* bands, double dt)
    {
        const double lv = juce::jmin (1.0, juce::jmax (0.0, level * gain));
        st.t += dt;
        const double alpha = juce::jmin (1.0, dt / 200.0);
        const bool onset = lv > 0.08 && lv > st.avg * 1.35 + 0.03 && st.t - st.last >= 110.0;
        st.avg += (lv - st.avg) * alpha;
        if (onset) { st.last = st.t; st.step += 1; }
        if (lv < 0.15) st.quiet += dt;
        else
        {
            if (st.quiet >= 1500.0 && onset) st.dropUntil = st.t + 2000.0;
            st.quiet = 0.0;
        }
        const double since = st.t - st.last;
        Studio::Mask m = 0;
        auto vu = [&] (bool onlyR)
        {
            int n = (int) std::floor (lv * 8.0 + 0.5);
            for (int c = 0; c < 8 && c < n; ++c)
            {
                m |= bit (16 + c);
                if (! onlyR && lv > 0.4) m |= bit (8 + c);
                if (! onlyR && lv > 0.7) m |= bit (c);
            }
        };
        if (mode == "KICK")
        {
            if (since < 90.0) m = 0xFFFFu;                       // S + M
            else if (since < 160.0) m = 0xFFu;                   // nur S
        }
        else if (mode == "BASS") vu (false);
        else if (mode == "DROP")
        {
            if (st.t < st.dropUntil) { if (((int) std::floor ((st.dropUntil - st.t) / 80.0)) % 2 == 0) m = (Studio::Mask) 0x3FFFFFFFu; }
            else vu (true);
        }
        else if (mode == "RAVE")
        {
            if (since < 150.0 && ((int) std::floor (since / 50.0)) % 2 == 0) m = (Studio::Mask) 0x3FFFFFFFu;
        }
        else if (mode == "SPECTRUM")
        {
            for (int c = 0; c < 8; ++c)
            {
                double h = juce::jmin (1.0, juce::jmax (0.0, bands[c] * gain));
                if (h > 0.1) m |= bit (16 + c);
                if (h > 0.35) m |= bit (8 + c);
                if (h > 0.6) m |= bit (c);
            }
        }
        else                                                     // BEAT
        {
            if (st.step > 0) { int c = (st.step - 1) % 8; m |= bit (c) | bit (8 + c) | bit (16 + c); }
            if (since < 100.0) m |= bit (28);                    // PLAY blinkt im Takt
        }
        return m;
    }

    // ---------------------------------------------------------------- Audio-Eingang (ohne FL)
    // Misst Spitzenpegel und 8 Baender (FFT 2048) auf dem Audio-Thread; die UI liest atomar.
    class Input : private juce::AudioIODeviceCallback
    {
    public:
        ~Input() override { stop(); }

        juce::StringArray deviceNames()
        {
            juce::StringArray names;
            ensureTypes();
            for (auto* t : manager.getAvailableDeviceTypes())
            {
                t->scanForDevices();
                for (auto& n : t->getDeviceNames (true)) names.addIfNotAlreadyThere (n);
            }
            return names;
        }
        // Startet den Eingang; leerer Name = Standard-Eingang. Gibt Fehlertext oder leer zurueck.
        juce::String start (const juce::String& inputName)
        {
            stop();
            ensureTypes();
            auto err = manager.initialise (2, 0, nullptr, false);
            if (err.isEmpty() && inputName.isNotEmpty())
            {
                for (auto* t : manager.getAvailableDeviceTypes())
                    if (t->getDeviceNames (true).contains (inputName)) { manager.setCurrentAudioDeviceType (t->getTypeName(), true); break; }
                auto setup = manager.getAudioDeviceSetup();
                setup.inputDeviceName = inputName; setup.outputDeviceName = {}; setup.useDefaultInputChannels = true; setup.useDefaultOutputChannels = false;
                err = manager.setAudioDeviceSetup (setup, true);
            }
            if (err.isNotEmpty()) return err;
            if (manager.getCurrentAudioDevice() == nullptr) return juce::String::fromUTF8 ("Kein Audio-Eingang gefunden");
            manager.addAudioCallback (this);
            running = true;
            return {};
        }
        void stop()
        {
            if (running) manager.removeAudioCallback (this);
            running = false;
            manager.closeAudioDevice();
            level.store (0.0f);
            for (auto& b : bands) b.store (0.0f);
        }
        bool isRunning() const { return running; }
        juce::String currentName() const { auto* d = manager.getCurrentAudioDevice(); return d ? d->getName() : juce::String(); }
        float getLevel() const { return level.load(); }
        void getBands (double* out) const { for (int i = 0; i < 8; ++i) out[i] = bands[(size_t) i].load(); }

        // Fuer Tests: Block direkt einspeisen (wie vom Audio-Thread)
        void feed (const float* const* ch, int numCh, int n, double sr) { sampleRate = sr; process (ch, numCh, n); }

    private:
        void ensureTypes() { manager.getAvailableDeviceTypes(); }
        void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int n, const juce::AudioIODeviceCallbackContext&) override
        {
            for (int c = 0; c < numOut; ++c) if (out[c]) juce::FloatVectorOperations::clear (out[c], n);
            process (in, numIn, n);
        }
        void audioDeviceAboutToStart (juce::AudioIODevice* d) override { sampleRate = d->getCurrentSampleRate(); fill = 0; }
        void audioDeviceStopped() override {}
        void process (const float* const* in, int numIn, int n)
        {
            float pk = 0;
            for (int i = 0; i < n; ++i)
            {
                float s = 0;
                for (int c = 0; c < numIn; ++c) if (in[c]) s += in[c][i];
                s = numIn > 0 ? s / (float) numIn : 0.0f;
                pk = juce::jmax (pk, std::abs (s));
                fifo[(size_t) fill++] = s;
                if (fill == fftSize) { analyse(); fill = 0; }
            }
            // Pegel: schnell rauf, langsam runter
            float old = level.load();
            level.store (pk > old ? pk : old * 0.85f + pk * 0.15f);
        }
        void analyse()
        {
            std::array<float, fftSize * 2> buf {};
            for (int i = 0; i < fftSize; ++i) buf[(size_t) i] = fifo[(size_t) i] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * i / (fftSize - 1)));
            fft.performFrequencyOnlyForwardTransform (buf.data());
            static const double edges[9] = { 30, 60, 120, 250, 500, 1000, 2500, 6000, 16000 };
            for (int b = 0; b < 8; ++b)
            {
                int k0 = juce::jmax (1, (int) (edges[b] / sampleRate * fftSize)), k1 = juce::jmax (k0 + 1, (int) (edges[b + 1] / sampleRate * fftSize));
                float mx = 0; for (int k = k0; k < k1 && k < fftSize / 2; ++k) mx = juce::jmax (mx, buf[(size_t) k]);
                float v = juce::jlimit (0.0f, 1.0f, mx / (fftSize * 0.25f));
                float old = bands[(size_t) b].load();
                bands[(size_t) b].store (v > old ? v : old * 0.7f + v * 0.3f);
            }
        }
        static constexpr int fftOrder = 11, fftSize = 1 << fftOrder;
        juce::AudioDeviceManager manager;
        juce::dsp::FFT fft { fftOrder };
        std::array<float, fftSize> fifo {};
        int fill = 0;
        double sampleRate = 48000.0;
        std::atomic<float> level { 0.0f };
        std::array<std::atomic<float>, 8> bands {};
        bool running = false;
    };
}
