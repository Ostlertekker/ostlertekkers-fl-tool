#pragma once
#include <JuceHeader.h>
#include <vector>
#include <algorithm>

// Lichtstudio fuer den nanoKONTROL2: eigene Lichteffekte aus den 30 echten LEDs (S/M/R je 8 + 6 Transport).
// Die nano kennt pro LED nur an/aus - darum rechnet die Engine ausschliesslich mit an/aus (kein Dimmen,
// das flackert auf der Hardware). DIESELBE Rechnung steckt im FL-Skript (studio_mask), damit Vorschau
// im Tool und das Licht in FL gleich sind. tests/data/studio_masks.json prueft beide gegeneinander.
namespace Nano::Studio
{
    constexpr int kLeds = 30;
    constexpr int kMaxFrames = 64;

    struct FxInfo { const char* code; const char* label; };
    inline const std::vector<FxInfo>& effects()
    {
        static const std::vector<FxInfo> e = {
            { "RUN",     "Lauflicht" },            { "REVERSE", "Lauflicht rückwärts" },
            { "RANDOM",  "Zufallsblitze" },        { "ALL",     "Alle blinken" },
            { "ALT",     "Im Wechsel" },           { "CHASE",   "Schlange (Chase)" },
            { "HEART",   "Herzschlag" },           { "STROBE",  "Stroboskop" },
            { "WAVE",    "Welle" },                { "CUSTOM",  "Eigenes Muster" } };
        return e;
    }
    struct DirInfo { const char* code; const char* label; };
    inline const std::vector<DirInfo>& directions()
    {
        static const std::vector<DirInfo> d = {
            { "LR", "Links nach rechts" }, { "RL", "Rechts nach links" },
            { "PING", "Hin und her" },     { "OUT", "Von der Mitte nach außen" } };
        return d;
    }
    // Schrittlaenge in Schlaegen (Viertelnoten)
    struct RateInfo { double beats; const char* label; };
    inline const std::vector<RateInfo>& rates()
    {
        static const std::vector<RateInfo> r = {
            { 0.125, "1/32 (sehr schnell)" }, { 0.25, "1/16" }, { 0.5, "1/8" }, { 1.0, "1/4 (ein Schlag)" },
            { 2.0, "1/2" }, { 4.0, "1 Takt" } };
        return r;
    }

    // Lage einer LED im Feld des Skripts: Zeile 0-2, Spalte 0-12 (0-4 Transport, 5-12 = S/M/R-Spalten)
    inline int rowOf (int i) { static const int t[] = { 1, 2, 2, 2, 2, 2 }; return i < 24 ? i / 8 : t[i - 24]; }
    inline int colOf (int i) { static const int t[] = { 0, 0, 1, 2, 3, 4 }; return i < 24 ? 5 + i % 8 : t[i - 24]; }

    using Mask = juce::uint32;
    inline bool has (Mask m, int i) { return (m >> i) & 1u; }
    inline Mask allMask() { return (1u << kLeds) - 1u; }

    inline juce::String maskToString (Mask m) { juce::String s; for (int i = 0; i < kLeds; ++i) s << (has (m, i) ? "1" : "0"); return s; }
    inline bool maskFromString (const juce::String& s, Mask& m)
    {
        if (s.length() != kLeds) return false;
        Mask r = 0;
        for (int i = 0; i < kLeds; ++i)
        {
            auto c = s[i];
            if (c == '1') r |= 1u << i; else if (c != '0') return false;
        }
        m = r; return true;
    }

    struct Scene
    {
        juce::String fx = "RUN";
        Mask leds = allMask();
        double rate = 0.25;
        juce::String dir = "LR";
        std::vector<Mask> frames;      // nur fuer CUSTOM

        bool operator== (const Scene& o) const { return fx == o.fx && leds == o.leds && rate == o.rate && dir == o.dir && frames == o.frames; }

        void clamp()
        {
            bool ok = false; for (auto& e : effects()) ok = ok || fx == e.code;
            if (! ok) fx = "RUN";
            ok = false; for (auto& d : directions()) ok = ok || dir == d.code;
            if (! ok) dir = "LR";
            rate = juce::jlimit (0.0625, 8.0, rate);
            leds &= allMask();
            if (frames.size() > (size_t) kMaxFrames) frames.resize ((size_t) kMaxFrames);
            for (auto& f : frames) f &= allMask();
        }
        juce::String framesText() const
        {
            juce::StringArray a; for (auto f : frames) a.add (maskToString (f));
            return a.joinIntoString ("/");
        }
        bool setFramesText (const juce::String& t)
        {
            std::vector<Mask> out;
            for (auto& part : juce::StringArray::fromTokens (t, "/", ""))
            {
                if (part.isEmpty()) continue;
                Mask m; if (! maskFromString (part, m)) return false;
                out.push_back (m);
            }
            if (out.size() > (size_t) kMaxFrames) return false;
            frames = out; return true;
        }
    };

    // ---------------------------------------------------------------- Engine (identisch im FL-Skript)
    inline long long posMod (long long a, long long m) { long long r = a % m; return r < 0 ? r + m : r; }

    inline int seqIndex (long long step, int m, const juce::String& dir)
    {
        if (m <= 1) return 0;
        if (dir == "RL") return m - 1 - (int) posMod (step, m);
        if (dir == "PING") { int p = (int) posMod (step, 2 * m - 2); return p < m ? p : 2 * m - 2 - p; }
        return (int) posMod (step, m);                                  // LR und OUT
    }

    inline Mask mask (const Scene& s, double posBeats)
    {
        const double rate = juce::jlimit (0.0625, 8.0, s.rate);
        const long long step = (long long) std::floor (posBeats / rate + 1e-9);
        if (s.fx == "CUSTOM")
        {
            if (s.frames.empty()) return 0;
            auto d = s.dir == "OUT" ? juce::String ("LR") : s.dir;
            return s.frames[(size_t) seqIndex (step, (int) s.frames.size(), d)] & allMask();
        }
        std::vector<int> sel;
        for (int i = 0; i < kLeds; ++i) if (has (s.leds, i)) sel.push_back (i);
        if (sel.empty()) return 0;
        std::vector<int> cols;
        for (int i : sel) cols.push_back (colOf (i));
        std::sort (cols.begin(), cols.end()); cols.erase (std::unique (cols.begin(), cols.end()), cols.end());
        const int n = (int) cols.size();
        auto rank = [&] (int c) { return (int) (std::find (cols.begin(), cols.end(), c) - cols.begin()); };
        const int span = cols.front() + cols.back();
        auto dist2 = [&] (int c) { return std::abs (2 * c - span); };
        std::vector<int> rings;
        for (int c : cols) rings.push_back (dist2 (c));
        std::sort (rings.begin(), rings.end()); rings.erase (std::unique (rings.begin(), rings.end()), rings.end());
        const int R = (int) rings.size();
        auto ringIndex = [&] (int c) { return (int) (std::find (rings.begin(), rings.end(), dist2 (c)) - rings.begin()); };

        Mask out = 0;
        auto light = [&] (int i) { out |= 1u << i; };
        const auto& fx = s.fx;
        if (fx == "RUN" || fx == "REVERSE")
        {
            bool rev = fx == "REVERSE";
            if (s.dir == "OUT")
            {
                int r = (int) posMod (step, R);
                int ring = rings[(size_t) (rev ? R - 1 - r : r)];
                for (int i : sel) if (dist2 (colOf (i)) == ring) light (i);
            }
            else
            {
                juce::String d = s.dir;
                long long st = step;
                if (rev) { if (d == "LR") d = "RL"; else if (d == "RL") d = "LR"; else st = step + (n - 1); }
                int c = cols[(size_t) seqIndex (st, n, d)];
                for (int i : sel) if (colOf (i) == c) light (i);
            }
        }
        else if (fx == "RANDOM")
        {
            for (int i : sel) if ((((step * 73856093LL) ^ ((long long) i * 19349663LL)) & 0x7FFFFFFFLL) % 100 < 35) light (i);
        }
        else if (fx == "ALL")
        {
            if (posMod (step, 2) == 0) for (int i : sel) light (i);
        }
        else if (fx == "STROBE")
        {
            long long sub = (long long) std::floor (posBeats / (rate / 4.0) + 1e-9);
            if (posMod (sub, 2) == 0) for (int i : sel) light (i);
        }
        else if (fx == "ALT")
        {
            for (int i : sel) if (posMod (rank (colOf (i)) + step, 2) == 0) light (i);
        }
        else if (fx == "CHASE")
        {
            std::vector<int> path = sel;
            std::stable_sort (path.begin(), path.end(), [&] (int a, int b)
            {
                int ra = rank (colOf (a)), rb = rank (colOf (b));
                if (ra != rb) return ra < rb;
                return ra % 2 == 0 ? rowOf (a) < rowOf (b) : rowOf (a) > rowOf (b);
            });
            const int m = (int) path.size();
            auto d = s.dir == "OUT" ? juce::String ("LR") : s.dir;
            for (int k = 0; k < 3 && k < m; ++k) light (path[(size_t) seqIndex (step - k, m, d)]);
        }
        else if (fx == "HEART")
        {
            double period = rate * 4.0;
            double f = posBeats / period; f -= std::floor (f);
            if (f < 0.12 || (f >= 0.25 && f < 0.37)) for (int i : sel) light (i);
        }
        else if (fx == "WAVE")
        {
            static const int H[] = { 0, 1, 2, 3, 2, 1 };
            for (int i : sel)
            {
                int c = colOf (i);
                long long k = s.dir == "RL" ? step + rank (c) : s.dir == "OUT" ? step - ringIndex (c) : step - rank (c);
                int h = H[posMod (k, 6)];
                int row = rowOf (i);
                if ((row == 2 && h >= 1) || (row == 1 && h >= 2) || (row == 0 && h >= 3)) light (i);
            }
        }
        return out;
    }

    // ---------------------------------------------------------------- Gruppen (Auswahlhilfen)
    struct Group { juce::String name; Mask leds; };
    inline std::vector<Group> builtInGroups()
    {
        Mask s = 0, m = 0, r = 0, t = 0;
        for (int i = 0; i < 8; ++i) { s |= 1u << i; m |= 1u << (8 + i); r |= 1u << (16 + i); }
        for (int i = 24; i < 30; ++i) t |= 1u << i;
        return { { "Alle", allMask() }, { "Keine", 0 }, { "S-Reihe", s }, { "M-Reihe", m }, { "R-Reihe", r }, { "Transport", t } };
    }
}
