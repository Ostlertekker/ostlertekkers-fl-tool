#pragma once
#include <JuceHeader.h>
#include <map>
#include <set>
#include "Platform.h"

// Stellt in FL Studio die MIDI-Einstellungen fuer den nanoKONTROL2 selbst ein, damit niemand mehr
// in "Options > MIDI settings" etwas anklicken muss:
//   Eingang: Enable an, Controller type = OstlerTekkers NanoKonfig, Port N, verknuepfter Ausgang
//   Ausgang: gleicher Port N (sonst bleiben die LEDs dunkel - Beat-Sync/Blinken braucht den Ausgang)
// FL speichert das unter HKCU\Software\Image-Line\FL Studio <Version>\Devices\MIDI input|output\<Geraet>
// (auf dem Mac dieselbe Struktur in ~/Library/Preferences/Image-Line/reg.xml - dort so nachgesehen).
// Werte: Enabled=1, Port, Type=-3 (Skript), ScriptFolder=<Ordner des Skripts>, LinkedOutName=<Ausgang>.
// Nur schreiben, wenn FL NICHT laeuft (FL schreibt seine Einstellungen beim Beenden zurueck).
// Der Datentyp jedes Werts wird von FL uebernommen (vorhandener Wert oder derselbe Wert bei einem
// anderen Geraet). Ist kein Typ bekannt, wird der Wert nicht angefasst.
namespace FLMidiSetup
{
    constexpr juce::uint32 typeString = 1, typeDword = 4;        // REG_SZ, REG_DWORD

    struct Store
    {
        virtual ~Store() = default;
        virtual juce::StringArray subKeys (const juce::String& path) = 0;
        virtual bool read (const juce::String& path, const juce::String& name, juce::String& value, juce::uint32& type) = 0;
        virtual bool write (const juce::String& path, const juce::String& name, const juce::String& value, juce::uint32 type) = 0;
        virtual bool slashNests() const { return false; }        // reg.xml: "A/B" liegt als Schluessel A\B
    };

    struct Result
    {
        int versions = 0, inputs = 0, outputs = 0, created = 0;
        bool changed = false;
        juce::StringArray log;
    };

    inline const juce::String base() { return "Software\\Image-Line"; }

    struct Device { juce::String key, name; };                      // Registry-Pfad (relativ) und Anzeigename

    inline bool isNano (const juce::String& n)
    {
        return n.containsIgnoreCase ("nanoKONTROL2") && ! n.startsWithIgnoreCase ("MIDIIN") && ! n.startsWithIgnoreCase ("MIDIOUT");
    }
    inline juce::String stripCopy (const juce::String& n)                // "nanoKONTROL2 CTRL #2" -> "nanoKONTROL2 CTRL"
    {
        auto i = n.lastIndexOf (" #");
        return i > 0 && n.substring (i + 2).containsOnly ("0123456789") ? n.substring (0, i) : n;
    }
    // "nanoKONTROL2-2": so nennt JUCE unter Windows das zweite gleiche Geraet. FL kennt den Namen nicht (dort "#2").
    inline juce::String stripJuceCopy (const juce::String& n)
    {
        const auto dash = n.lastIndexOfChar ('-');
        return dash > 0 && n.substring (dash + 1).isNotEmpty() && n.substring (dash + 1).containsOnly ("0123456789") ? n.substring (0, dash) : n;
    }
    inline juce::String copySuffix (const juce::String& n) { return n.substring (stripCopy (n).length()); }

    // Geraete unter "MIDI input"/"MIDI output": ein Schluessel mit Wert "Port"; Namen mit "/" legt FL
    // teils als zwei Ebenen ab ("nanoKONTROL2 SLIDER" \ "KNOB") - beides wird erkannt.
    inline std::vector<Device> devices (Store& s, const juce::String& path)
    {
        std::vector<Device> out;
        juce::String v; juce::uint32 t = 0;
        for (auto& k : s.subKeys (path))
        {
            if (s.read (path + "\\" + k, "Port", v, t)) out.push_back ({ k, k });
            for (auto& c : s.subKeys (path + "\\" + k))
                if (s.read (path + "\\" + k + "\\" + c, "Port", v, t)) out.push_back ({ k + "\\" + c, k + "/" + c });
        }
        return out;
    }

    // Typ eines Werts: vorhandener Wert, sonst derselbe Wert bei irgendeinem anderen Geraet
    inline bool typeFor (Store& s, const juce::String& path, const juce::String& name, const std::vector<juce::String>& samplePaths, juce::uint32& type)
    {
        juce::String v;
        if (s.read (path, name, v, type)) return true;
        for (auto& p : samplePaths) if (s.read (p, name, v, type)) return true;
        if (name == "ScriptFolder" || name == "LinkedOutName") { type = typeString; return true; }
        return false;
    }

    inline bool setValue (Store& s, Result& r, const juce::String& path, const juce::String& name, const juce::String& value,
                          const std::vector<juce::String>& samples)
    {
        juce::uint32 type = 0;
        if (! typeFor (s, path, name, samples, type)) { r.log.add ("Typ unbekannt, nicht gesetzt: " + name); return false; }
        juce::String old; juce::uint32 oldType = 0;
        bool had = s.read (path, name, old, oldType);
        if (had && old == value) return true;
        if (! s.write (path, name, value, type)) { r.log.add ("Schreiben fehlgeschlagen: " + path + " " + name); return false; }
        r.changed = true;
        return true;
    }

    // Wie viele nanos der Nutzer hat (NanoKonfig > Uebersicht): 0 = automatisch, sonst 1 bis 3
    inline int& wantedDevices() { static int n = 0; return n; }

    // Name der k-ten nano, abgeleitet vom Namen der ersten: KORG-Treiber zaehlt "nanoKONTROL2 1 ...", sonst haengt FL " #k" an
    inline juce::String nameOfCopy (const juce::String& first, int k)
    {
        auto n = stripCopy (first);
        if (k <= 1) return n;
        if (n.containsIgnoreCase ("nanoKONTROL2 1 ")) return n.replace ("nanoKONTROL2 1 ", "nanoKONTROL2 " + juce::String (k) + " ", true);
        return n + " #" + juce::String (k);
    }

    // Port, den dieselbe nano schon in einer anderen FL-Version hat (-1 = keiner). FL merkt sich Verknuepfungen im
    // Projekt mit der Portnummer: gleicher Port = Projekte laufen in beiden Versionen.
    inline int portElsewhere (Store& s, const juce::String& version, const juce::String& key, const juce::String& scriptFolder)
    {
        for (auto& ver : s.subKeys (base()))
        {
            if (ver == version || ! ver.startsWith ("FL Studio")) continue;
            const auto path = base() + "\\" + ver + "\\Devices\\MIDI input\\" + key;
            juce::String v; juce::uint32 t = 0;
            if (! s.read (path, "ScriptFolder", v, t) || v != scriptFolder || ! s.read (path, "Enabled", v, t) || v.getIntValue() == 0) continue;
            if (s.read (path, "Port", v, t) && v.getIntValue() >= 0 && v.getIntValue() <= 255) return v.getIntValue();
        }
        return -1;
    }

    // connectedIns/Outs: Namen der gerade angeschlossenen MIDI-Geraete (fuer den Fall, dass FL den nano noch nie gesehen hat)
    inline Result apply (Store& s, const juce::String& scriptFolder,
                         const juce::StringArray& connectedIns = {}, const juce::StringArray& connectedOuts = {})
    {
        Result r;
        for (auto& ver : s.subKeys (base()))
        {
            if (! ver.startsWith ("FL Studio")) continue;
            const auto inPath = base() + "\\" + ver + "\\Devices\\MIDI input";
            const auto outPath = base() + "\\" + ver + "\\Devices\\MIDI output";
            auto ins = devices (s, inPath), outs = devices (s, outPath);
            if (ins.empty() && outs.empty()) continue;
            ++r.versions;

            std::vector<juce::String> inSamples, outSamples;
            for (auto& d : ins) inSamples.push_back (inPath + "\\" + d.key);
            for (auto& d : outs) outSamples.push_back (outPath + "\\" + d.key);

            // nano noch nie in FL gesehen, aber angeschlossen: Eintraege anlegen (nur wenn die Typen bekannt sind)
            auto hasName = [] (const std::vector<Device>& v, const juce::String& n) { for (auto& d : v) if (d.name == n) return true; return false; };
            juce::uint32 tp = 0;
            const bool typesKnown = ! inSamples.empty() && typeFor (s, inSamples.front(), "Port", inSamples, tp)
                                 && typeFor (s, inSamples.front(), "Enabled", inSamples, tp) && typeFor (s, inSamples.front(), "Type", inSamples, tp);
            // mehrere gleiche Geraete: FL nennt das zweite "<Name> #2", das dritte "#3" ...
            auto withCopies = [] (const juce::StringArray& names, bool inputs)
            {
                juce::StringArray result; std::map<juce::String, int> count;
                for (auto n : names)
                {
                    // JUCE haengt unter Windows an gleiche Namen "-2", "-3" an; FL kennt den echten Namen und "#2"
                    if (names.contains (stripJuceCopy (n))) n = stripJuceCopy (n);
                    if (! isNano (n) || (inputs && n.containsIgnoreCase ("CTRL"))) continue;
                    int k = ++count[n];
                    result.add (k == 1 ? n : n + " #" + juce::String (k));
                }
                return result;
            };
            const auto nanoInNames = withCopies (connectedIns, true), nanoOutNames = withCopies (connectedOuts, false);
            auto addInput = [&] (const juce::String& n)
            {
                if (! hasName (ins, n) && typesKnown)
                {
                    auto key = s.slashNests() ? n.replace ("/", "\\") : n;
                    juce::uint32 t = 0;
                    typeFor (s, inPath + "\\" + key, "Port", inSamples, t);
                    if (s.write (inPath + "\\" + key, "Port", t == typeDword ? juce::String ((int) -1) : juce::String ("-1"), t))
                    {
                        ins.push_back ({ key, n }); ++r.created; r.changed = true;
                        juce::uint32 ti = 0;
                        if (typeFor (s, inPath + "\\" + key, "IDString", inSamples, ti)) s.write (inPath + "\\" + key, "IDString", "-", ti);
                        if (typeFor (s, inPath + "\\" + key, "ConnectionCounter", inSamples, ti)) s.write (inPath + "\\" + key, "ConnectionCounter", "0", ti);
                    }
                }
            };
            auto addOutput = [&] (const juce::String& n)
            {
                    if (! outSamples.empty() && ! hasName (outs, n))
                    {
                        juce::uint32 t = 0;
                        auto key = s.slashNests() ? n.replace ("/", "\\") : n;
                        if (typeFor (s, outPath + "\\" + key, "Port", outSamples, t) && s.write (outPath + "\\" + key, "Port", "-1", t))
                        { outs.push_back ({ key, n }); ++r.created; r.changed = true; }
                    }
            };
            for (auto& n : nanoInNames) addInput (n);
            for (auto& n : nanoOutNames) addOutput (n);

            // Altlast bis 2.0.66: erfundene Eintraege "nanoKONTROL2-2" abschalten, sie belegen sonst einen Port
            auto isGhost = [&hasName] (const std::vector<Device>& v, const Device& d) { return isNano (d.name) && stripJuceCopy (d.name) != d.name && hasName (v, stripJuceCopy (d.name)); };
            auto dropGhosts = [&] (std::vector<Device>& v, const juce::String& where, const std::vector<juce::String>& samples)
            {
                const auto all = v;
                for (auto& d : all)
                    if (isGhost (all, d))
                    {
                        juce::String cur; juce::uint32 t = 0;
                        if (s.read (where + "\\" + d.key, "Enabled", cur, t)) setValue (s, r, where + "\\" + d.key, "Enabled", "0", samples);
                        setValue (s, r, where + "\\" + d.key, "Port", "-1", samples);
                    }
                v.erase (std::remove_if (v.begin(), v.end(), [&] (const Device& d) { return isGhost (all, d); }), v.end());
            };
            dropGhosts (ins, inPath, inSamples);
            dropGhosts (outs, outPath, outSamples);

            // belegte Ports anderer (eingeschalteter) Eingaenge
            std::set<int> used;
            for (auto& d : ins)
            {
                if (isNano (d.name)) continue;
                juce::String v, en; juce::uint32 t;
                if (s.read (inPath + "\\" + d.key, "Port", v, t) && s.read (inPath + "\\" + d.key, "Enabled", en, t) && en.getIntValue() != 0 && v.getIntValue() >= 0)
                    used.insert (v.getIntValue());
            }
            auto freePort = [&used] (int preferred)
            {
                if (preferred >= 0 && preferred <= 255 && used.count (preferred) == 0) return preferred;
                for (int p = 1; p <= 255; ++p) if (used.count (p) == 0) return p;
                return 1;
            };

            // welche nano-Eingaenge: alle ohne " #n", oder solche, die schon verbunden waren
            std::vector<Device> nanoIns;
            for (auto& d : ins)
            {
                if (! isNano (d.name) || d.name.containsIgnoreCase ("CTRL")) continue;
                juce::String cc; juce::uint32 t;
                const bool copy = copySuffix (d.name).isNotEmpty();
                const bool wasConnected = s.read (inPath + "\\" + d.key, "ConnectionCounter", cc, t) && cc.getIntValue() > 0;
                const bool connectedNow = nanoInNames.contains (d.name);        // z. B. zweite nano gerade angesteckt
                if (! copy || wasConnected || connectedNow) nanoIns.push_back (d);
            }

            // Der Nutzer hat die Anzahl selbst gewaehlt: fehlende nanos schon vorbereiten (auch wenn gerade nicht
            // angesteckt), ueberzaehlige abschalten. Angesteckte zuerst, dann die schon eingeschalteten.
            if (const int want = wantedDevices(); want > 0 && ! nanoIns.empty())
            {
                auto rank = [&] (const Device& d)
                {
                    juce::String en; juce::uint32 t = 0;
                    return nanoInNames.contains (d.name) ? 0 : s.read (inPath + "\\" + d.key, "Enabled", en, t) && en.getIntValue() != 0 ? 1 : 2;
                };
                std::stable_sort (nanoIns.begin(), nanoIns.end(), [&] (const Device& a, const Device& b) { return rank (a) < rank (b); });
                const auto first = nanoIns.front().name;
                juce::String firstOut;
                for (auto& o : outs) if (isNano (o.name) && copySuffix (o.name).isEmpty()) { firstOut = o.name; break; }
                for (int k = 1; k <= 3 && (int) nanoIns.size() < want; ++k)
                {
                    const auto n = nameOfCopy (first, k);
                    addInput (n);
                    if (firstOut.isNotEmpty()) addOutput (nameOfCopy (firstOut, k));
                    for (auto& d : ins) if (d.name == n && ! hasName (nanoIns, n)) { nanoIns.push_back (d); break; }
                }
                if ((int) nanoIns.size() > want) nanoIns.resize ((size_t) want);
                for (auto& d : ins)
                {
                    if (! isNano (d.name) || hasName (nanoIns, d.name)) continue;
                    const auto path = inPath + "\\" + d.key;
                    juce::String sf; juce::uint32 t = 0;
                    if (! s.read (path, "ScriptFolder", sf, t) || sf != scriptFolder) continue;
                    setValue (s, r, path, "Enabled", "0", inSamples);
                    setValue (s, r, path, "Port", "-1", inSamples);
                }
            }

            std::set<juce::String> usedOuts;                    // jeder Ausgang gehoert genau einer nano
            for (auto& d : nanoIns)
            {
                const auto path = inPath + "\\" + d.key;
                juce::String cur; juce::uint32 t;
                int wish = s.read (path, "Port", cur, t) ? cur.getIntValue() : -1;
                if (wish < 0) wish = portElsewhere (s, ver, d.key, scriptFolder);      // neue FL-Version: derselbe Port wie in der alten
                int port = freePort (wish);
                used.insert (port);

                // passender Ausgang: gleicher Name, sonst "SLIDER/KNOB" -> "CTRL", sonst der einzige nano-Ausgang
                juce::String outName;
                auto findOut = [&outs] (const juce::String& n) -> const Device* { for (auto& o : outs) if (o.name.equalsIgnoreCase (n)) return &o; return nullptr; };
                auto isFree = [&usedOuts] (const Device* o) { return o != nullptr && usedOuts.count (o->key) == 0; };
                const Device* od = findOut (d.name);
                if (od == nullptr)
                {
                    auto base2 = stripCopy (d.name), suffix = copySuffix (d.name);
                    auto ctrl = base2.replace ("SLIDER/KNOB", "CTRL", true);
                    od = findOut (ctrl + suffix);
                    if (od == nullptr && isFree (findOut (ctrl))) od = findOut (ctrl);
                }
                if (od == nullptr)
                {
                    std::vector<const Device*> nanoOuts;
                    for (auto& o : outs) if (isNano (o.name) && copySuffix (o.name).isEmpty()) nanoOuts.push_back (&o);
                    if (nanoOuts.size() == 1) od = nanoOuts.front();
                }
                if (! isFree (od)) od = nullptr;                // sonst bekaeme die erste nano den falschen Port und bliebe dunkel
                if (od != nullptr) { outName = od->name; usedOuts.insert (od->key); }

                setValue (s, r, path, "Enabled", "1", inSamples);
                setValue (s, r, path, "Port", juce::String (port), inSamples);
                setValue (s, r, path, "Type", "-3", inSamples);
                setValue (s, r, path, "ScriptFolder", scriptFolder, inSamples);
                if (outName.isNotEmpty()) setValue (s, r, path, "LinkedOutName", outName, inSamples);
                ++r.inputs;
                r.log.add ("Eingang " + d.name + " -> Port " + juce::String (port) + (outName.isNotEmpty() ? ", Ausgang " + outName : juce::String (", kein Ausgang gefunden")));

                if (od != nullptr)
                {
                    const auto op = outPath + "\\" + od->key;
                    setValue (s, r, op, "Port", juce::String (port), outSamples);
                    juce::String sv; juce::uint32 st;
                    if (s.read (op, "Sync", sv, st) || ! outSamples.empty()) setValue (s, r, op, "Sync", "1", outSamples);
                    ++r.outputs;
                }
            }
        }
        return r;
    }

    // ---- Speicher fuer Tests (und als Vorlage): Pfad -> (Name -> (Wert, Typ))
    struct MemoryStore : Store
    {
        std::map<juce::String, std::map<juce::String, std::pair<juce::String, juce::uint32>>> keys;
        juce::StringArray subKeys (const juce::String& path) override
        {
            juce::StringArray r;
            auto prefix = path + "\\";
            for (auto& [k, v] : keys)
                if (k.startsWith (prefix))
                {
                    auto rest = k.substring (prefix.length()).upToFirstOccurrenceOf ("\\", false, false);
                    r.addIfNotAlreadyThere (rest);
                }
            return r;
        }
        bool read (const juce::String& path, const juce::String& name, juce::String& value, juce::uint32& type) override
        {
            auto k = keys.find (path);
            if (k == keys.end()) return false;
            auto v = k->second.find (name);
            if (v == k->second.end()) return false;
            value = v->second.first; type = v->second.second;
            return true;
        }
        bool write (const juce::String& path, const juce::String& name, const juce::String& value, juce::uint32 type) override
        {
            keys[path][name] = { value, type };
            // Elternschluessel existieren implizit
            return true;
        }
    };

    // ---- echte Registry (HKCU, nur Windows - sonst liefert Platform nichts)
    struct RegistryStore : Store
    {
        juce::StringArray subKeys (const juce::String& path) override { return Platform::regSubKeys (path); }
        bool read (const juce::String& path, const juce::String& name, juce::String& value, juce::uint32& type) override { return Platform::regRead (path, name, value, type); }
        bool write (const juce::String& path, const juce::String& name, const juce::String& value, juce::uint32 type) override { return Platform::regWrite (path, name, value, type); }
    };

    // ---- Mac: FL fuehrt dieselbe Registry als XML-Datei (~/Library/Preferences/Image-Line/reg.xml)
    //      <XMLReg><Key Name="Key1"><Key Name="HKEY_CURRENT_USER"><Key Name="Software"> ... <Value Name=".." Type="2">..</Value>
    struct XmlStore : Store
    {
        std::unique_ptr<juce::XmlElement> root;
        bool dirty = false;
        explicit XmlStore (std::unique_ptr<juce::XmlElement> r) : root (std::move (r)) {}
        bool slashNests() const override { return true; }
        juce::XmlElement* find (const juce::String& path, bool create)
        {
            if (root == nullptr) return nullptr;
            auto parts = juce::StringArray::fromTokens ("Key1\\HKEY_CURRENT_USER\\" + path, "\\", {});
            parts.removeEmptyStrings();
            auto* e = root.get();
            for (auto& part : parts)
            {
                juce::XmlElement* next = nullptr;
                for (auto* c : e->getChildWithTagNameIterator ("Key")) if (c->getStringAttribute ("Name") == part) { next = c; break; }
                if (next == nullptr)
                {
                    if (! create) return nullptr;
                    next = e->createNewChildElement ("Key");
                    next->setAttribute ("Name", part);
                }
                e = next;
            }
            return e;
        }
        juce::StringArray subKeys (const juce::String& path) override
        {
            juce::StringArray r;
            if (auto* e = find (path, false)) for (auto* c : e->getChildWithTagNameIterator ("Key")) r.add (c->getStringAttribute ("Name"));
            return r;
        }
        bool read (const juce::String& path, const juce::String& name, juce::String& value, juce::uint32& type) override
        {
            auto* e = find (path, false);
            if (e == nullptr) return false;
            for (auto* v : e->getChildWithTagNameIterator ("Value"))
                if (v->getStringAttribute ("Name") == name) { value = v->getAllSubText(); type = (juce::uint32) v->getIntAttribute ("Type", 2); return true; }
            return false;
        }
        bool write (const juce::String& path, const juce::String& name, const juce::String& value, juce::uint32 type) override
        {
            auto* e = find (path, true);
            if (e == nullptr) return false;
            juce::XmlElement* target = nullptr;
            for (auto* v : e->getChildWithTagNameIterator ("Value")) if (v->getStringAttribute ("Name") == name) { target = v; break; }
            if (target == nullptr) { target = e->createNewChildElement ("Value"); target->setAttribute ("Name", name); }
            if (type == typeString || type == typeDword) type = 2;           // in reg.xml stehen diese Werte als Typ 2
            target->setAttribute ("Type", (int) type);
            target->deleteAllTextElements();
            target->addTextElement (value);
            dirty = true;
            return true;
        }
    };
    inline juce::File macRegFile()
    {
        return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Preferences/Image-Line/reg.xml");
    }
    // reg.xml anpassen (mit Sicherung reg.xml.fltool-backup beim ersten Mal); Rueckgabe wie apply()
    inline Result applyToXmlFile (const juce::File& f, const juce::String& scriptFolder, const juce::StringArray& ins, const juce::StringArray& outs)
    {
        Result r;
        auto xml = juce::XmlDocument::parse (f);
        if (xml == nullptr || ! xml->hasTagName ("XMLReg")) { r.log.add ("reg.xml nicht lesbar"); return r; }
        XmlStore store (std::move (xml));
        r = apply (store, scriptFolder, ins, outs);
        if (store.dirty)
        {
            auto backup = f.getSiblingFile (f.getFileName() + ".fltool-backup");
            if (! backup.exists()) f.copyFileTo (backup);
            juce::XmlElement::TextFormat fmt;
            fmt.customEncoding = "utf-8";
            if (! store.root->writeTo (f, fmt)) r.log.add ("reg.xml konnte nicht geschrieben werden");
        }
        return r;
    }

    // ---- Probelauf: liest echt, schreibt nur in eine Kopie (fuer die Diagnose: "muss noch etwas gesetzt werden?")
    struct DryRunStore : Store
    {
        Store& base;
        MemoryStore overlay;
        explicit DryRunStore (Store& b) : base (b) {}
        juce::StringArray subKeys (const juce::String& path) override
        {
            auto r = base.subKeys (path);
            for (auto& k : overlay.subKeys (path)) r.addIfNotAlreadyThere (k);
            return r;
        }
        bool read (const juce::String& path, const juce::String& name, juce::String& value, juce::uint32& type) override
        {
            return overlay.read (path, name, value, type) || base.read (path, name, value, type);
        }
        bool write (const juce::String& path, const juce::String& name, const juce::String& value, juce::uint32 type) override
        {
            return overlay.write (path, name, value, type);
        }
        bool slashNests() const override { return base.slashNests(); }
    };

    // ---- FLs Benutzerdaten-Ordner ("User data folder" in FL: Options > File settings), dort sucht FL
    //      die Controller-Skripte (FL Studio/Settings/Hardware). FL speichert ihn unter
    //      HKCU\Software\Image-Line\Shared\Paths\"Shared data" (Mac: dieselbe Stelle in reg.xml).
    //      Ist "Dokumente" z. B. per OneDrive umgeleitet oder hat der Nutzer einen eigenen Ordner gewaehlt,
    //      liegt er NICHT unter Dokumente\Image-Line - dann fand FL das Skript bisher nicht.
    inline juce::String expandEnv (juce::String v)
    {
        for (int guard = 0; guard < 8; ++guard)
        {
            int a = v.indexOfChar ('%');
            int b = a >= 0 ? v.indexOfChar (a + 1, '%') : -1;
            if (a < 0 || b < 0) break;
            auto name = v.substring (a + 1, b);
            v = v.substring (0, a) + juce::SystemStats::getEnvironmentVariable (name, {}) + v.substring (b + 1);
        }
        return v;
    }
    inline juce::File userDataFolderFrom (Store& s)
    {
        juce::String v; juce::uint32 t = 0;
        if (! s.read (base() + "\\Shared\\Paths", "Shared data", v, t)) return {};
        v = expandEnv (v.trim().unquoted().trim());
        if (v.isEmpty() || ! juce::File::isAbsolutePath (v)) return {};
        juce::File f (v);
        return f.isDirectory() ? f : juce::File();
    }
    inline juce::File documentsUserDataFolder()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Image-Line");
    }
    inline juce::File& userDataOverrideForTests() { static juce::File f; return f; }
    inline juce::File flUserDataFolder()
    {
        if (userDataOverrideForTests() != juce::File()) return userDataOverrideForTests();
       #if JUCE_WINDOWS
        RegistryStore store;
        if (auto f = userDataFolderFrom (store); f != juce::File()) return f;
       #elif JUCE_MAC
        static juce::File cached; static juce::Time cachedFor;
        auto reg = macRegFile();
        if (reg.existsAsFile())
        {
            if (reg.getLastModificationTime() != cachedFor)
            {
                cachedFor = reg.getLastModificationTime();
                XmlStore store (juce::XmlDocument::parse (reg));
                cached = userDataFolderFrom (store);
            }
            if (cached != juce::File()) return cached;
        }
       #endif
        return documentsUserDataFolder();
    }

    // Alle nanos, die in FL mit unserem Skript eingetragen sind. Jede FL-Version fuehrt ihre eigene Liste: Dieselbe nano
    // kann in der einen Port 145 und in der anderen Port 1 haben. Das ist EIN Geraet, nicht zwei.
    struct Nanos
    {
        std::vector<int> ports;                         // alle Ports aus allen FL-Versionen
        std::vector<std::vector<int>> devices;          // je Geraet seine Ports
        std::map<int, std::vector<int>> twins;          // Port -> Ports derselben nano in anderen FL-Versionen
    };
    inline Nanos findNanos (Store& s, const juce::String& scriptFolder)
    {
        struct Version { std::map<juce::String, int> nanos; std::set<int> others; };
        std::vector<Version> versions; std::set<int> all; bool single = true;
        for (auto& ver : s.subKeys (base()))
        {
            if (! ver.startsWith ("FL Studio")) continue;
            Version now;
            const auto inPath = base() + "\\" + ver + "\\Devices\\MIDI input";
            for (auto& d : devices (s, inPath))
            {
                const auto path = inPath + "\\" + d.key;
                auto get = [&] (const char* n) { juce::String v; juce::uint32 t = 0; return s.read (path, n, v, t) ? v : juce::String(); };
                const int port = get ("Port").getIntValue();
                if (get ("Enabled").getIntValue() == 0 || port < 0 || port > 255) continue;
                if (! isNano (d.name) || get ("Type").getIntValue() != -3 || get ("ScriptFolder") != scriptFolder) now.others.insert (port);
                else if (all.count (port) > 0 || all.size() < 16) { now.nanos[d.name] = port; all.insert (port); }
            }
            single = single && now.nanos.size() <= 1;
            versions.push_back (now);
        }
        Nanos r; r.ports.assign (all.begin(), all.end());

        // Geraete: gleicher Name = gleiche nano. Hat jede Version nur eine, ist es immer dieselbe (auch mit anderem Treibernamen)
        std::map<juce::String, std::set<int>> byName; std::map<int, std::set<juce::String>> namesOf;
        for (auto& v : versions) for (auto& [name, port] : v.nanos) { byName[single ? juce::String() : name].insert (port); namesOf[port].insert (single ? juce::String() : name); }
        std::set<int> done;
        for (auto& [name, ports] : byName)
        {
            std::vector<int> own;
            for (int p : ports) if (done.insert (p).second) own.push_back (p);
            if (! own.empty()) r.devices.push_back (own);
        }
        std::sort (r.devices.begin(), r.devices.end());

        // Ersatz-Ports nur, wenn eindeutig: nie der Port einer anderen nano oder eines anderen Controllers derselben Version
        for (auto& [own, names] : namesOf)
        {
            if (names.size() != 1) continue;
            std::vector<int> twins;
            for (int p : byName[*names.begin()])
            {
                bool ok = p != own && namesOf[p].size() == 1;
                for (auto& v : versions)
                {
                    bool here = false; for (auto& [n, port] : v.nanos) here = here || port == own;
                    ok = ok && ! (here && v.others.count (p) > 0);
                }
                if (ok && twins.size() < 7) twins.push_back (p);
            }
            if (! twins.empty()) r.twins[own] = twins;
        }
        return r;
    }
    inline std::vector<int> nanoPorts (Store& s, const juce::String& scriptFolder) { return findNanos (s, scriptFolder).ports; }

    inline Nanos nanosNow (const juce::String& scriptFolder)
    {
       #if JUCE_WINDOWS
        RegistryStore store;
        return findNanos (store, scriptFolder);
       #elif JUCE_MAC
        static Nanos cached; static juce::Time cachedFor;      // reg.xml nur neu lesen, wenn sie sich geaendert hat
        auto reg = macRegFile();
        if (! reg.existsAsFile()) return {};
        if (reg.getLastModificationTime() != cachedFor)
        {
            cachedFor = reg.getLastModificationTime();
            XmlStore store (juce::XmlDocument::parse (reg));
            cached = findNanos (store, scriptFolder);
        }
        return cached;
       #else
        juce::ignoreUnused (scriptFolder);
        return {};
       #endif
    }

    // Diagnose: Zustand von FLs MIDI-Einstellungen fuer die nano, ohne etwas zu aendern
    inline Result inspectNow (const juce::String& scriptFolder)
    {
        Result r;
        juce::StringArray ins, outs;
        for (auto& d : juce::MidiInput::getAvailableDevices()) ins.add (d.name);
        for (auto& d : juce::MidiOutput::getAvailableDevices()) outs.add (d.name);
       #if JUCE_WINDOWS
        RegistryStore store; DryRunStore dry (store);
        r = apply (dry, scriptFolder, ins, outs);
       #elif JUCE_MAC
        if (macRegFile().existsAsFile())
        {
            XmlStore store (juce::XmlDocument::parse (macRegFile())); DryRunStore dry (store);
            r = apply (dry, scriptFolder, ins, outs);
        }
       #else
        juce::ignoreUnused (scriptFolder);
       #endif
        return r;
    }

    // Im FL Tool: nur wenn FL nicht laeuft
    inline Result applyNow (const juce::String& scriptFolder)
    {
        Result r;
       #if JUCE_WINDOWS || JUCE_MAC
        if (Platform::findFL().running) { r.log.add ("FL laeuft - nichts geaendert"); return r; }
        juce::StringArray ins, outs;
        for (auto& d : juce::MidiInput::getAvailableDevices()) ins.add (d.name);
        for (auto& d : juce::MidiOutput::getAvailableDevices()) outs.add (d.name);
       #endif
       #if JUCE_WINDOWS
        RegistryStore store;
        r = apply (store, scriptFolder, ins, outs);
       #elif JUCE_MAC
        if (macRegFile().existsAsFile()) r = applyToXmlFile (macRegFile(), scriptFolder, ins, outs);
       #else
        juce::ignoreUnused (scriptFolder);
       #endif
        return r;
    }
}

