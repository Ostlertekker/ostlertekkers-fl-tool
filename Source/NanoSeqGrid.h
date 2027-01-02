#pragma once
#include <JuceHeader.h>
#include "NanoSequencer.h"
#include "Theme.h"

// Raster des LED-Sequencers: 16 Schritte (Spalten) x 30 LEDs (Zeilen). Klicken oder ziehen = malen.
class NanoSeqGrid : public juce::Component
{
public:
    Nano::Seq::Pattern* pattern = nullptr;
    int playStep = -1;                 // laufender Schritt (-1 = keiner)
    int selectedStep = 0;              // Schritt, der oben am Geraet gezeigt/bearbeitet wird
    std::function<void()> onChange;    // nach dem Malen (Maus losgelassen)
    std::function<void (int)> onSelectStep;

    static constexpr int labelW = 52, headerH = 22;
    static juce::String rowName (int i)
    {
        static const char* t[] = { "CYCLE", "REW", "FF", "STOP", "PLAY", "REC" };
        if (i < 24) return juce::String::charToString ((juce::juce_wchar) "SMR"[i / 8]) + juce::String (i % 8 + 1);
        return t[i - 24];
    }
    static int idealHeight() { return headerH + 30 * 15 + 4; }

    juce::Rectangle<float> cell (int step, int led) const
    {
        float cw = (float) (getWidth() - labelW) / 16.0f, rh = (float) (getHeight() - headerH) / 30.0f;
        float gap = (float) (led / 8) * 3.0f;                                   // kleine Luecke zwischen S, M, R, Transport
        return { (float) labelW + cw * (float) step, (float) headerH + rh * (float) led + gap * 0.0f, cw, rh };
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (Theme::well());
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
        if (pattern == nullptr) return;
        float cw = (float) (getWidth() - labelW) / 16.0f;
        // Kopf: Schrittnummern
        for (int s = 0; s < 16; ++s)
        {
            juce::Rectangle<float> h ((float) labelW + cw * (float) s, 0.0f, cw, (float) headerH);
            bool inLen = s < pattern->length;
            if (s == selectedStep) { g.setColour (Theme::red.withAlpha (0.35f)); g.fillRoundedRectangle (h.reduced (1.5f, 2.0f), 5.0f); }
            g.setColour (! inLen ? Theme::dim.withAlpha (0.35f) : s == playStep ? juce::Colours::white : Theme::dim);
            g.setFont (juce::FontOptions (11.0f, s % 4 == 0 ? juce::Font::bold : juce::Font::plain));
            g.drawText (juce::String (s + 1), h, juce::Justification::centred);
        }
        for (int i = 0; i < 30; ++i)
        {
            auto first = cell (0, i);
            g.setColour (Theme::dim);
            g.setFont (juce::FontOptions (10.5f));
            g.drawText (rowName (i), 4, (int) first.getY(), labelW - 8, (int) first.getHeight(), juce::Justification::centredLeft);
            for (int s = 0; s < 16; ++s)
            {
                auto c = cell (s, i).reduced (1.5f);
                bool on = Nano::Studio::has (pattern->steps[(size_t) s], i);
                bool inLen = s < pattern->length;
                auto base = (s / 4) % 2 == 0 ? Theme::panel : Theme::lift (Theme::panel, 0.05f);
                g.setColour (on ? Theme::red.withAlpha (inLen ? 1.0f : 0.35f) : base.withMultipliedAlpha (inLen ? 1.0f : 0.45f));
                g.fillRoundedRectangle (c, 3.0f);
                if (on && s == playStep) { g.setColour (juce::Colours::white.withAlpha (0.55f)); g.fillRoundedRectangle (c.reduced (c.getHeight() * 0.25f), 2.0f); }
            }
            if (i == 7 || i == 15 || i == 23)
            {
                g.setColour (Theme::line);
                g.fillRect ((float) labelW, cell (0, i).getBottom() - 0.5f, (float) (getWidth() - labelW), 1.0f);
            }
        }
        if (playStep >= 0)
        {
            auto top = cell (playStep, 0), bottom = cell (playStep, 29);
            g.setColour (juce::Colours::white.withAlpha (0.6f));
            g.drawRoundedRectangle (juce::Rectangle<float> (top.getX(), top.getY(), top.getWidth(), bottom.getBottom() - top.getY()).reduced (0.5f), 4.0f, 1.2f);
        }
    }

    bool hit (juce::Point<float> p, int& step, int& led) const
    {
        if (p.x < (float) labelW || p.y < (float) headerH) return false;
        step = juce::jlimit (0, 15, (int) ((p.x - (float) labelW) / ((float) (getWidth() - labelW) / 16.0f)));
        led = juce::jlimit (0, 29, (int) ((p.y - (float) headerH) / ((float) (getHeight() - headerH) / 30.0f)));
        return true;
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (pattern == nullptr) return;
        painting = false;
        if (e.position.y < (float) headerH && e.position.x >= (float) labelW)          // Kopf: Schritt waehlen
        {
            int s = juce::jlimit (0, 15, (int) ((e.position.x - (float) labelW) / ((float) (getWidth() - labelW) / 16.0f)));
            selectedStep = s; repaint();
            if (onSelectStep) onSelectStep (s);
            return;
        }
        int s, l;
        if (! hit (e.position, s, l)) return;
        paintValue = ! Nano::Studio::has (pattern->steps[(size_t) s], l);
        painting = true;
        set (s, l);
        lastStep = s; lastLed = l;
        if (s != selectedStep) { selectedStep = s; if (onSelectStep) onSelectStep (s); }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        int s, l;
        if (! painting || ! hit (e.position, s, l)) return;
        // schnelle Mausbewegung: alle Zellen auf der Strecke mitmalen, keine Luecken
        int n = juce::jmax (std::abs (s - lastStep), std::abs (l - lastLed));
        for (int k = 1; k <= n; ++k)
            set (lastStep + juce::roundToInt ((float) (s - lastStep) * (float) k / (float) n),
                 lastLed + juce::roundToInt ((float) (l - lastLed) * (float) k / (float) n));
        lastStep = s; lastLed = l;
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (painting && changed && onChange) onChange();
        painting = changed = false;
    }

    void set (int s, int l)
    {
        auto& m = pattern->steps[(size_t) s];
        auto before = m;
        if (paintValue) m |= 1u << l; else m &= ~(1u << l);
        if (m != before) { changed = true; repaint(); }
    }

private:
    bool painting = false, paintValue = true, changed = false;
    int lastStep = 0, lastLed = 0;
};
