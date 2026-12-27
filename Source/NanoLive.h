#pragma once
#include <JuceHeader.h>
#include "NanoConfig.h"
#include "Platform.h"
#include "Text.h"

// Spiegelt die LED-Vorschau live auf den echten nanoKONTROL2 - aber nur solange FL Studio
// nicht laeuft. Danach gehoert das Geraet wieder dem FL-Skript (OstlerTekkers NanoKonfig).
// Wie das Skript: Geraet erkennen, Tasten + "LED Mode External" setzen (nur Arbeitsspeicher,
// die im Geraet gespeicherten Einstellungen bleiben), dann LEDs per CC schalten.
class NanoLive : private juce::Timer, private juce::MidiInputCallback
{
public:
    enum class Status { off, searching, connected, notFound, paused };

    // levels: 30 Werte 0..1 (0-7 S, 8-15 M, 16-23 R, 24 CYCLE, 25 REW, 26 FF, 27 STOP, 28 PLAY, 29 REC)
    std::function<const float* ()> getLevels;
    std::function<void()> onStatusChange;

    ~NanoLive() override { pwm.stopTimer(); setActive (false); }

    void setActive (bool shouldRun)
    {
        if (shouldRun == active) return;
        active = shouldRun;
        if (active) { flCheckAt = 0.0; startTimerHz (30); }
        else { stopTimer(); disconnect(); setStatus (Status::off); }
    }

    Status getStatus() const { return status; }

    juce::String statusText() const
    {
        switch (status)
        {
            case Status::connected: return de ("Verbunden – deine nano zeigt live, was du hier einstellst.");
            case Status::searching: return de ("Suche nanoKONTROL2 …");
            case Status::notFound:  return de ("Nicht gefunden. Per USB anstecken (KORG KONTROL Editor schließen).");
            case Status::paused:    return de ("Pausiert, solange FL Studio läuft – dort steuert das Skript die LEDs.");
            case Status::off:
            default:                return {};
        }
    }

private:
    // ---------- Zuordnung wie im Skript (MIDI-Kanal 2 fuer die Gruppen, 16 fuer Transport)
    static constexpr int groupCh = 2, transportCh = 16;
    static constexpr int soloCC[8] = { 32, 33, 34, 35, 36, 37, 38, 39 };
    static constexpr int muteCC[8] = { 48, 49, 50, 51, 52, 53, 54, 55 };
    static constexpr int recCC[8]  = { 102, 103, 104, 105, 106, 107, 108, 109 };
    static constexpr int faderCC[8] = { 72, 73, 2, 3, 4, 5, 6, 74 };
    static constexpr int knobCC[8]  = { 16, 17, 18, 19, 20, 21, 22, 7 };
    // CYCLE, REW, FF, STOP, PLAY, RECORD
    static constexpr int transportCC[6] = { 46, 43, 44, 42, 41, 45 };

    static juce::MidiMessage ledMessage (int index, bool on)
    {
        int value = on ? 127 : 0;
        if (index < 8)  return juce::MidiMessage::controllerEvent (groupCh, soloCC[index], value);
        if (index < 16) return juce::MidiMessage::controllerEvent (groupCh, muteCC[index - 8], value);
        if (index < 24) return juce::MidiMessage::controllerEvent (groupCh, recCC[index - 16], value);
        return juce::MidiMessage::controllerEvent (transportCh, transportCC[index - 24], value);
    }

    // Szene wie make_scene() im Skript (gleiche Bytes wie aus dem KORG KONTROL Editor)
    static juce::MemoryBlock sceneData()
    {
        juce::Array<juce::uint8> d;
        auto control = [&d] (int cc, int toggle) { for (int b : { 1, toggle, cc, 0, 127, 0 }) d.add ((juce::uint8) b); };
        d.add ((juce::uint8) (groupCh - 1)); d.add (0); d.add (1);                 // globaler Kanal, CC-Modus, LED External
        for (int i = 0; i < 8; ++i)
        {
            d.add (16);                                                          // Gruppenkanal = global
            control (faderCC[i], 0); control (knobCC[i], 0);
            control (soloCC[i], 1); control (muteCC[i], 1); control (recCC[i], 1);
        }
        d.add ((juce::uint8) (transportCh - 1));
        for (int cc : { 58, 59, 46, 60, 61, 62, 43, 44, 42, 41, 45 })              // Track < >, Cycle, Marker, Rew ... Rec
            control (cc, 0);
        for (int i = 0; i < 5; ++i) d.add (127);
        for (int i = 0; i < 16; ++i) d.add (0);

        // 7 Byte -> 8 MIDI-Byte, das erste sammelt die obersten Bits
        juce::MemoryBlock out;
        for (int i = 0; i < d.size(); i += 7)
        {
            juce::uint8 high = 0;
            for (int b = 0; b < 7 && i + b < d.size(); ++b) high |= (juce::uint8) (((d[i + b] >> 7) & 1) << b);
            out.append (&high, 1);
            for (int b = 0; b < 7 && i + b < d.size(); ++b) { juce::uint8 v = d[i + b] & 0x7f; out.append (&v, 1); }
        }
        return out;
    }

    void sendScene (int deviceChannel) { sendScene (deviceChannel, *output); }
    // weitere angeschlossene nanos (zweites, drittes Geraet): gleiche Einstellung auf allen Kanaelen, gleiche LEDs
    void configureExtras() { for (auto& x : extras) for (int ch = 0; ch < 16; ++ch) sendScene (ch, *x); }
    void sendLed (const juce::MidiMessage& m) { output->sendMessageNow (m); for (auto& x : extras) x->sendMessageNow (m); }
    void sendScene (int deviceChannel, juce::MidiOutput& out)
    {
        juce::MemoryBlock msg;
        const juce::uint8 head[] = { 0xF0, 0x42, (juce::uint8) (0x40 | (deviceChannel & 15)), 0x00, 0x01, 0x13, 0x00,
                                     0x7F, 0x7F, 0x02, 0x03, 0x05, 0x40 };
        msg.append (head, sizeof (head));
        msg.append (sceneData().getData(), sceneData().getSize());
        const juce::uint8 end = 0xF7;
        msg.append (&end, 1);
        out.sendMessageNow (juce::MidiMessage (msg.getData(), (int) msg.getSize()));
    }

    // ---------- Verbindung
    // Alle nanos in der Liste (Windows nennt zweite Anschluesse anderer Geraete "MIDIOUT2 (...)", die zaehlen nicht)
    static juce::StringArray findDevices (const juce::Array<juce::MidiDeviceInfo>& list)
    {
        juce::StringArray ids;
        for (auto& d : list) if (FLMidiSetup::isNano (d.name)) ids.addIfNotAlreadyThere (d.identifier);
        return ids;
    }

    void connect()
    {
        extras.clear(); openOuts.clear();
        for (auto& id : findDevices (juce::MidiOutput::getAvailableDevices()))
        {
            auto o = juce::MidiOutput::openDevice (id); if (o == nullptr) continue;          // belegt (z. B. KORG KONTROL Editor)
            openOuts.add (id);
            if (output == nullptr) output = std::move (o); else extras.push_back (std::move (o));
        }
        if (output == nullptr) { setStatus (Status::notFound); return; }

        const auto inIds = findDevices (juce::MidiInput::getAvailableDevices());
        if (! inIds.isEmpty())
        {
            selfRef = juce::WeakReference<NanoLive> (this);   // im Haupt-Thread anlegen, vor dem Oeffnen (Antwort kommt im MIDI-Thread)
            input = juce::MidiInput::openDevice (inIds[0], this);
            if (input != nullptr) input->start();
        }
        setStatus (Status::searching);
        sent.fill (-1);
        pwmSent.fill (-1);
        identityTries = 0;
        askIdentity();
    }

    void askIdentity()
    {
        const juce::uint8 ask[] = { 0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7 };       // "Wer bist du?"
        output->sendMessageNow (juce::MidiMessage (ask, sizeof (ask)));
        askedAt = juce::Time::getMillisecondCounterHiRes();
        ++identityTries;
    }

    void disconnect()
    {
        pwm.stopTimer();
        const juce::ScopedLock sl (outputLock);
        if (output != nullptr && status == Status::connected)
            for (int i = 0; i < 30; ++i) sendLed (ledMessage (i, false));    // alles aus (alle nanos)
        if (input != nullptr) input->stop();
        input.reset();
        extras.clear();
        output.reset();
        openOuts.clear();
        configured = false;
    }

    // Antwort auf die Geraete-Anfrage (kommt aus dem MIDI-Thread)
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override
    {
        if (! m.isSysEx()) return;
        auto* d = m.getSysExData();
        int n = m.getSysExDataSize();
        // 7E <kanal> 06 02 42 13 01 ...
        if (n >= 7 && d[0] == 0x7E && d[2] == 0x06 && d[3] == 0x02 && d[4] == 0x42 && d[5] == 0x13 && d[6] == 0x01)
        {
            int channel = d[1] & 15;
            juce::MessageManager::callAsync ([safe = selfRef, channel]
            {
                if (safe != nullptr) safe->deviceAnswered (channel);
            });
        }
    }

    void deviceAnswered (int channel)
    {
        if (output == nullptr || configured) return;
        sendScene (channel);
        configureExtras();
        configured = true;
        sent.fill (-1);
        setStatus (Status::connected);
    }

    void timerCallback() override
    {
        double now = juce::Time::getMillisecondCounterHiRes();

        // Einmal pro Sekunde: laeuft FL? Ist das Geraet noch da?
        if (now >= flCheckAt)
        {
            flCheckAt = now + 1000.0;
            if (Platform::findFL().running)
            {
                if (status != Status::paused) { disconnect(); setStatus (Status::paused); }
                return;
            }
            const auto there = findDevices (juce::MidiOutput::getAvailableDevices());
            const bool present = ! there.isEmpty();
            // Eine offene nano ist weg, oder eine weitere wurde angesteckt: neu verbinden, sonst bleibt sie dunkel
            bool changed = there != known;
            for (auto& id : openOuts) changed = changed || ! there.contains (id);
            changed = changed || replugged; replugged = false;
            known = there;
            if (output != nullptr && changed) { disconnect(); setStatus (Status::searching); }
            if (output == nullptr)
            {
                if (present || status != Status::notFound) connect();
                if (output == nullptr) return;
            }
        }
        if (output == nullptr) return;

        // Ohne Antwort (z. B. kein MIDI-Eingang): nach 3 Versuchen auf allen Kanaelen einstellen
        if (! configured)
        {
            if (now - askedAt > 400.0)
            {
                if (identityTries < 3) askIdentity();
                else
                {
                    for (int ch = 0; ch < 16; ++ch) sendScene (ch);
                    configureExtras();
                    configured = true;
                    sent.fill (-1);
                    pwmSent.fill (-1);
                    setStatus (Status::connected);
                }
            }
            return;
        }

        if (! getLevels) return;
        auto* levels = getLevels();
        for (int i = 0; i < 30; ++i) target[(size_t) i].store (levels[i]);
        if (! pwm.isTimerRunning()) pwm.startTimer (4);          // 250 x pro Sekunde: weiches Heller/Dunkler
    }

    // Zwischenstufen per sehr schnellem Ein/Aus (Sigma-Delta, 250 Hz) - das Auge sieht ein gleichmaessiges Glimmen.
    // Die LEDs selbst kennen nur an/aus.
    struct Pwm : juce::HighResolutionTimer
    {
        explicit Pwm (NanoLive& o) : owner (o) {}
        void hiResTimerCallback() override { owner.pwmTick(); }
        NanoLive& owner;
    };

    void pwmTick()
    {
        const juce::ScopedLock sl (outputLock);
        if (output == nullptr || ! configured) return;
        for (int i = 0; i < 30; ++i)
        {
            float level = juce::jlimit (0.0f, 1.0f, target[(size_t) i].load());
            bool on;
            if (level >= 0.97f) { on = true; charge[(size_t) i] = 0.0f; }
            else if (level <= 0.04f) { on = false; charge[(size_t) i] = 0.0f; }
            else
            {
                charge[(size_t) i] += level;
                on = charge[(size_t) i] >= 1.0f;
                if (on) charge[(size_t) i] -= 1.0f;
            }
            int v = on ? 1 : 0;
            if (pwmSent[(size_t) i] != v)
            {
                sendLed (ledMessage (i, on));
                pwmSent[(size_t) i] = v;
            }
        }
    }

    void setStatus (Status s)
    {
        if (s == status) return;
        status = s;
        if (onStatusChange) onStatusChange();
    }

    bool active = false, configured = false;
    Status status = Status::off;
    std::unique_ptr<juce::MidiOutput> output;
    std::vector<std::unique_ptr<juce::MidiOutput>> extras;     // zweite, dritte ... nano bekommen dieselben LEDs
    bool replugged = false;                                     // Kabel kurz raus und wieder rein: gleiche Kennung, aber das Geraet hat alles vergessen
    juce::MidiDeviceListConnection plugs { juce::MidiDeviceListConnection::make ([this] { replugged = true; flCheckAt = juce::jmin (flCheckAt, juce::Time::getMillisecondCounterHiRes() + 300.0); }) };
    juce::StringArray openOuts, known;                          // geoeffnete / zuletzt gesehene nanos
    std::unique_ptr<juce::MidiInput> input;
    std::array<int, 30> sent {};
    std::array<int, 30> pwmSent {};
    std::array<std::atomic<float>, 30> target {};
    float charge[30] {};
    juce::CriticalSection outputLock;
    Pwm pwm { *this };
    double flCheckAt = 0.0, askedAt = 0.0;
    int identityTries = 0;

    juce::WeakReference<NanoLive> selfRef;
    JUCE_DECLARE_WEAK_REFERENCEABLE (NanoLive)
};
