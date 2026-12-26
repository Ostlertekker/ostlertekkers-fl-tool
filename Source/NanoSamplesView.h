#pragma once
#include <JuceHeader.h>
#include "Theme.h"
#include "Text.h"
#include "NanoConfig.h"

// Raster wie am Geraet: Drehregler, Fader, S/M/R und Transport. Jede Zelle zeigt das Sample und woher die Zuordnung
// kommt. Klick auf eine Taste mit LED = Zuordnung aendern.
class NanoSamplesView : public juce::Component, public juce::SettableTooltipClient
{
public:
    Nano::Samples::Report report;
    juce::String leds;                                  // 30 Zeichen 0/1, leer = FL laeuft nicht
    std::function<void (const juce::String& id, juce::Rectangle<int> screenArea)> onCell;

    struct Cell { juce::String id, label; juce::Rectangle<int> r; int led; };
    static constexpr int preferredHeight = 316;

    static juce::Colour colourOf (const juce::String& state)
    {
        if (state == "A" || state == "F") return juce::Colour (0xff30d158);         // erkannt / Funktion im Tool
        if (state == "M") return juce::Colour (0xffbf5af2);                          // von Hand
        if (state == "G") return juce::Colour (0xff64d2ff);                          // Spalte = Kanal
        if (state == "X" || state == "C") return juce::Colour (0xffff9f0a);
        return juce::Colour (0xff48484a);
    }
    static juce::String stateText (const Nano::Samples::Link& l)
    {
        if (l.state == "A") return de ("Automatisch erkannt");
        if (l.state == "F") return de ("Funktion aus dem FL Tool");
        if (l.state == "M") return de ("Von Hand zugewiesen");
        if (l.state == "G") return de ("Spalte = Kanal (nichts verknüpft)");
        if (l.state == "X") return de ("In diesem Projekt nicht vorhanden");
        if (l.state == "C") return de ("Mehrere Kanäle heißen so");
        if (l.state == "0") return de ("Absichtlich ohne Sample");
        return de ("Nicht zugeordnet");
    }
    static juce::String nameText (const Nano::Samples::Link& l)
    {
        if (l.state == "0") return de ("Aus");
        if (l.name.isNotEmpty()) return l.name;
        if (l.kind == "MX") return "Insert " + juce::String (l.number);
        if (l.state == "F") return l.param;
        if (l.state == "C") return de ("Mehrdeutig");
        return juce::String::fromUTF8 ("–");
    }

    std::vector<Cell> cells() const
    {
        std::vector<Cell> out;
        auto r = getLocalBounds();
        const int labelW = 34, gap = 5;
        const int heights[] = { 36, 36, 50, 50, 50, 50 };
        const char* rows[] = { "K", "F", "S", "M", "R" };
        for (int row = 0; row < 6; ++row)
        {
            auto line = r.removeFromTop (heights[row]).withTrimmedBottom (gap);
            line.removeFromLeft (labelW);
            const int n = row == 5 ? 6 : 8;
            for (int i = 0; i < n; ++i)
            {
                auto a = juce::Rectangle<int>::leftTopRightBottom (line.getX() + line.getWidth() * i / n, line.getY(), line.getX() + line.getWidth() * (i + 1) / n - gap, line.getBottom());
                const int led = row == 5 ? 24 + i : row >= 2 ? (row - 2) * 8 + i : -1;
                auto id = led >= 0 ? Nano::Samples::ledIds()[led] : rows[row] + juce::String (i + 1);
                out.push_back ({ id, row == 5 ? id : juce::String (i + 1), a, led });
            }
        }
        return out;
    }

    void paint (juce::Graphics& g) override
    {
        const char* rowNames[] = { "Knob", "Fader", "S", "M", "R", "" };
        int lastY = -1, row = 0;
        for (auto& c : cells())
        {
            if (c.r.getY() != lastY)
            {
                lastY = c.r.getY();
                g.setColour (Theme::dim); g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
                g.drawText (rowNames[row++], 0, c.r.getY(), 34, c.r.getHeight(), juce::Justification::centredLeft);
            }
            const auto l = report.link (c.id);
            const bool on = c.led >= 0 && c.led < leds.length() && leds[c.led] == '1', used = l.state != "N" && l.state != "0";
            auto r = c.r.toFloat();
            g.setColour (juce::Colour (c.id == hover && c.led >= 0 ? 0xff303034 : 0xff1f1f23)); g.fillRoundedRectangle (r, 7.0f);
            g.setColour (colourOf (l.state)); g.fillRoundedRectangle (r.withWidth (3.0f).reduced (0, 7.0f).translated (3.0f, 0), 1.5f);
            auto t = c.r.reduced (11, 4);
            if (c.led >= 0)
            {
                auto top = t.removeFromTop (15);
                g.setColour (Theme::dim); g.setFont (juce::FontOptions (10.5f));
                g.drawText (c.label, top, juce::Justification::centredLeft);
                auto dot = juce::Rectangle<float> (7, 7).withCentre ({ (float) top.getRight() - 3.5f, (float) top.getCentreY() });
                g.setColour (on ? juce::Colour (0xffff453a) : juce::Colour (0xff3a3a3c)); g.fillEllipse (dot);
            }
            g.setColour (used ? Theme::chrome : Theme::dim); g.setFont (juce::FontOptions (12.0f, used ? juce::Font::bold : juce::Font::plain));
            g.drawText (nameText (l), t, juce::Justification::centredLeft, true);
        }
        // Legende
        auto line = getLocalBounds().withTrimmedTop (276).withHeight (22).withTrimmedLeft (34);
        g.setFont (juce::FontOptions (11.5f));
        for (auto& [state, text] : { std::pair<const char*, const char*> { "A", "Automatisch erkannt" }, { "M", "Von Hand" }, { "G", "Spalte = Kanal" }, { "X", "Zu klären" }, { "N", "Nicht zugeordnet" } })
        {
            const auto s = de (text);
            const int w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (juce::Font (juce::FontOptions (11.5f)), s)) + 30;
            auto r = line.removeFromLeft (w);
            g.setColour (colourOf (state)); g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre ({ (float) r.getX() + 6.0f, (float) r.getCentreY() }));
            g.setColour (Theme::dim); g.drawText (s, r.withTrimmedLeft (15), juce::Justification::centredLeft, false);
        }
    }

    const Cell* cellAt (juce::Point<int> p) { hit = cells(); for (auto& c : hit) if (c.r.contains (p)) return &c; return nullptr; }
    void mouseMove (const juce::MouseEvent& e) override
    {
        auto* c = cellAt (e.getPosition());
        auto id = c != nullptr ? c->id : juce::String();
        if (id == hover) return;
        hover = id;
        setMouseCursor (c != nullptr && c->led >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        auto l = report.link (id);
        setTooltip (c == nullptr ? juce::String() : id + ": " + nameText (l) + juce::String::fromUTF8 ("  ·  ") + stateText (l) + (l.param.isNotEmpty() && l.param != nameText (l) ? " (" + l.param + ")" : juce::String()));
        repaint();
    }
    void mouseExit (const juce::MouseEvent&) override { hover = {}; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (auto* c = cellAt (e.getPosition()); c != nullptr && c->led >= 0 && onCell) onCell (c->id, localAreaToGlobal (c->r));
    }
private:
    std::vector<Cell> hit;
    juce::String hover;
};
