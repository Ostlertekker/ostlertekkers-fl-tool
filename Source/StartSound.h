#pragma once
#include <JuceHeader.h>

// Spielt den Startsound: eigene Datei (wav, aiff, flac, ogg, mp3) oder den eingebauten
// Hardtekk-Startsound (Riser + vier verzerrte Kicks), der hier erzeugt wird.
class StartSound
{
public:
    StartSound()
    {
        formats.registerBasicFormats();
    }

    ~StartSound() { stop(); }

    static juce::StringArray builtInNames()
    {
        return { "Hardtekk-Start", "Laser-Riser", "Glitch-Boot", "Kick-Gewitter", "Reverse-Bass" };
    }

    // Harte, verzerrte Kick (Pitch faellt schnell), fuer alle eingebauten Bootsounds
    static void addKick (juce::AudioBuffer<float>& out, double sr, double start, double dur, float drive, float level = 0.42f)
    {
        double phase = 0.0;
        int s0 = (int) (start * sr), n = (int) (dur * sr), length = out.getNumSamples();
        for (int i = 0; i < n && s0 + i < length; ++i)
        {
            if (s0 + i < 0) continue;
            double t = i / sr;
            double f = 48.0 + 260.0 * std::exp (-t * 38.0);
            phase += juce::MathConstants<double>::twoPi * f / sr;
            double env = std::exp (-t * (dur > 1.0 ? 2.2 : 7.0));
            double click = std::exp (-t * 900.0) * 0.6;
            float v = (float) std::tanh ((std::sin (phase) * env + click) * drive) * level;
            if (dur > 1.0) v *= 1.0f - (float) (t / dur);
            out.addSample (0, s0 + i, v);
            out.addSample (1, s0 + i, v);
        }
    }

    static juce::AudioBuffer<float> renderBuiltIn (double sr, int style)
    {
        if (style <= 0) return renderBuiltIn (sr);
        juce::Random rnd (666 + style);
        const double beat = 60.0 / 170.0;
        if (style == 1)          // Laser-Riser: Sinus-Sweep mit Vibrato nach oben, dann die Kick
        {
            const double rise = 1.6, tail = 1.5;
            juce::AudioBuffer<float> out (2, (int) (sr * (rise + tail))); out.clear();
            double ph = 0, ph2 = 0;
            for (int i = 0; i < (int) (rise * sr); ++i)
            {
                double t = i / sr, x = t / rise;
                double f = 180.0 * std::pow (20.0, x) * (1.0 + 0.02 * std::sin (t * 40.0));
                ph += juce::MathConstants<double>::twoPi * f / sr; ph2 += juce::MathConstants<double>::twoPi * f * 1.5 / sr;
                float v = (float) ((std::sin (ph) + 0.4 * std::sin (ph2)) * 0.22 * x * x);
                out.addSample (0, i, v * (float) (0.7 + 0.3 * std::sin (t * 9.0)));
                out.addSample (1, i, v * (float) (0.7 + 0.3 * std::cos (t * 9.0)));
            }
            addKick (out, sr, rise, tail, 9.0f);
            return out;
        }
        if (style == 2)          // Glitch-Boot: zerhackte Bit-Bursts, Stotter-Kicks, Schluss-Kick
        {
            const double len = 2.6;
            juce::AudioBuffer<float> out (2, (int) (sr * len)); out.clear();
            for (int b = 0; b < 14; ++b)
            {
                double st = b * 0.07 + (b > 8 ? (b - 8) * 0.03 : 0.0);
                int n = (int) (sr * (0.03 + 0.03 * rnd.nextFloat()));
                double f = 200.0 + 2400.0 * rnd.nextFloat(), ph = 0;
                for (int i = 0; i < n; ++i)
                {
                    ph += f / sr;
                    float sq = (ph - std::floor (ph)) < 0.5 ? 0.18f : -0.18f;
                    float v = std::round ((sq + (rnd.nextFloat() - 0.5f) * 0.1f) * 6.0f) / 6.0f;      // Bitcrush
                    int idx = (int) (st * sr) + i;
                    if (idx < out.getNumSamples()) { out.addSample (0, idx, v * (b % 2 ? 1.0f : 0.5f)); out.addSample (1, idx, v * (b % 2 ? 0.5f : 1.0f)); }
                }
            }
            for (int k = 0; k < 3; ++k) addKick (out, sr, 1.05 + k * beat * 0.5, beat * 0.45, 7.0f, 0.3f);
            addKick (out, sr, 1.05 + 1.5 * beat, 1.2, 10.0f);
            return out;
        }
        if (style == 3)          // Kick-Gewitter: rollende Kicks, immer schneller, dann der Schlag
        {
            juce::AudioBuffer<float> out (2, (int) (sr * 3.2)); out.clear();
            double t = 0.0, step = beat;
            for (int k = 0; k < 12; ++k) { addKick (out, sr, t, step * 0.95, 5.0f + k * 0.4f, 0.22f + k * 0.015f); t += step; step = std::max (beat / 4.0, step * 0.78); }
            addKick (out, sr, t + beat * 0.25, 1.4, 11.0f);
            return out;
        }
        // Reverse-Bass: rueckwaerts anschwellender Hall-Bass, der in die Kick saugt
        juce::AudioBuffer<float> out (2, (int) (sr * 2.8)); out.clear();
        const double swell = 1.2;
        double ph = 0;
        for (int i = 0; i < (int) (swell * sr); ++i)
        {
            double x = i / (swell * sr);
            ph += juce::MathConstants<double>::twoPi * 55.0 / sr;
            float nz = (rnd.nextFloat() - 0.5f) * 0.25f;
            float v = (float) (std::tanh (std::sin (ph) * 3.0) * 0.3 + nz * x) * (float) std::pow (x, 3.0);
            out.addSample (0, i, v); out.addSample (1, i, v * 0.9f);
        }
        addKick (out, sr, swell, 1.5, 10.0f);
        return out;
    }

    static juce::AudioBuffer<float> renderBuiltIn (double sr)
    {
        const double bpm = 170.0, beat = 60.0 / bpm;
        const double riser = 0.9, tail = 1.4;
        const int length = (int) (sr * (riser + 3 * beat + tail));
        juce::AudioBuffer<float> out (2, length);
        out.clear();
        juce::Random rnd (666);

        // Rauschen, das hoch- und lauter wird
        float lp = 0.0f;
        for (int i = 0; i < (int) (riser * sr); ++i)
        {
            float t = (float) (i / (riser * sr));
            float cut = 0.02f + 0.5f * t * t;
            lp += cut * ((rnd.nextFloat() * 2.0f - 1.0f) - lp);
            float v = lp * 0.5f * t * t;
            out.addSample (0, i, v * (0.7f + 0.3f * std::sin (i * 0.0007f)));
            out.addSample (1, i, v * (0.7f + 0.3f * std::cos (i * 0.0007f)));
        }

        auto kick = [&] (double start, double dur, float drive)
        {
            double phase = 0.0;
            int s0 = (int) (start * sr), n = (int) (dur * sr);
            for (int i = 0; i < n && s0 + i < length; ++i)
            {
                double t = i / sr;
                double f = 48.0 + 260.0 * std::exp (-t * 38.0);      // Pitch faellt schnell
                phase += juce::MathConstants<double>::twoPi * f / sr;
                double env = std::exp (-t * (dur > 1.0 ? 2.2 : 7.0));
                double click = std::exp (-t * 900.0) * 0.6;
                float v = (float) std::tanh ((std::sin (phase) * env + click) * drive) * 0.42f;
                if (dur > 1.0) v *= 1.0f - (float) (t / dur);         // letzte Kick: langes Ende
                out.addSample (0, s0 + i, v);
                out.addSample (1, s0 + i, v);
            }
        };
        for (int k = 0; k < 3; ++k)
            kick (riser + k * beat, beat * 0.95, 6.0f);
        kick (riser + 3 * beat, tail, 9.0f);
        return out;
    }

    // Laedt den Sound, gibt false zurueck, wenn die Datei nicht geht (dann eingebauter Sound)
    bool prepare (const juce::File& file, float volume, int builtInStyle = 0)
    {
        stop();
        gain = volume;
        if (file.existsAsFile())
            if (auto* reader = formats.createReaderFor (file))
            {
                fileSource = std::make_unique<juce::AudioFormatReaderSource> (reader, true);
                transport.setSource (fileSource.get(), 0, nullptr, reader->sampleRate);
                return true;
            }
        builtIn = renderBuiltIn (44100.0, builtInStyle);
        memorySource = std::make_unique<juce::MemoryAudioSource> (builtIn, false, false);
        transport.setSource (memorySource.get(), 0, nullptr, 44100.0);
        return file == juce::File();
    }

    void play()
    {
        if (devices.initialiseWithDefaultDevices (0, 2).isNotEmpty())
            return;                                       // kein Audioausgang: still starten
        player.setSource (&transport);
        devices.addAudioCallback (&player);
        transport.setGain (gain);
        transport.setPosition (0.0);
        transport.start();
    }

    void stop()
    {
        transport.stop();
        devices.removeAudioCallback (&player);
        player.setSource (nullptr);
        transport.setSource (nullptr);
        devices.closeAudioDevice();
    }

private:
    juce::AudioFormatManager formats;
    juce::AudioDeviceManager devices;
    juce::AudioSourcePlayer player;
    juce::AudioTransportSource transport;
    std::unique_ptr<juce::AudioFormatReaderSource> fileSource;
    std::unique_ptr<juce::MemoryAudioSource> memorySource;
    juce::AudioBuffer<float> builtIn;
    float gain = 0.8f;
};
