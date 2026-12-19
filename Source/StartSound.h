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
    bool prepare (const juce::File& file, float volume)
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
        builtIn = renderBuiltIn (44100.0);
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

    double lengthSeconds() const { return transport.getLengthInSeconds(); }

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
