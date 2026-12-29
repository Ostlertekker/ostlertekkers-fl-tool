#pragma once
#include <JuceHeader.h>
#include <map>
#include <vector>

// Samples auf den Tasten der nano: was das Skript in FL erkannt hat ("<Port>.links") und was der Nutzer von
// Hand festlegt. Eigene Zuweisungen gelten je nano (= Port in FL) und merken sich den NAMEN des Kanals. So bleiben
// sie beim Umsortieren richtig, und in einem anderen Projekt ohne diesen Kanal gilt wieder die Erkennung.
namespace Nano::Samples
{
    struct Entry { juce::String name; int index = -1; bool operator== (const Entry& o) const { return name == o.name && index == o.index; } };
    using Map = std::map<juce::String, std::vector<Entry>>;                 // "S1" -> Zuweisungen (leerer Name = absichtlich keins)

    struct Store
    {
        std::map<int, Map> maps;                                            // je Port
        std::map<int, juce::String> shows;                                  // eigene Lichtshow je Port ("" fehlt = wie alle)
    };
    inline Store& store() { static Store s; return s; }

    inline const juce::StringArray& ledIds()                                // Reihenfolge = 30 LEDs des Skripts
    {
        static const juce::StringArray ids = []
        {
            juce::StringArray a;
            for (auto* row : { "S", "M", "R" }) for (int i = 1; i <= 8; ++i) a.add (row + juce::String (i));
            a.addArray ({ "CYCLE", "REW", "FF", "STOP", "PLAY", "RECORD" });
            return a;
        }();
        return ids;
    }

    inline juce::String hex (const juce::String& s) { return juce::String::toHexString (s.toRawUTF8(), (int) s.getNumBytesAsUTF8(), 0); }
    inline juce::String unhex (const juce::String& h)
    {
        juce::MemoryBlock b; b.loadFromHexString (h);
        return juce::String::fromUTF8 (static_cast<const char*> (b.getData()), (int) b.getSize());
    }

    // Zeilen fuer die Einstellungsdatei des Skripts (und zum Speichern): MAP1=S1:<hex>@4;M2:@-1   SHOW2=TEXT
    inline juce::StringArray lines (const Store& s)
    {
        juce::StringArray out;
        for (auto& [port, map] : s.maps)
        {
            juce::StringArray parts;
            for (auto& [id, entries] : map)
            {
                juce::StringArray e;
                for (auto& x : entries) e.add (hex (x.name) + "@" + juce::String (x.index));
                if (! e.isEmpty()) parts.add (id + ":" + e.joinIntoString (","));
            }
            if (! parts.isEmpty()) out.add ("MAP" + juce::String (port) + "=" + parts.joinIntoString (";"));
        }
        for (auto& [port, show] : s.shows) if (show.isNotEmpty()) out.add ("SHOW" + juce::String (port) + "=" + show);
        return out;
    }
    inline Store parse (const juce::StringArray& stored)
    {
        Store s;
        for (auto& l : stored)
        {
            auto key = l.upToFirstOccurrenceOf ("=", false, false).trim(), v = l.fromFirstOccurrenceOf ("=", false, false).trim();
            if (key.startsWith ("SHOW") && key.substring (4).containsOnly ("0123456789") && v.isNotEmpty()) s.shows[key.substring (4).getIntValue()] = v;
            if (! key.startsWith ("MAP") || ! key.substring (3).containsOnly ("0123456789")) continue;
            for (auto& part : juce::StringArray::fromTokens (v, ";", ""))
            {
                auto id = part.upToFirstOccurrenceOf (":", false, false);
                if (! ledIds().contains (id)) continue;
                for (auto& item : juce::StringArray::fromTokens (part.fromFirstOccurrenceOf (":", false, false), ",", ""))
                    if (item.contains ("@")) s.maps[key.substring (3).getIntValue()][id].push_back ({ unhex (item.upToFirstOccurrenceOf ("@", false, false)), item.fromLastOccurrenceOf ("@", false, false).getIntValue() });
            }
        }
        return s;
    }

    // Dieselbe nano hatte in einer anderen FL-Version einen anderen Port: ihre Zuweisungen vor dem Aendern hierher holen,
    // sonst wirkte dort eine alte weiter
    inline void adoptTwins (Store& s, int port, const juce::String& id, const std::map<int, std::vector<int>>& twins)
    {
        const auto own = twins.find (port); if (own == twins.end()) return;
        for (int other : own->second)
        {
            const auto from = s.maps.find (other); if (from == s.maps.end()) continue;
            for (auto& [key, entries] : from->second) s.maps[port].insert ({ key, entries });
            const auto back = twins.find (other);
            const bool both = back != twins.end() && std::find (back->second.begin(), back->second.end(), port) != back->second.end();
            if (both) s.maps.erase (other);
            else { from->second.erase (id); if (from->second.empty()) s.maps.erase (other); }
        }
    }

    // ---------- Was das Skript gemeldet hat
    struct Link { juce::String state { "N" }, kind, name, param; int number = -1; };
    struct Report
    {
        bool valid = false;
        juce::String project;
        struct Channel { int index; int type; juce::String name; };
        std::vector<Channel> channels;
        std::map<juce::String, Link> links;
        Link link (const juce::String& id) const { auto i = links.find (id); return i == links.end() ? Link() : i->second; }
        bool hasChannel (const juce::String& n) const { for (auto& c : channels) if (c.name == n) return true; return false; }
        int count (const char* states) const { int n = 0; for (auto& [id, l] : links) n += ledIds().contains (id) && juce::String (states).contains (l.state) ? 1 : 0; return n; }
    };
    inline Report parseReport (const juce::String& text)
    {
        Report r;
        auto ls = juce::StringArray::fromLines (text);
        while (! ls.isEmpty() && ls[ls.size() - 1].isEmpty()) ls.remove (ls.size() - 1);
        if (ls.size() < 2 || ls[0] != "LINKS1" || ls[ls.size() - 1] != "END") return r;
        for (auto& l : ls)
        {
            juce::StringArray t; t.addTokens (l, "\t", "");
            if (t[0] == "P") r.project = t[1];
            else if (t[0] == "C" && t.size() >= 4) r.channels.push_back ({ t[1].getIntValue(), t[2].isEmpty() ? -1 : t[2].getIntValue(), t[3] });
            else if (t[0] == "L" && t.size() >= 7) r.links[t[1]] = { t[2], t[3], t[5], t[6], t[4].isEmpty() ? -1 : t[4].getIntValue() };
        }
        r.valid = true;
        return r;
    }

    // ---------- Zuweisung aendern (nur fuer das Projekt, dessen Kanaele gerade zu sehen sind)
    enum class Choice { automatic, none, channel };
    inline void assign (Map& map, const juce::String& id, Choice c, const Report& r, int channel = -1)
    {
        std::vector<Entry> keep;
        for (auto& e : map[id]) if (e.name.isNotEmpty() && ! r.hasChannel (e.name)) keep.push_back (e);       // gehoert zu einem anderen Projekt
        if (c == Choice::channel)
            for (auto& ch : r.channels) if (ch.index == channel) keep.insert (keep.begin(), { ch.name, ch.index });
        if (c == Choice::none) keep.push_back ({ {}, -1 });
        if (keep.size() > 16) keep.resize (16);
        if (keep.empty()) map.erase (id); else map[id] = keep;
    }
}
