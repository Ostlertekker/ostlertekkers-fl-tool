#pragma once
#include <JuceHeader.h>
#include <array>
#include "NanoStudio.h"
#include "Text.h"

// LED-Sequencer fuer den nanoKONTROL2: 16 Schritte, pro Schritt beliebig viele der 30 LEDs.
// In FL laeuft er an der echten Song-Position (CHASE = "SEQ"), ohne FL mit der eigenen Uhr des Tools.
// DIESELBE Rechnung steckt im FL-Skript (seq_mask) - tests/data/seq_masks.json prueft beide.
namespace Nano::Seq
{
    constexpr int kSteps = 16;
    using Mask = Studio::Mask;

    struct Pattern
    {
        std::array<Mask, kSteps> steps {};
        double rate = 0.25;        // Schlaege pro Schritt (0.25 = Sechzehntel -> 16 Schritte = 1 Takt)
        int length = 16;           // 1..16
        bool loop = true;          // aus: nur einmal durchlaufen

        bool operator== (const Pattern& o) const { return steps == o.steps && rate == o.rate && length == o.length && loop == o.loop; }
        void clamp()
        {
            rate = juce::jlimit (0.0625, 8.0, rate);
            length = juce::jlimit (1, kSteps, length);
            for (auto& s : steps) s &= Studio::allMask();
        }
        juce::String stepsText() const
        {
            juce::StringArray a; for (auto s : steps) a.add (Studio::maskToString (s));
            return a.joinIntoString ("/");
        }
        bool setStepsText (const juce::String& t)
        {
            auto parts = juce::StringArray::fromTokens (t, "/", "");
            if (parts.size() != kSteps) return false;
            std::array<Mask, kSteps> out {};
            for (int i = 0; i < kSteps; ++i) if (! Studio::maskFromString (parts[i], out[(size_t) i])) return false;
            steps = out; return true;
        }
        bool empty() const { for (auto s : steps) if (s != 0) return false; return true; }
    };

    // Welcher Schritt laeuft bei pos (Schlaege)? -1 = keiner (ohne Schleife nach dem ersten Durchlauf)
    inline int stepAt (const Pattern& p, double pos)
    {
        double rate = juce::jlimit (0.0625, 8.0, p.rate);
        int len = juce::jlimit (1, kSteps, p.length);
        long long s = (long long) std::floor (pos / rate + 1e-9);
        if (! p.loop && (s < 0 || s >= len)) return -1;
        return (int) Studio::posMod (s, len);
    }
    inline Mask mask (const Pattern& p, double pos)
    {
        int s = stepAt (p, pos);
        return s < 0 ? 0 : p.steps[(size_t) s] & Studio::allMask();
    }

    // ---------------------------------------------------------------- Werkzeuge
    inline void shift (Pattern& p, int by)
    {
        int len = juce::jlimit (1, kSteps, p.length);
        std::array<Mask, kSteps> out = p.steps;
        for (int i = 0; i < len; ++i) out[(size_t) Studio::posMod (i + by, len)] = p.steps[(size_t) i];
        p.steps = out;
    }
    inline void randomise (Pattern& p, juce::Random& rnd, Mask allowed = Studio::allMask())
    {
        for (int i = 0; i < kSteps; ++i)
        {
            Mask m = 0;
            for (int k = 0; k < Studio::kLeds; ++k) if (Studio::has (allowed, k) && rnd.nextInt (100) < 18) m |= 1u << k;
            p.steps[(size_t) i] = m;
        }
    }

    // ---------------------------------------------------------------- Pattern-Bibliothek (JSON)
    static const char* formatName = "OstlerTekkers Nano Pattern";
    constexpr int formatVersion = 1;

    inline juce::File folder()
    {
        auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        base = base.getChildFile ("Application Support");
       #endif
        return base.getChildFile ("OstlerTekkers FL Tool").getChildFile ("Nano Patterns");
    }

    inline juce::String toJson (const juce::String& name, const Pattern& p)
    {
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty ("format", formatName);
        o->setProperty ("version", formatVersion);
        o->setProperty ("name", name.trim().substring (0, 60));
        juce::Array<juce::var> st; for (auto s : p.steps) st.add (Studio::maskToString (s));
        o->setProperty ("steps", st);
        o->setProperty ("rate", p.rate);
        o->setProperty ("length", p.length);
        o->setProperty ("loop", p.loop);
        return juce::JSON::toString (juce::var (o.release()));
    }

    struct Parsed { bool ok = false; juce::String name, error; Pattern pattern; };
    inline Parsed parse (const juce::String& json)
    {
        Parsed r;
        auto v = juce::JSON::parse (json);
        auto* o = v.getDynamicObject();
        if (o == nullptr) { r.error = de ("Keine gültige JSON-Datei."); return r; }
        if (o->getProperty ("format").toString() != formatName) { r.error = de ("Das ist kein Sequencer-Pattern."); return r; }
        int ver = (int) o->getProperty ("version");
        if (ver < 1 || ver > formatVersion) { r.error = de ("Unbekannte Version – bitte das FL Tool updaten."); return r; }
        auto* st = o->getProperty ("steps").getArray();
        if (st == nullptr || st->size() != kSteps) { r.error = de ("Es werden genau 16 Schritte erwartet."); return r; }
        for (int i = 0; i < kSteps; ++i)
            if (! (*st)[i].isString() || ! Studio::maskFromString ((*st)[i].toString(), r.pattern.steps[(size_t) i]))
            { r.error = de ("Schritt ") + juce::String (i + 1) + de (": 30 Zeichen 0/1 erwartet."); return r; }
        auto rate = o->getProperty ("rate"), len = o->getProperty ("length"), loop = o->getProperty ("loop");
        if (! (rate.isDouble() || rate.isInt()) || ! (len.isInt() || len.isDouble()) || ! loop.isBool()) { r.error = de ("Tempo, Länge oder Schleife fehlen."); return r; }
        r.pattern.rate = (double) rate; r.pattern.length = (int) len; r.pattern.loop = (bool) loop;
        r.pattern.clamp();
        r.name = o->getProperty ("name").toString().trim().substring (0, 60);
        if (r.name.isEmpty()) r.name = "Pattern";
        r.ok = true;
        return r;
    }

    struct Entry { juce::File file; juce::String name; };
    inline std::vector<Entry> list (const juce::File& dir = folder())
    {
        std::vector<Entry> out;
        for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.json"))
        {
            auto p = parse (f.loadFileAsString());
            if (p.ok) out.push_back ({ f, p.name });
        }
        std::sort (out.begin(), out.end(), [] (const Entry& a, const Entry& b) { return a.name.compareNatural (b.name) < 0; });
        return out;
    }
    inline juce::File save (const juce::String& name, const Pattern& p, const juce::File& dir = folder())
    {
        dir.createDirectory();
        auto base = juce::File::createLegalFileName (name.trim()).trim();
        if (base.isEmpty()) base = "Pattern";
        auto f = dir.getChildFile (base + ".json");
        for (int i = 2; f.exists(); ++i) f = dir.getChildFile (base + " " + juce::String (i) + ".json");
        return f.replaceWithText (toJson (name.isNotEmpty() ? name : "Pattern", p)) ? f : juce::File();
    }
    inline juce::Result importFrom (const juce::File& src, juce::File& imported, const juce::File& dir = folder())
    {
        if (src.getSize() > 256 * 1024) return juce::Result::fail (de ("Datei ist zu groß für ein Pattern."));
        auto p = parse (src.loadFileAsString());
        if (! p.ok) return juce::Result::fail (p.error);
        imported = save (p.name, p.pattern, dir);
        return imported.existsAsFile() ? juce::Result::ok() : juce::Result::fail (de ("Pattern kann nicht gespeichert werden."));
    }
}
