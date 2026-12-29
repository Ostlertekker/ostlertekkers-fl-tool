#pragma once
#include <JuceHeader.h>
#include "NanoConfig.h"
#include "Platform.h"

// MIDI-Manager fuer den nanoKONTROL2: Profile, MIDI-Monitor (mit Lernen) und Diagnose.
namespace Nano::Midi
{
    // ---------------------------------------------------------------- Namen der Bedienelemente
    static constexpr int groupCh = 2, transportCh = 16;
    inline const int* soloCC()  { static const int v[8] = { 32, 33, 34, 35, 36, 37, 38, 39 }; return v; }
    inline const int* muteCC()  { static const int v[8] = { 48, 49, 50, 51, 52, 53, 54, 55 }; return v; }
    inline const int* recCC()   { static const int v[8] = { 102, 103, 104, 105, 106, 107, 108, 109 }; return v; }
    inline const int* faderCC() { static const int v[8] = { 72, 73, 2, 3, 4, 5, 6, 74 }; return v; }
    inline const int* knobCC()  { static const int v[8] = { 16, 17, 18, 19, 20, 21, 22, 7 }; return v; }

    // Bedienelement aus einer Controller-Nachricht: "Fader 3", "S1", "PLAY" ... leer = unbekannt.
    // kind: 0 Fader, 1 Regler, 2 Taste; index = Nummer 0-7 (Fader/Regler) bzw. Tastenindex wie Settings::function
    struct Control { juce::String name; int kind = -1, index = -1; };
    inline Control controlFor (int channel, int cc)
    {
        if (channel == groupCh)
            for (int i = 0; i < 8; ++i)
            {
                if (faderCC()[i] == cc) return { "Fader " + juce::String (i + 1), 0, i };
                if (knobCC()[i] == cc)  return { juce::String::fromUTF8 ("Drehregler ") + juce::String (i + 1), 1, i };
                if (soloCC()[i] == cc)  return { "S" + juce::String (i + 1), 2, i };
                if (muteCC()[i] == cc)  return { "M" + juce::String (i + 1), 2, 8 + i };
                if (recCC()[i] == cc)   return { "R" + juce::String (i + 1), 2, 16 + i };
            }
        if (channel == transportCh)
        {
            const int t[11] = { 46, 43, 44, 42, 41, 45, 58, 59, 60, 61, 62 };
            const char* n[11] = { "CYCLE", "REW", "FF", "STOP", "PLAY", "REC", "TRACK <", "TRACK >", "MARKER SET", "MARKER <", "MARKER >" };
            for (int i = 0; i < 11; ++i) if (t[i] == cc) return { n[i], 2, 24 + i };
        }
        return {};
    }
    inline juce::String describe (const juce::MidiMessage& m)
    {
        juce::String s;
        if (m.isController())
        {
            auto c = controlFor (m.getChannel(), m.getControllerNumber());
            s << "CC " << m.getControllerNumber() << " = " << m.getControllerValue() << "  (Kanal " << m.getChannel() << ")";
            if (c.name.isNotEmpty()) s << "  ->  " << c.name;
        }
        else if (m.isNoteOn()) s << "Note an " << juce::MidiMessage::getMidiNoteName (m.getNoteNumber(), true, true, 3) << "  Vel " << m.getVelocity() << "  (Kanal " << m.getChannel() << ")";
        else if (m.isNoteOff()) s << "Note aus " << juce::MidiMessage::getMidiNoteName (m.getNoteNumber(), true, true, 3) << "  (Kanal " << m.getChannel() << ")";
        else if (m.isSysEx()) s << "SysEx, " << m.getSysExDataSize() << " Bytes";
        else s << m.getDescription();
        return s;
    }

    // ---------------------------------------------------------------- Fader-/Regler-Funktionen (Anzeige)
    inline juce::String ccFunctionLabel (const juce::String& code)
    {
        auto kind = code.upToFirstOccurrenceOf (":", false, false), n = code.fromFirstOccurrenceOf (":", false, false);
        if (kind == "MXVOL") return n == "0" ? juce::String::fromUTF8 ("Master-Lautstärke") : juce::String::fromUTF8 ("Mixer-Lautstärke Insert ") + n;
        if (kind == "MXPAN") return n == "0" ? juce::String ("Master-Panorama") : "Mixer-Panorama Insert " + n;
        if (kind == "CHVOL") return juce::String::fromUTF8 ("Kanal-Lautstärke ") + n;
        if (kind == "CHPAN") return "Kanal-Panorama " + n;
        return "Link to controller (FL)";
    }

    // ---------------------------------------------------------------- Profile
    struct Profile { const char* name; const char* description; };
    inline const std::vector<Profile>& profiles()
    {
        static const std::vector<Profile> p {
            { "Hardtekk Mixer",   "Fader = Mixer-Lautstärke Insert 1–8, Drehregler = Panorama 1–8, S = Solo, M = Mute (Insert 1–8)." },
            { "Kick Design",      "Fader = Kanal-Lautstärke 1–8 (Kick-Layer), Drehregler = Kanal-Panorama, S = Kanal-Solo, M = Kanal-Mute." },
            { "Bass Control",     "Fader/Drehregler = Lautstärke/Panorama Insert 9–16 (Bass-Spuren), S = Solo, M = Mute Insert 9–16." },
            { "FX Control",       "Fader/Drehregler bleiben „Link to controller“ für deine FX-Plugins, M = Mute Insert 17–24 (FX-Busse)." },
            { "Mastering",        "Fader 8 = Master-Lautstärke, Fader 1–7 = Insert 1–7, Drehregler frei (Link), S/M = Solo/Mute 1–7." },
            { "Live Performance", "Fader = Insert 1–8, M = Kanal-Mute 1–8 (live rein/raus), S = Kanal-Solo, CYCLE = Loop, MARKER < > = Pattern." } };
        return p;
    }
    // Wendet ein Profil an. Lichter, Lichtshow und alles andere bleiben, wie sie sind.
    inline void applyProfile (Settings& s, int index)
    {
        auto fill = [] (juce::StringArray& a, const char* kind, int first) { for (int i = 0; i < 8; ++i) a.set (i, juce::String (kind) + ":" + juce::String (first + i)); };
        auto link = [] (juce::StringArray& a) { for (int i = 0; i < 8; ++i) a.set (i, "LINK"); };
        switch (index)
        {
            case 0: fill (s.fnFader, "MXVOL", 1); fill (s.fnKnob, "MXPAN", 1); fill (s.fnSolo, "MXSOLO", 1); fill (s.fnMute, "MXMUTE", 1); link (s.fnRec); break;
            case 1: fill (s.fnFader, "CHVOL", 1); fill (s.fnKnob, "CHPAN", 1); fill (s.fnSolo, "CHSOLO", 1); fill (s.fnMute, "CHMUTE", 1); link (s.fnRec); break;
            case 2: fill (s.fnFader, "MXVOL", 9); fill (s.fnKnob, "MXPAN", 9); fill (s.fnSolo, "MXSOLO", 9); fill (s.fnMute, "MXMUTE", 9); link (s.fnRec); break;
            case 3: link (s.fnFader); link (s.fnKnob); link (s.fnSolo); fill (s.fnMute, "MXMUTE", 17); link (s.fnRec); break;
            case 4: fill (s.fnFader, "MXVOL", 1); s.fnFader.set (7, "MXVOL:0"); link (s.fnKnob); fill (s.fnSolo, "MXSOLO", 1); fill (s.fnMute, "MXMUTE", 1);
                    s.fnSolo.set (7, "LINK"); s.fnMute.set (7, "LINK"); link (s.fnRec); break;
            default: fill (s.fnFader, "MXVOL", 1); link (s.fnKnob); fill (s.fnSolo, "CHSOLO", 1); fill (s.fnMute, "CHMUTE", 1); link (s.fnRec);
                     s.fnOther[0] = "LOOPMODE"; s.fnOther[9] = "PAT-"; s.fnOther[10] = "PAT+"; break;
        }
    }
    // Welches Profil passt genau zu den Einstellungen? -1 = eigene Belegung
    inline int matchingProfile (const Settings& s)
    {
        for (int i = 0; i < (int) profiles().size(); ++i)
        {
            Settings t = s; applyProfile (t, i);
            if (t.fnFader == s.fnFader && t.fnKnob == s.fnKnob && t.fnSolo == s.fnSolo && t.fnMute == s.fnMute && t.fnRec == s.fnRec) return i;
        }
        return -1;
    }

    // ---------------------------------------------------------------- MIDI-Monitor
    class Monitor : private juce::MidiInputCallback, private juce::AsyncUpdater
    {
    public:
        struct Entry { double time; juce::MidiMessage msg; };
        std::function<void()> onMessages;
        std::function<void (const juce::MidiMessage&)> onMessage;      // im UI-Thread, fuer Lernen

        ~Monitor() override { close(); }
        static juce::Array<juce::MidiDeviceInfo> inputs() { return juce::MidiInput::getAvailableDevices(); }
        static int nanoIndex (const juce::Array<juce::MidiDeviceInfo>& list)
        {
            for (int i = 0; i < list.size(); ++i) if (FLMidiSetup::isNano (list[i].name)) return i;
            return -1;
        }
        juce::String open (const juce::MidiDeviceInfo& dev)
        {
            close();
            input = juce::MidiInput::openDevice (dev.identifier, this);
            if (input == nullptr)
                return juce::String::fromUTF8 ("Konnte „") + dev.name + juce::String::fromUTF8 ("“ nicht öffnen. Unter Windows: FL Studio (oder eine andere App) benutzt den Anschluss gerade.");
            input->start();
            name = dev.name;
            return {};
        }
        void close() { if (input) { input->stop(); input.reset(); } name.clear(); }
        bool isOpen() const { return input != nullptr; }
        juce::String deviceName() const { return name; }
        std::vector<Entry> entries() const { const juce::ScopedLock sl (lock); return { log.begin(), log.end() }; }
        void clear() { const juce::ScopedLock sl (lock); log.clear(); }
        // Tests/Simulation: Nachricht so behandeln, als kaeme sie vom Geraet
        void inject (const juce::MidiMessage& m) { handleIncomingMidiMessage (nullptr, m); handleUpdateNowIfNeeded(); }
    private:
        void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override
        {
            {
                const juce::ScopedLock sl (lock);
                log.push_back ({ juce::Time::getMillisecondCounterHiRes(), m });
                while (log.size() > 300) log.pop_front();
                pending.push_back (m);
            }
            triggerAsyncUpdate();
        }
        void handleAsyncUpdate() override
        {
            std::vector<juce::MidiMessage> msgs;
            { const juce::ScopedLock sl (lock); msgs.swap (pending); }
            for (auto& m : msgs) if (onMessage) onMessage (m);
            if (onMessages) onMessages();
        }
        std::unique_ptr<juce::MidiInput> input;
        juce::String name;
        juce::CriticalSection lock;
        std::deque<Entry> log;
        std::vector<juce::MidiMessage> pending;
    };

    // ---------------------------------------------------------------- Diagnose
    struct Check { juce::String title, detail; int level = 0; };          // 0 ok, 1 Hinweis, 2 Problem
    inline std::vector<Check> diagnose (const Settings& s, bool portInUseByTool = false)
    {
        std::vector<Check> r;
        auto ins = juce::MidiInput::getAvailableDevices();
        auto outs = juce::MidiOutput::getAvailableDevices();
        bool inOk = Monitor::nanoIndex (ins) >= 0, outOk = false;
        for (auto& o : outs) outOk |= FLMidiSetup::isNano (o.name);
        r.push_back ({ "nanoKONTROL2 angeschlossen", inOk && outOk ? juce::String::fromUTF8 ("Eingang und Ausgang gefunden.")
                                                               : inOk || outOk ? juce::String::fromUTF8 ("Nur teilweise gefunden – Kabel neu einstecken.")
                                                                               : juce::String::fromUTF8 ("Nicht gefunden. Per USB anstecken; KORG KONTROL Editor schließen."),
                       inOk && outOk ? 0 : 2 });
        auto st = installState();
        r.push_back ({ "FL-Skript installiert", st == InstallState::current ? juce::String::fromUTF8 ("Aktuelle Version im FL-Hardware-Ordner.")
                                               : st == InstallState::outdated ? juce::String::fromUTF8 ("Ältere Version – unter „Start“ neu installieren.")
                                               : juce::String::fromUTF8 ("Fehlt – unter „Start“ installieren, den Rest stellt das FL Tool in FL automatisch ein."),
                       st == InstallState::current ? 0 : st == InstallState::outdated ? 1 : 2 });
        // Wo FL die Skripte sucht (FLs Benutzerdaten-Ordner) - bisher fest "Dokumente", das war bei manchen Windows-
        // Nutzern (OneDrive-Dokumente, eigener FL-Datenordner) der Grund, dass die NanoKonfig in FL fehlte
        {
            auto ud = FLMidiSetup::flUserDataFolder();
            bool custom = ud != FLMidiSetup::documentsUserDataFolder();
            r.push_back ({ "FL-Benutzerordner", ud.getFullPathName() + (custom ? juce::String::fromUTF8 (" (eigener Ordner aus FLs Einstellungen – das Skript liegt dort)")
                                                                             : juce::String::fromUTF8 (" (Standard)")), 0 });
        }
        {
            auto fm = FLMidiSetup::inspectNow (scriptFolder().getFileName());
            bool flRunning = Platform::findFL().running;
           #if JUCE_WINDOWS || JUCE_MAC
            if (fm.versions == 0)
                r.push_back ({ "FL MIDI-Einstellungen", juce::String::fromUTF8 ("FL hat noch keine gespeichert. FL einmal starten und beenden – danach trägt das Tool die nano selbst ein."), 1 });
            else if (fm.inputs == 0)
                r.push_back ({ "FL MIDI-Einstellungen", juce::String::fromUTF8 ("FL kennt die nano noch nicht. Angesteckt einmal FL starten und beenden – danach trägt das Tool sie selbst ein."), 1 });
            else if (fm.changed)
                r.push_back ({ "FL MIDI-Einstellungen", flRunning ? juce::String::fromUTF8 ("Noch nicht eingetragen – geschieht automatisch, sobald FL beendet ist (FL überschreibt seine Einstellungen beim Beenden).")
                                                                  : juce::String::fromUTF8 ("Noch nicht eingetragen – geschieht automatisch beim nächsten FL-Start über das Tool."), 1 });
            else
            {
                juce::StringArray once; for (auto& l : fm.log) once.addIfNotAlreadyThere (l);      // mehrere FL-Versionen: jede nano nur einmal nennen
                const auto known = FLMidiSetup::nanosNow (scriptFolder().getFileName());
                int nanos = (int) known.devices.size(), lines = 0; for (auto& l : once) lines += l.startsWith ("Eingang ") ? 1 : 0;
                if (nanos == 0) nanos = lines;
                r.push_back ({ "FL MIDI-Einstellungen", juce::String (nanos) + juce::String::fromUTF8 (nanos == 1 ? " nano eingetragen: " : " nanos eingetragen: ")
                                                         + once.joinIntoString ("; ").replace ("Eingang ", "").replace (" -> ", " → ")
                                                         + (! known.twins.empty() ? juce::String::fromUTF8 (" (je FL-Version ein anderer Port, das Skript gleicht es aus)") : juce::String()), 0 });
            }
           #else
            juce::ignoreUnused (fm, flRunning);
           #endif
        }
        auto cfg = scriptFolder().getChildFile (cfgName);
        bool cfgOk = cfgCurrent (s);
        r.push_back ({ "Einstellungen beim Skript", cfgOk ? juce::String::fromUTF8 ("Konfiguration geschrieben und signiert – entspricht dem Tool.")
                                                   : cfg.existsAsFile() ? juce::String::fromUTF8 ("Datei weicht ab – eine Änderung speichern schreibt sie neu.")
                                                                        : juce::String::fromUTF8 ("Noch keine Konfiguration geschrieben."),
                       cfgOk ? 0 : 1 });
        bool fl = Platform::findFL().running;
        if (! fl && outOk && ! portInUseByTool)
        {
            int busy = 0, total = 0;
            for (auto& o : outs)
                if (FLMidiSetup::isNano (o.name)) { ++total; if (juce::MidiOutput::openDevice (o.identifier) == nullptr) ++busy; }
            if (busy > 0)
                r.push_back ({ "MIDI-Anschluss", juce::String::fromUTF8 ("Belegt – ein anderes Programm (z. B. KORG KONTROL Editor) benutzt die nano. Schließen, sonst kann FL sie nicht ansprechen."), 2 });
            else
                r.push_back ({ "MIDI-Anschluss", total > 1 ? juce::String (total) + juce::String::fromUTF8 (" nanos, alle frei.") : juce::String::fromUTF8 ("Frei."), 0 });
        }
        r.push_back ({ "FL Studio", fl ? juce::String::fromUTF8 ("Läuft – das Skript steuert die nano. Unter Windows ist der MIDI-Anschluss dann belegt (Monitor geht nicht).")
                                       : juce::String::fromUTF8 ("Läuft nicht – Monitor und Live-Vorschau können die nano benutzen."), fl ? 1 : 0 });
        // Laeuft FL: meldet sich das Skript auf jeder nano, und antwortet das Geraet?
        if (fl && st == InstallState::current)
            for (auto& same : FLMidiSetup::nanosNow (scriptFolder().getFileName()).devices)
            {
                const int port = livePort (same);
                auto z = scriptState (port);
                r.push_back ({ "nano auf Port " + juce::String (port),
                               ! z.running ? juce::String::fromUTF8 ("Das Skript meldet sich nicht. Nach einem Update FL einmal neu starten; sonst ist diese nano nicht angesteckt.")
                               : ! z.output ? juce::String::fromUTF8 ("Skript läuft, aber ohne MIDI-Ausgang – die LEDs bleiben dunkel. FL beenden, das FL Tool trägt ihn ein.")
                               : ! z.answered ? juce::String::fromUTF8 ("Skript läuft, aber das Gerät antwortet nicht. Kabel neu einstecken, am besten direkt am Rechner statt am Hub.")
                               : z.setup != "ok" && z.setup != "?" ? juce::String::fromUTF8 ("Skript läuft, Gerät nicht eingestellt: ") + z.setup
                                                                   : juce::String::fromUTF8 ("Skript läuft, Ausgang verbunden, Gerät antwortet."),
                               ! z.running ? 1 : ! z.output || ! z.answered ? 2 : z.setup != "ok" && z.setup != "?" ? 1 : 0 });
            }
        int profile = matchingProfile (s);
        r.push_back ({ "Belegung", profile >= 0 ? juce::String::fromUTF8 ("Profil „") + profiles()[(size_t) profile].name + juce::String::fromUTF8 ("“")
                                                : juce::String::fromUTF8 ("Eigene Belegung"), 0 });
        return r;
    }
}
