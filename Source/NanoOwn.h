#pragma once
#include <JuceHeader.h>
#include "NanoConfig.h"
#include "Theme.h"

// Eigene Lichtshow-Effekte: Bild fuer Bild auf das Geraet gemalt. Jeder Effekt ist eine Studio::Scene (CUSTOM),
// der ausgewaehlte geht als CHASE=STUDIO an das FL-Skript.
namespace Nano::Own
{
    using Studio::Mask;
    struct Effect { juce::String name; Studio::Scene scene; };
    constexpr int maxEffects = 50;

    inline juce::String cleanName (const juce::String& s) { return s.removeCharacters ("|\r\n\t").trim().substring (0, 32); }

    // Einfache Drehungen: S/M/R ist ein Block aus 8 Spalten, die fuenf Transport-Tasten laufen fuer sich. So geht nie ein Licht verloren
    inline Mask shift (Mask m, int dx, int dy)
    {
        Mask out = m & (1u << 24);
        for (int i = 0; i < 24; ++i) if (Studio::has (m, i)) out |= 1u << (((i / 8 + dy + 3) % 3) * 8 + (i % 8 + dx + 8) % 8);
        for (int i = 0; i < 5; ++i) if (Studio::has (m, 25 + i)) out |= 1u << (25 + (i + dx + 5) % 5);
        return out;
    }

    // Wiederholt sich die Folge? Dann reicht ein Durchgang, sonst die ersten 64 Bilder
    inline void trim (std::vector<Mask>& f)
    {
        for (size_t p = 1; p <= juce::jmin (f.size() / 2, (size_t) Studio::kMaxFrames); ++p)
        {
            bool same = true; for (size_t i = p; i < f.size() && same; ++i) same = f[i] == f[i - p];
            if (same) { f.resize (p); return; }
        }
        if (f.size() > (size_t) Studio::kMaxFrames) f.resize ((size_t) Studio::kMaxFrames);
    }
    inline Studio::Scene make (std::vector<Mask> frames, double rate) { Studio::Scene s; s.fx = "CUSTOM"; s.rate = rate; s.dir = "LR"; s.frames = std::move (frames); return s; }

    // Ein gerechneter Lichtstudio-Effekt wird zu Bildern
    inline Studio::Scene bake (const Studio::Scene& in)
    {
        if (in.fx == "CUSTOM") return in;
        const double step = juce::jmax (0.0625, in.fx == "STROBE" ? in.rate / 4.0 : in.fx == "HEART" ? in.rate / 2.0 : in.rate);
        std::vector<Mask> f; for (int k = 0; k < 2 * Studio::kMaxFrames; ++k) f.push_back (Studio::mask (in, (k + 0.01) * step));
        trim (f); return make (f, step);
    }
    inline Studio::Scene fromShow (const Fx::Info& i)
    {
        std::vector<Mask> f; for (int k = 0; k < 2 * Studio::kMaxFrames; ++k) f.push_back (Fx::mask (i, k * 0.25 + 0.01));
        trim (f); return make (f, 0.25);
    }
    inline Studio::Scene fromText (const juce::String& text)
    {
        auto rows = textRows (text); std::vector<Mask> f;
        for (int s = 0; s < juce::jmin (Studio::kMaxFrames, rows[0].length() + 8); ++s)
        {
            Mask m = 0;
            for (int i = 0; i < 24; ++i) { const int at = i % 8 - 8 + s; if (at >= 0 && at < rows[i / 8].length() && rows[i / 8][at] == '#') m |= 1u << i; }
            f.push_back (m);
        }
        return make (f, 0.5);
    }

    inline juce::String toText (const std::vector<Effect>& v)
    {
        juce::StringArray a; for (auto& e : v) a.add (cleanName (e.name) + "|" + juce::String (e.scene.rate, 4) + "|" + e.scene.dir + "|" + e.scene.framesText());
        return a.joinIntoString ("\n");
    }
    inline std::vector<Effect> parse (const juce::String& t)
    {
        std::vector<Effect> v;
        for (auto& line : juce::StringArray::fromLines (t))
        {
            auto p = juce::StringArray::fromTokens (line, "|", ""); if (p.size() != 4 || cleanName (p[0]).isEmpty() || (int) v.size() >= maxEffects) continue;
            Effect e { cleanName (p[0]), make ({}, p[1].getDoubleValue()) }; e.scene.dir = p[2]; if (! e.scene.setFramesText (p[3])) continue;
            e.scene.clamp(); v.push_back (e);
        }
        return v;
    }

    // Alle Bilder als kleine Geraete, 16 je Zeile (= 1 Takt bei 1/16). Klick = Bild bearbeiten
    class Strip : public juce::Component, private juce::Timer
    {
    public:
        static constexpr int perRow = 16, rowHeight = 34;
        std::function<const std::vector<Mask>*()> frames;
        std::function<int()> current;
        std::function<void (int)> onPick;
        static int heightFor (int n) { return juce::jmax (1, (n + perRow - 1) / perRow) * rowHeight; }
        juce::Rectangle<float> cell (int i) const { const float w = (float) getWidth() / perRow; return juce::Rectangle<float> ((float) (i % perRow) * w, (float) (i / perRow * rowHeight), w, (float) rowHeight).reduced (2.5f, 3.0f); }
        void paint (juce::Graphics& g) override
        {
            auto* f = frames ? frames() : nullptr; if (f == nullptr) return;
            const int now = current ? current() : -1;
            for (int i = 0; i < (int) f->size(); ++i)
            {
                auto r = cell (i);
                g.setColour (Theme::lift (Theme::panel, i / 4 % 2 == 0 ? 0.05f : 0.12f)); g.fillRoundedRectangle (r, 4.0f);
                if (i == now) { g.setColour (juce::Colours::white); g.drawRoundedRectangle (r, 4.0f, 1.5f); }
                auto in = r.reduced (4.0f, 6.0f); const float cw = in.getWidth() / 13.0f, ch = in.getHeight() / 3.0f;
                for (int l = 0; l < Studio::kLeds; ++l)
                {
                    const bool on = Studio::has ((*f)[(size_t) i], l);
                    g.setColour (on ? Theme::red : juce::Colours::white.withAlpha (0.13f));
                    g.fillRect (in.getX() + (float) Studio::colOf (l) * cw, in.getY() + (float) Studio::rowOf (l) * ch, cw - 0.6f, ch - 1.4f);
                }
            }
        }
        Strip() { startTimerHz (20); }
        void mouseDown (const juce::MouseEvent& e) override { pick (e); }
        void mouseDrag (const juce::MouseEvent& e) override { pick (e); }
    private:
        int shown = -1;
        void timerCallback() override { if (isShowing() && current) if (const int n = current(); n != shown) { shown = n; repaint(); } }      // laufendes Bild mitwandern lassen
        void pick (const juce::MouseEvent& e)
        {
            auto* f = frames ? frames() : nullptr; if (f == nullptr || onPick == nullptr) return;
            for (int i = 0; i < (int) f->size(); ++i) if (cell (i).expanded (2.5f, 3.0f).contains (e.position)) { if (! current || current() != i) onPick (i); return; }
        }
    };
}
