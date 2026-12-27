#pragma once
#include <JuceHeader.h>
#include "Text.h"

// Eigene virtuelle MIDI-Ports (wie ein Kabel im Rechner): was ein Programm an den Port sendet, kommt am gleichnamigen
// Eingang wieder heraus. Selbst geschrieben, enthaelt nichts von loopMIDI.
//   Mac:     CoreMIDI, die Ports bestehen, solange das FL Tool laeuft (es bleibt neben FL offen).
//   Windows: ein eigener Port braucht einen signierten Treiber oder Microsofts "Windows MIDI Services" (Windows 11).
//            Das Tool legt den Port ueber Microsofts Werkzeug "midi.exe" an, wenn es da ist, und prueft danach, ob
//            Windows ihn wirklich zeigt. Ohne dieses Werkzeug bleibt nur ein fremdes Programm.
namespace MidiPorts
{
    // Ein virtueller Port des Betriebssystems. onMessage kommt vom MIDI-Thread.
    struct Endpoint
    {
        virtual ~Endpoint() = default;
        std::function<void (const juce::MidiMessage&)> onMessage;
        virtual void send (const juce::MidiMessage&) = 0;
        virtual void start() {}                                 // erst aufrufen, wenn onMessage gesetzt ist
        juce::String systemId;                                  // Windows: Kennung zum Entfernen
    };

    struct Backend
    {
        virtual ~Backend() = default;
        virtual std::unique_ptr<Endpoint> create (const juce::String& name, const juce::String& systemId, juce::String& error) = 0;
        virtual bool remove (Endpoint&, juce::String&) { return true; }      // Port auch im System loeschen
        virtual bool available() const = 0;
        virtual bool forwards() const { return true; }           // false: Windows leitet selbst weiter, keine Zaehler/Stumm
        virtual juce::StringArray existingNames() const = 0;
    };

    // ---------------------------------------------------------------- Mac (und Linux-Testbuild): CoreMIDI ueber JUCE
   #if ! JUCE_WINDOWS
    struct NativeEndpoint final : Endpoint, juce::MidiInputCallback
    {
        ~NativeEndpoint() override { if (in != nullptr) in->stop(); in.reset(); out.reset(); }
        bool open (const juce::String& name)
        {
            out = juce::MidiOutput::createNewDevice (name);      // erscheint in FL als Eingang
            in = juce::MidiInput::createNewDevice (name, this);  // erscheint in FL als Ausgang
            if (in == nullptr || out == nullptr) return false;
            return true;
        }
        void start() override { in->start(); }
        void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override { if (onMessage) onMessage (m); }
        void send (const juce::MidiMessage& m) override { if (out != nullptr) out->sendMessageNow (m); }
        std::unique_ptr<juce::MidiInput> in;
        std::unique_ptr<juce::MidiOutput> out;
    };
    struct NativeBackend final : Backend
    {
        std::unique_ptr<Endpoint> create (const juce::String& name, const juce::String&, juce::String& error) override
        {
            auto e = std::make_unique<NativeEndpoint>();
            if (e->open (name)) return e;
            error = de ("Das System hat den Port nicht angelegt.");
            return {};
        }
        bool available() const override { return true; }
        juce::StringArray existingNames() const override { juce::StringArray n; for (auto& d : juce::MidiInput::getAvailableDevices()) n.add (d.name); return n; }
    };
   #else
    // ------------------------------------------------------------ Windows: Windows MIDI Services
    struct NativeEndpoint final : Endpoint { void send (const juce::MidiMessage&) override {} };
    struct NativeBackend final : Backend
    {
        static juce::File tool()
        {
            // zuerst der geschuetzte Programm-Ordner, dann erst der Suchpfad (dort koennte jemand eine falsche midi.exe ablegen)
            if (auto f = juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory).getChildFile ("Windows MIDI Services/Tools/Console/midi.exe"); f.existsAsFile()) return f;
            for (auto& dir : juce::StringArray::fromTokens (juce::SystemStats::getEnvironmentVariable ("PATH", {}), ";", "\""))
                if (juce::File::isAbsolutePath (dir)) if (auto f = juce::File (dir).getChildFile ("midi.exe"); f.existsAsFile()) return f;
            return {};
        }
        static bool run (const juce::StringArray& args, juce::String& output)
        {
            juce::ChildProcess p;
            if (! p.start (args)) return false;
            if (! p.waitForProcessToFinish (15000)) { p.kill(); return false; }
            output = p.readAllProcessOutput();
            return p.getExitCode() == 0;
        }
        std::unique_ptr<Endpoint> create (const juce::String& name, const juce::String& systemId, juce::String& error) override
        {
            auto e = std::make_unique<NativeEndpoint>();
            e->systemId = systemId;
            if (existingNames().contains (name)) return e;       // gespeicherter Port ist nach dem Neustart schon da
            auto exe = tool();
            if (exe == juce::File()) { error = de ("Microsofts MIDI-Werkzeuge fehlen."); return {}; }
            juce::String out;
            for (auto kind : { "basic-loopback", "loopback" })   // aeltere Fassungen kennen nur "loopback"
            {
                juce::StringArray args { exe.getFullPathName(), kind, "create" };
                args.addArray (juce::StringArray { juce::String (kind) == "loopback" ? "--root-name" : "--name", name, "--save-to-config" });
                run (args, out);
                for (int i = 0; i < 20 && ! visible (name); ++i) juce::Thread::sleep (100);
                if (visible (name)) { e->systemId = juce::String (kind) + "|" + guidIn (out); return e; }
            }
            error = de ("Windows zeigt den Port nicht an.");
            return {};
        }
        bool remove (Endpoint& e, juce::String& error) override
        {
            auto kind = e.systemId.upToFirstOccurrenceOf ("|", false, false), id = e.systemId.fromFirstOccurrenceOf ("|", false, false);
            juce::String out;
            if (id.isEmpty() || ! run ({ tool().getFullPathName(), kind, "remove", "--association-id", id, "--save-to-config" }, out))
            { error = de ("Bitte in den Windows-MIDI-Einstellungen löschen."); return false; }
            return true;
        }
        bool available() const override { return tool() != juce::File(); }
        bool forwards() const override { return false; }
        bool visible (const juce::String& name) const { for (auto& n : existingNames()) if (n.startsWith (name)) return true; return false; }
        juce::StringArray existingNames() const override { juce::StringArray n; for (auto& d : juce::MidiInput::getAvailableDevices()) n.add (d.name); return n; }
        static juce::String guidIn (const juce::String& t)
        {
            auto id = t.fromFirstOccurrenceOf ("{", true, false).upToFirstOccurrenceOf ("}", true, false);
            return id.length() == 38 ? id : juce::String();
        }
    };
   #endif

    // ---------------------------------------------------------------- Ein Port mit Weiterleitung und Zaehlern
    struct Port
    {
        juce::String name, systemId, error;
        std::atomic<bool> muted { false }, feedback { false };
        std::atomic<juce::int64> bytes { 0 }, messages { 0 };
        juce::int64 lastBytes = 0, lastMessages = 0;
        int bytesPerSecond = 0;
        std::unique_ptr<Endpoint> endpoint;                      // zuletzt: wird zuerst abgebaut, dann ist kein Callback mehr offen
        bool active() const { return endpoint != nullptr; }
    };

    class Manager : private juce::Timer
    {
    public:
        static constexpr int feedbackLimit = 4000;               // Meldungen je Sekunde: mehr schafft kein Regler, das ist eine Schleife
        explicit Manager (std::unique_ptr<Backend> b = std::make_unique<NativeBackend>()) : backend (std::move (b)) {}
        ~Manager() override { stopTimer(); ports.clear(); }

        std::function<void()> onChange, onTick;

        static juce::String cleanName (const juce::String& n) { return n.retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_").trim().substring (0, 31).trim(); }

        bool add (const juce::String& wanted, juce::String& error, const juce::String& systemId = {}, bool muted = false)
        {
            auto name = cleanName (wanted);
            if (name.isEmpty()) { error = de ("Bitte einen Namen eingeben (Buchstaben, Zahlen, Leerzeichen)."); return false; }
            if (find (name) != nullptr) { error = de ("Diesen Port gibt es schon."); return false; }
            auto* p = ports.add (new Port()); p->name = name; p->systemId = systemId; p->muted = muted;
            const bool ok = open (*p);
            error = p->error;
            if (! ok && systemId.isEmpty() && ! restoring) ports.removeObject (p);
            startTimer (1000);
            changed();
            return ok;
        }
        bool remove (const juce::String& name, juce::String& error)
        {
            auto* p = find (name);
            if (p == nullptr) return false;
            const bool ok = p->endpoint == nullptr || backend->remove (*p->endpoint, error);
            ports.removeObject (p);
            changed();
            return ok;
        }
        void setMuted (const juce::String& name, bool m) { if (auto* p = find (name)) { p->muted = m; if (! m) p->feedback = false; changed(); } }
        Port* find (const juce::String& name) const { for (auto* p : ports) if (p->name.equalsIgnoreCase (name)) return p; return nullptr; }
        const juce::OwnedArray<Port>& list() const { return ports; }
        Backend& system() const { return *backend; }

        // gespeichert als Zeilen "Name<Tab>stumm<Tab>Kennung"
        juce::String toString() const
        {
            juce::StringArray l;
            for (auto* p : ports) l.add (p->name + "\t" + (p->muted && ! p->feedback ? "1" : "0") + "\t" + p->systemId);
            return l.joinIntoString ("\n");
        }
        void restore (const juce::String& text)
        {
            const juce::ScopedValueSetter<bool> guard (restoring, true);
            for (auto& line : juce::StringArray::fromLines (text))
            {
                auto t = juce::StringArray::fromTokens (line, "\t", {});
                juce::String err;
                if (t.size() >= 2 && ports.size() < 16) add (t[0], err, t[2], t[1] == "1");
            }
        }
        void tick()                                              // einmal je Sekunde (Tests rufen es direkt)
        {
            bool looped = false;
            for (auto* p : ports)
            {
                const auto b = p->bytes.load(), m = p->messages.load();
                p->bytesPerSecond = (int) (b - p->lastBytes);
                if (m - p->lastMessages > feedbackLimit && ! p->muted) { p->muted = true; p->feedback = true; looped = true; }
                p->lastBytes = b; p->lastMessages = m;
            }
            if (looped) changed();
            if (onTick) onTick();
        }

    private:
        bool open (Port& p)
        {
            p.error = {};
            auto e = backend->create (p.name, p.systemId, p.error);
            if (e == nullptr) return false;
            p.systemId = e->systemId;
            auto* raw = e.get();
            e->onMessage = [&p, raw] (const juce::MidiMessage& m)
            {
                p.bytes += m.getRawDataSize(); ++p.messages;
                if (! p.muted) raw->send (m);
            };
            p.endpoint = std::move (e);
            p.endpoint->start();
            return true;
        }
        void timerCallback() override { tick(); }
        void changed() { if (onChange && ! restoring) onChange(); }
        std::unique_ptr<Backend> backend;
        juce::OwnedArray<Port> ports;
        bool restoring = false;
    };

    // Echter Durchlauf: Port anlegen, als fremdes Programm oeffnen (Ausgang senden, Eingang empfangen), Note vergleichen
    inline juce::String selfTest()
    {
        struct Rx : juce::MidiInputCallback { std::atomic<int> note { -1 }; void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override { if (m.isNoteOn()) note = m.getNoteNumber(); } } rx;
        const juce::String name ("OT Selbsttest");
        Manager m; juce::String err;
        if (! m.add (name, err)) return "FEHLER anlegen: " + err;
        juce::String inId, outId;
        for (int i = 0; i < 30 && (inId.isEmpty() || outId.isEmpty()); ++i)
        {
            juce::Thread::sleep (100);
            for (auto& d : juce::MidiInput::getAvailableDevices()) if (d.name.contains (name)) inId = d.identifier;
            for (auto& d : juce::MidiOutput::getAvailableDevices()) if (d.name.contains (name)) outId = d.identifier;
        }
        if (inId.isEmpty() || outId.isEmpty()) return "FEHLER: Port nicht sichtbar (Eingang " + juce::String (inId.isNotEmpty() ? "ja" : "nein") + ", Ausgang " + (outId.isNotEmpty() ? "ja" : "nein") + ")";
        auto in = juce::MidiInput::openDevice (inId, &rx); auto out = juce::MidiOutput::openDevice (outId);
        if (in == nullptr || out == nullptr) return "FEHLER oeffnen";
        in->start(); juce::Thread::sleep (200);
        out->sendMessageNow (juce::MidiMessage::noteOn (1, 61, (juce::uint8) 100));
        for (int i = 0; i < 30 && rx.note < 0; ++i) juce::Thread::sleep (50);
        in->stop();
        if (m.find (name) == nullptr || rx.note != 61) return "FEHLER: Note kam nicht an (" + juce::String (rx.note.load()) + ")";
        return "OK Note 61, " + juce::String (m.find (name)->bytes.load()) + " Byte";
    }
}
