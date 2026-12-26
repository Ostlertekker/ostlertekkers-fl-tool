#pragma once
#include <JuceHeader.h>
#include "NanoConfig.h"
#include "Text.h"

// Presets der NanoKonfig: komplette nano-Einstellung (Licht, Funktionen, Lichtshows, Lichtstudio) als JSON.
// Speicherort: Windows %APPDATA%\OstlerTekkers FL Tool\Nano Presets,
//              macOS  ~/Library/Application Support/OstlerTekkers FL Tool/Nano Presets
namespace Nano::Presets
{
    static const char* formatName = "OstlerTekkers NanoKonfig Preset";
    constexpr int formatVersion = 1;

    inline juce::File folder()
    {
        auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        base = base.getChildFile ("Application Support");
       #endif
        return base.getChildFile ("OstlerTekkers FL Tool").getChildFile ("Nano Presets");
    }

    struct Entry { juce::File file; juce::String name; juce::Time modified; };

    // ---------------------------------------------------------------- Pruefung
    inline juce::StringArray knownKeys()
    {
        juce::StringArray k;
        for (auto& l : Settings().lines()) k.add (l.upToFirstOccurrenceOf ("=", false, false));
        return k;
    }

    inline bool validMode (const juce::String& v)
    {
        auto code = v.upToFirstOccurrenceOf (":", false, false).toUpperCase();
        bool ok = false; for (auto& m : modes) ok = ok || code == m.code;
        if (! ok) return false;
        if (! v.containsChar (':')) return true;
        auto d = v.fromFirstOccurrenceOf (":", false, false);
        for (auto* x : divisions) if (d == x) return true;
        return false;
    }
    inline bool validFunction (const juce::String& v)
    {
        auto u = v.toUpperCase();
        for (auto* f : { "LINK", "NONE", "PLAY", "STOP", "REC", "LOOPMODE", "METRO", "PAT+", "PAT-", "TOSTART", "UNDO" })
            if (u == f) return true;
        auto code = u.upToFirstOccurrenceOf (":", false, false), num = u.fromFirstOccurrenceOf (":", false, false);
        if (! u.containsChar (':') || ! num.containsOnly ("0123456789") || num.isEmpty()) return false;
        int n = num.getIntValue();
        if (code == "CHMUTE" || code == "CHSOLO") return n >= 1 && n <= 999;
        if (code == "MXMUTE" || code == "MXSOLO") return n >= 0 && n <= 125;
        return false;
    }

    // Wert eines Schluessels pruefen; leer = in Ordnung, sonst Fehlertext
    inline juce::String checkValue (const juce::String& key, const juce::String& v)
    {
        auto list8 = [&] (auto valid) -> juce::String
        {
            auto parts = juce::StringArray::fromTokens (v, ",", "");
            if (parts.size() != 8) return key + ": 8 Werte erwartet";
            for (auto& p : parts) if (! valid (p.trim())) return key + ": unbekannter Wert \"" + p + "\"";
            return {};
        };
        if (key == "SOLO" || key == "MUTE" || key == "REC") return list8 (validMode);
        if (key == "FN_SOLO" || key == "FN_MUTE" || key == "FN_REC") return list8 (validFunction);
        if (key == "FN_FADER" || key == "FN_KNOB") return list8 ([] (const juce::String& x) { return Settings::validCcFunction (x.toUpperCase()); });
        if (key.startsWith ("FN_")) return validFunction (v) ? juce::String() : key + ": unbekannte Funktion \"" + v + "\"";
        if (juce::StringArray { "CYCLE", "REW", "FF", "STOP", "PLAY", "RECORD" }.contains (key)) return validMode (v) ? juce::String() : key + ": unbekannter Licht-Modus";
        if (juce::StringArray { "SAMPLE_SHOW", "STOPPED_LIT", "INTRO", "OUTRO", "CHASE_WHEN_STOPPED", "CHASE_WHEN_PLAYING", "SMOOTH", "AUTO_SETUP",
                                "PATTERN_MODE", "AUTO_CHANNELS", "SEQ_LOOP", "FX_SWAP" }.contains (key))
            return v == "true" || v == "false" ? juce::String() : key + ": true oder false erwartet";
        if (juce::StringArray { "LED_EARLY_MS", "FADE_BEATS", "GAMING_BEATS", "EYE_SECONDS", "CHASE_BEATS", "INTRO_SECONDS",
                                "OUTRO_SECONDS", "STUDIO_RATE", "SEQ_RATE", "SEQ_LEN", "AUDIO_TRACK", "AUDIO_GAIN", "FX_SPEED" }.contains (key))
            return v.trim().containsOnly ("0123456789.-") && v.isNotEmpty() ? juce::String() : key + ": Zahl erwartet";
        if (key == "CHASE") return juce::StringArray { "GAMING", "TEXT", "BWK", "LICHT", "STUDIO", "SEQ", "AUDIO", "" }.contains (v.toUpperCase()) || Fx::isCode (v) ? juce::String() : "CHASE: unbekanntes Lauflicht";
        if (key == "AUDIO_MODE") return Audio::modes().contains (v.toUpperCase()) ? juce::String() : "AUDIO_MODE: unbekannt";
        if (key == "AUDIO_INPUT") return v.length() <= 80 ? juce::String() : "AUDIO_INPUT: zu lang";
        if (key == "INTRO_MODE") return Settings::introModes().contains (v.toUpperCase()) ? juce::String() : "INTRO_MODE: unbekannt";
        if (key == "OUTRO_MODE") return Settings::outroModes().contains (v.toUpperCase()) ? juce::String() : "OUTRO_MODE: unbekannt";
        if (key == "STUDIO_FX") { for (auto& e : Studio::effects()) if (v.toUpperCase() == e.code) return {}; return "STUDIO_FX: unbekannter Effekt"; }
        if (key == "STUDIO_DIR") { for (auto& d : Studio::directions()) if (v.toUpperCase() == d.code) return {}; return "STUDIO_DIR: unbekannte Richtung"; }
        if (key == "STUDIO_LEDS") { Studio::Mask m; return Studio::maskFromString (v, m) ? juce::String() : "STUDIO_LEDS: 30 Zeichen 0/1 erwartet"; }
        if (key == "STUDIO_FRAMES") { Studio::Scene sc; return sc.setFramesText (v) ? juce::String() : "STUDIO_FRAMES: ungueltige Bilder"; }
        if (key == "SEQ_STEPS") { Seq::Pattern pt; return pt.setStepsText (v) ? juce::String() : "SEQ_STEPS: 16 Schritte mit je 30 Zeichen 0/1 erwartet"; }
        if (key == "TEXT" || key == "INTRO_TEXT") return v.length() <= 40 ? juce::String() : key + ": hoechstens 40 Zeichen";
        return {};
    }

    struct Parsed { bool ok = false; juce::String name; Settings settings; juce::StringArray errors, warnings; };

    inline Parsed parse (const juce::String& json)
    {
        Parsed p;
        auto v = juce::JSON::parse (json);
        auto* o = v.getDynamicObject();
        if (o == nullptr) { p.errors.add (de ("Keine gültige JSON-Datei.")); return p; }
        if (o->getProperty ("format").toString() != formatName) { p.errors.add (de ("Das ist kein NanoKonfig-Preset.")); return p; }
        int ver = (int) o->getProperty ("version");
        if (ver < 1) { p.errors.add (de ("Version fehlt.")); return p; }
        if (ver > formatVersion) { p.errors.add (de ("Das Preset stammt aus einer neueren Version des FL Tools – bitte erst updaten.")); return p; }
        p.name = o->getProperty ("name").toString().trim().substring (0, 60);
        if (p.name.isEmpty()) p.name = "Preset";
        auto* st = o->getProperty ("settings").getDynamicObject();
        if (st == nullptr || st->getProperties().isEmpty()) { p.errors.add (de ("Das Preset enthält keine Einstellungen.")); return p; }
        auto known = knownKeys();
        juce::StringArray lines;
        for (auto& prop : st->getProperties())
        {
            auto key = prop.name.toString().toUpperCase();
            if (! known.contains (key)) { p.warnings.add (key + de (": unbekannt, übersprungen")); continue; }
            if (! prop.value.isString()) { p.errors.add (key + ": Text erwartet"); continue; }
            auto val = prop.value.toString().trim();
            auto problem = checkValue (key, val);
            if (problem.isNotEmpty()) { p.errors.add (problem); continue; }
            lines.add (key + "=" + val);
        }
        if (! p.errors.isEmpty()) return p;
        p.settings.loadLines (lines);         // Standard + Preset, Bereiche werden begrenzt
        p.ok = true;
        return p;
    }

    inline juce::String toJson (const juce::String& name, const Settings& s, const juce::String& toolVersion)
    {
        auto st = std::make_unique<juce::DynamicObject>();
        for (auto& l : s.lines())
        {
            auto key = l.upToFirstOccurrenceOf ("=", false, false);
            if (key == "PREVIEW") continue;
            st->setProperty (key, l.fromFirstOccurrenceOf ("=", false, false));
        }
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty ("format", formatName);
        o->setProperty ("version", formatVersion);
        o->setProperty ("name", name.trim().substring (0, 60));
        o->setProperty ("created", juce::Time::getCurrentTime().toISO8601 (true));
        o->setProperty ("tool", toolVersion);
        o->setProperty ("settings", juce::var (st.release()));
        return juce::JSON::toString (juce::var (o.release()));
    }

    // ---------------------------------------------------------------- Dateien
    inline juce::File uniqueFile (const juce::File& dir, const juce::String& name)
    {
        auto base = juce::File::createLegalFileName (name.trim()).trim();
        if (base.isEmpty()) base = "Preset";
        auto f = dir.getChildFile (base + ".json");
        for (int i = 2; f.exists(); ++i) f = dir.getChildFile (base + " " + juce::String (i) + ".json");
        return f;
    }

    inline std::vector<Entry> list (const juce::File& dir = folder())
    {
        std::vector<Entry> out;
        for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.json"))
        {
            auto p = parse (f.loadFileAsString());
            out.push_back ({ f, p.ok ? p.name : f.getFileNameWithoutExtension() + de (" (beschädigt)"), f.getLastModificationTime() });
        }
        std::sort (out.begin(), out.end(), [] (const Entry& a, const Entry& b) { return a.name.compareNatural (b.name) < 0; });
        return out;
    }

    inline juce::File save (const juce::String& name, const Settings& s, const juce::String& toolVersion, const juce::File& dir = folder())
    {
        dir.createDirectory();
        auto f = uniqueFile (dir, name);
        return f.replaceWithText (toJson (name, s, toolVersion)) ? f : juce::File();
    }

    inline bool overwrite (const juce::File& f, const juce::String& name, const Settings& s, const juce::String& toolVersion)
    {
        return f.replaceWithText (toJson (name, s, toolVersion));
    }

    inline juce::Result rename (juce::File& f, const juce::String& newName, const juce::String& toolVersion)
    {
        auto p = parse (f.loadFileAsString());
        if (! p.ok) return juce::Result::fail (p.errors.joinIntoString ("\n"));
        if (newName.trim().isEmpty()) return juce::Result::fail (de ("Name darf nicht leer sein."));
        auto target = f.getFileNameWithoutExtension() == juce::File::createLegalFileName (newName.trim()) ? f : uniqueFile (f.getParentDirectory(), newName);
        if (! target.replaceWithText (toJson (newName, p.settings, toolVersion))) return juce::Result::fail (de ("Datei kann nicht geschrieben werden."));
        if (target != f) f.deleteFile();
        f = target;
        return juce::Result::ok();
    }

    inline juce::File duplicate (const juce::File& f, const juce::String& toolVersion)
    {
        auto p = parse (f.loadFileAsString());
        if (! p.ok) return {};
        return save (p.name + " Kopie", p.settings, toolVersion, f.getParentDirectory());
    }

    // Loeschen = in den Papierkorb (falls moeglich), damit nichts endgueltig verloren geht
    inline bool remove (const juce::File& f) { return f.moveToTrash() || f.deleteFile(); }

    inline juce::Result exportTo (const juce::File& f, const juce::File& dest)
    {
        auto p = parse (f.loadFileAsString());
        if (! p.ok) return juce::Result::fail (p.errors.joinIntoString ("\n"));
        return f.copyFileTo (dest) ? juce::Result::ok() : juce::Result::fail (de ("Export fehlgeschlagen."));
    }

    // Import: pruefen, dann als neues Preset ablegen (bestehende werden nie ueberschrieben)
    inline juce::Result importFrom (const juce::File& src, const juce::String& toolVersion, juce::File& imported, juce::StringArray& warnings,
                                    const juce::File& dir = folder())
    {
        if (src.getSize() > 512 * 1024) return juce::Result::fail (de ("Datei ist zu groß für ein Preset."));
        auto p = parse (src.loadFileAsString());
        warnings = p.warnings;
        if (! p.ok) return juce::Result::fail (p.errors.joinIntoString ("\n"));
        imported = save (p.name, p.settings, toolVersion, dir);
        return imported.existsAsFile() ? juce::Result::ok() : juce::Result::fail (de ("Preset kann nicht gespeichert werden."));
    }
}
