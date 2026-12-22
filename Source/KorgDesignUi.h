#pragma once
#include <JuceHeader.h>
#include "Theme.h"
#include "Text.h"
#include "KorgDesign.h"

// Bausteine fuer Look (Geraete-Vorschau), Pixel-Studio (Editor, Palette, Bilder-Leiste)
namespace KorgUi
{
    // ------------------------------------------------------------------ Schematische Geraete-Vorschau
    // Jedes Modell hat eine eigene Anordnung. Es ist eine Zeichnung, kein Foto - und keine Aenderung am echten Geraet.
    class DevicePreview : public juce::Component
    {
    public:
        enum Element { body, panel, display, led, knob, label, numElements };
        static const char* elementName (int e)
        {
            static const char* n[] = { "Gehäuse", "Bedienfeld", "Display", "LEDs", "Regler", "Beschriftung" };
            return n[juce::jlimit (0, (int) numElements - 1, e)];
        }
        juce::String device = "esx1_sm", customLabel;
        Korg::LabTheme theme;
        const Korg::Design* design = nullptr;
        int designFrame = 0, selected = -1;
        std::function<void (int)> onElementClicked;

        void paint (juce::Graphics& g) override
        {
            hits.clear();
            auto r = getLocalBounds().toFloat().reduced (6.0f);
            const bool e2 = device.startsWith ("electribe2"), sd = device.endsWith ("_sd");
            const float aspect = e2 ? 1.72f : 2.05f;
            if (r.getWidth() / r.getHeight() > aspect) r = r.withSizeKeepingCentre (r.getHeight() * aspect, r.getHeight());
            else r = r.withSizeKeepingCentre (r.getWidth(), r.getWidth() / aspect);
            const float u = r.getWidth() / 100.0f;
            // Schatten + Gehaeuse
            g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.translated (0, 4 * u * 0.3f), 3 * u);
            juce::ColourGradient bg (theme.body.brighter (0.12f), r.getX(), r.getY(), theme.body.darker (0.18f), r.getX(), r.getBottom(), false);
            g.setGradientFill (bg); g.fillRoundedRectangle (r, 3 * u);
            hit (body, r);
            auto inner = r.reduced (3 * u);
            // Bedienfeld
            auto pnl = e2 ? inner.withTrimmedTop (inner.getHeight() * 0.16f) : inner.withTrimmedTop (inner.getHeight() * 0.18f).withTrimmedBottom (inner.getHeight() * 0.24f);
            g.setColour (theme.panel); g.fillRoundedRectangle (pnl, 1.6f * u);
            hit (panel, pnl);
            // Beschriftung (Modellname)
            g.setColour (theme.label);
            g.setFont (juce::FontOptions (5.0f * u, juce::Font::bold));
            auto title = customLabel.isNotEmpty() ? customLabel : modelTitle();
            auto tr = juce::Rectangle<float> (inner.getX(), inner.getY(), inner.getWidth() * 0.6f, inner.getHeight() * (e2 ? 0.14f : 0.16f));
            g.drawText (title, tr, juce::Justification::centredLeft, true);
            hit (label, tr);
            if (sd)
            {
                auto slot = juce::Rectangle<float> (inner.getRight() - 16 * u, inner.getY() + 2 * u, 14 * u, 4 * u);
                g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (slot, 0.8f * u);
                g.setColour (theme.label); g.setFont (juce::FontOptions (2.6f * u, juce::Font::bold));
                g.drawText ("SD", slot.translated (-15 * u, 0), juce::Justification::centredRight);
            }
            else if (! e2)
            {
                auto slot = juce::Rectangle<float> (inner.getRight() - 18 * u, inner.getY() + 2 * u, 16 * u, 4 * u);
                g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (slot, 0.6f * u);
                g.setColour (theme.label.withAlpha (0.8f)); g.setFont (juce::FontOptions (2.2f * u));
                g.drawText ("SmartMedia", slot.translated (-17 * u, 0), juce::Justification::centredRight);
            }
            if (e2) paintE2 (g, pnl, u); else paintMxSx (g, pnl, inner, u);
            // Auswahl
            if (selected >= 0)
                for (auto& [e, rr] : hits) if (e == selected) { g.setColour (juce::Colour (0xff0a84ff)); g.drawRoundedRectangle (rr.expanded (1.5f), 2.0f, 2.0f); break; }
        }
        void mouseUp (const juce::MouseEvent& ev) override
        {
            for (auto it = hits.rbegin(); it != hits.rend(); ++it)          // oberstes Element zuerst
                if (it->second.contains (ev.position)) { selected = it->first; repaint(); if (onElementClicked) onElementClicked (selected); return; }
        }
        juce::String modelTitle() const
        {
            if (device.startsWith ("esx")) return device.endsWith ("_sd") ? juce::String::fromUTF8 ("electribe·sx  SD") : juce::String::fromUTF8 ("electribe·sx");
            if (device.startsWith ("emx")) return device.endsWith ("_sd") ? juce::String::fromUTF8 ("electribe·mx  SD") : juce::String::fromUTF8 ("electribe·mx");
            return device == "electribe2_sampler" ? "electribe sampler" : "electribe";
        }
        int elementAt (juce::Point<float> p) const { for (auto it = hits.rbegin(); it != hits.rend(); ++it) if (it->second.contains (p)) return it->first; return -1; }
        juce::Rectangle<float> displayArea() const { for (auto& [e, rr] : hits) if (e == display) return rr; return {}; }
    private:
        void hit (int e, juce::Rectangle<float> r) { hits.push_back ({ e, r }); }
        void knobAt (juce::Graphics& g, juce::Point<float> c, float rad)
        {
            g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillEllipse (juce::Rectangle<float> (rad * 2, rad * 2).withCentre (c.translated (0, rad * 0.15f)));
            g.setColour (theme.knob); g.fillEllipse (juce::Rectangle<float> (rad * 2, rad * 2).withCentre (c));
            g.setColour (theme.label.withAlpha (0.8f)); g.drawLine (c.x, c.y, c.x + rad * 0.55f, c.y - rad * 0.55f, juce::jmax (1.0f, rad * 0.15f));
            hit (knob, juce::Rectangle<float> (rad * 2, rad * 2).withCentre (c));
        }
        void paintDisplay (juce::Graphics& g, juce::Rectangle<float> d, float u)
        {
            g.setColour (theme.display); g.fillRoundedRectangle (d, 0.8f * u);
            if (design != nullptr)
            {
                auto img = design->render (juce::jlimit (0, design->numFrames() - 1, designFrame));
                g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
                auto inner = d.reduced (0.8f * u);
                float s = juce::jmin (inner.getWidth() / (float) img.getWidth(), inner.getHeight() / (float) img.getHeight());
                g.drawImage (img, juce::Rectangle<float> (img.getWidth() * s, img.getHeight() * s).withCentre (inner.getCentre()), juce::RectanglePlacement::stretchToFit);
            }
            else
            {
                g.setColour (theme.displayText); g.setFont (juce::FontOptions (d.getHeight() * 0.5f, juce::Font::bold));
                g.drawText ("OSTLR", d, juce::Justification::centred);
            }
            hit (display, d);
        }
        void paintMxSx (juce::Graphics& g, juce::Rectangle<float> pnl, juce::Rectangle<float> inner, float u)
        {
            // Display + Regler oben, 16 Step-Tasten mit LEDs unten
            paintDisplay (g, juce::Rectangle<float> (pnl.getX() + 3 * u, pnl.getY() + 3 * u, 24 * u, 9 * u), u);
            for (int row = 0; row < 2; ++row)
                for (int i = 0; i < 8; ++i)
                    knobAt (g, { pnl.getX() + 34 * u + i * 7.6f * u, pnl.getY() + 6 * u + row * 9 * u }, 2.4f * u);
            auto keys = juce::Rectangle<float> (inner.getX(), inner.getBottom() - inner.getHeight() * 0.2f, inner.getWidth(), inner.getHeight() * 0.18f);
            float kw = keys.getWidth() / 16.0f;
            for (int i = 0; i < 16; ++i)
            {
                auto k = juce::Rectangle<float> (keys.getX() + i * kw, keys.getY(), kw, keys.getHeight()).reduced (0.5f * u);
                g.setColour (theme.knob.brighter (0.15f)); g.fillRoundedRectangle (k, 0.6f * u);
                auto l = juce::Rectangle<float> (1.6f * u, 1.6f * u).withCentre ({ k.getCentreX(), k.getY() + 1.6f * u });
                g.setColour (i % 4 == 0 ? theme.led : theme.led.withAlpha (0.25f)); g.fillEllipse (l);
                hit (led, l.expanded (0.6f * u));
            }
        }
        void paintE2 (juce::Graphics& g, juce::Rectangle<float> pnl, float u)
        {
            // Display oben links, Touchpad links unten, Regler oben, 2x8 Pads rechts unten
            paintDisplay (g, juce::Rectangle<float> (pnl.getX() + 3 * u, pnl.getY() + 3 * u, 22 * u, 11 * u), u);
            auto pad = juce::Rectangle<float> (pnl.getX() + 3 * u, pnl.getY() + 17 * u, 22 * u, pnl.getHeight() - 20 * u);
            g.setColour (theme.knob.brighter (0.08f)); g.fillRoundedRectangle (pad, u);
            g.setColour (theme.label.withAlpha (0.25f)); g.drawRoundedRectangle (pad, u, 0.4f * u);
            for (int i = 0; i < 7; ++i) knobAt (g, { pnl.getX() + 32 * u + i * 8.8f * u, pnl.getY() + 6 * u }, 2.6f * u);
            auto grid = juce::Rectangle<float> (pnl.getX() + 29 * u, pnl.getY() + pnl.getHeight() * 0.42f, pnl.getRight() - pnl.getX() - 32 * u, pnl.getHeight() * 0.52f);
            float pw = grid.getWidth() / 8.0f, ph = grid.getHeight() / 2.0f;
            for (int row = 0; row < 2; ++row)
                for (int i = 0; i < 8; ++i)
                {
                    auto p = juce::Rectangle<float> (grid.getX() + i * pw, grid.getY() + row * ph, pw, ph).reduced (0.7f * u);
                    g.setColour (theme.knob.brighter (0.2f)); g.fillRoundedRectangle (p, 0.7f * u);
                    auto l = p.reduced (p.getWidth() * 0.3f, p.getHeight() * 0.36f);
                    g.setColour ((row * 8 + i) % 5 == 0 ? theme.led : theme.led.withAlpha (0.18f)); g.fillRoundedRectangle (l, 0.4f * u);
                    hit (led, p);
                }
        }
        std::vector<std::pair<int, juce::Rectangle<float>>> hits;
    };

    // ------------------------------------------------------------------ Pixel-Editor
    class PixelCanvas : public juce::Component
    {
    public:
        enum Tool { pencil, eraser, fillTool, lineTool, rectTool, rectFill, textTool, numTools };
        static const char* toolName (int t) { static const char* n[] = { "Stift", "Radierer", "Füllen", "Linie", "Rechteck", "Fläche", "Text" }; return n[t]; }
        Korg::Design* design = nullptr;
        Korg::History* history = nullptr;
        int frame = 0, tool = pencil;
        uint8_t colour = 1;
        bool onion = true, grid = true;
        std::function<void()> onChange;
        std::function<void (juce::Point<int>)> onTextRequest;

        juce::Rectangle<float> canvasRect() const
        {
            if (design == nullptr) return {};
            auto r = getLocalBounds().toFloat().reduced (4);
            float s = juce::jmax (1.0f, std::floor (juce::jmin (r.getWidth() / design->width, r.getHeight() / design->height)));
            return juce::Rectangle<float> (design->width * s, design->height * s).withCentre (r.getCentre());
        }
        juce::Point<int> cellAt (juce::Point<float> p) const
        {
            auto c = canvasRect(); if (design == nullptr || c.isEmpty()) return { -1, -1 };
            float s = c.getWidth() / design->width;
            return { (int) std::floor ((p.x - c.getX()) / s), (int) std::floor ((p.y - c.getY()) / s) };
        }
        void paint (juce::Graphics& g) override
        {
            g.setColour (Theme::bg); g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
            if (design == nullptr) return;
            auto c = canvasRect();
            g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
            g.drawImage (design->render (frame), c, juce::RectanglePlacement::stretchToFit);
            if (onion && frame > 0)
            {
                g.setOpacity (0.22f);
                g.drawImage (design->render (frame - 1), c, juce::RectanglePlacement::stretchToFit);
                g.setOpacity (1.0f);
            }
            float s = c.getWidth() / design->width;
            if (grid && s >= 6)
            {
                g.setColour (juce::Colours::white.withAlpha (0.07f));
                for (int x = 1; x < design->width; ++x) g.drawVerticalLine ((int) (c.getX() + x * s), c.getY(), c.getBottom());
                for (int y = 1; y < design->height; ++y) g.drawHorizontalLine ((int) (c.getY() + y * s), c.getX(), c.getRight());
            }
            if (dragging && (tool == lineTool || tool == rectTool || tool == rectFill))
            {
                g.setColour (juce::Colour (0xff0a84ff).withAlpha (0.8f));
                auto a = juce::Point<float> (c.getX() + (start.x + 0.5f) * s, c.getY() + (start.y + 0.5f) * s);
                auto b = juce::Point<float> (c.getX() + (last.x + 0.5f) * s, c.getY() + (last.y + 0.5f) * s);
                if (tool == lineTool) g.drawLine ({ a, b }, 1.5f);
                else g.drawRect (juce::Rectangle<float> (a, b), 1.5f);
            }
            g.setColour (Theme::line); g.drawRect (c.expanded (1), 1.0f);
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (design == nullptr) return;
            auto p = cellAt (e.position);
            if (p.x < 0 || p.y < 0 || p.x >= design->width || p.y >= design->height) return;
            if (tool == textTool) { if (onTextRequest) onTextRequest (p); return; }
            if (history) history->push (*design);
            dragging = true; start = last = p;
            paintAt (p, e.mods.isRightButtonDown());
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! dragging || design == nullptr) return;
            auto p = cellAt (e.position);
            if (tool == pencil || tool == eraser) { design->line (frame, last.x, last.y, p.x, p.y, drawColour (e.mods.isRightButtonDown())); changed(); }
            last = p; repaint();
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! dragging || design == nullptr) return;
            dragging = false;
            auto c = drawColour (e.mods.isRightButtonDown());
            if (tool == lineTool) design->line (frame, start.x, start.y, last.x, last.y, c);
            if (tool == rectTool || tool == rectFill) design->rect (frame, start.x, start.y, last.x, last.y, c, tool == rectFill);
            changed();
        }
    private:
        uint8_t drawColour (bool right) const { return (tool == eraser || right) ? (uint8_t) 0 : colour; }
        void paintAt (juce::Point<int> p, bool right)
        {
            if (tool == pencil || tool == eraser) design->set (frame, p.x, p.y, drawColour (right));
            else if (tool == fillTool) design->fill (frame, p.x, p.y, drawColour (right));
            changed();
        }
        void changed() { repaint(); if (onChange) onChange(); }
        bool dragging = false;
        juce::Point<int> start, last;
    };

    // ------------------------------------------------------------------ Farbfelder
    class PaletteBar : public juce::Component
    {
    public:
        Korg::Design* design = nullptr;
        int selected = 1;
        std::function<void (int)> onSelect, onEdit;
        void paint (juce::Graphics& g) override
        {
            if (design == nullptr) return;
            int n = (int) design->palette.size();
            float w = juce::jmin (34.0f, getWidth() / (float) juce::jmax (1, n));
            for (int i = 0; i < n; ++i)
            {
                auto r = juce::Rectangle<float> (i * w, 0, w, (float) getHeight()).reduced (2);
                g.setColour (design->palette[(size_t) i]); g.fillRoundedRectangle (r, 5.0f);
                g.setColour (i == selected ? juce::Colour (0xff0a84ff) : Theme::line); g.drawRoundedRectangle (r, 5.0f, i == selected ? 2.5f : 1.0f);
            }
        }
        int at (juce::Point<float> p) const
        {
            if (design == nullptr) return -1;
            int n = (int) design->palette.size();
            float w = juce::jmin (34.0f, getWidth() / (float) juce::jmax (1, n));
            int i = (int) (p.x / w);
            return i >= 0 && i < n ? i : -1;
        }
        void mouseUp (const juce::MouseEvent& e) override { if (int i = at (e.position); i >= 0) { selected = i; repaint(); if (onSelect) onSelect (i); } }
        void mouseDoubleClick (const juce::MouseEvent& e) override { if (int i = at (e.position); i >= 0 && onEdit) onEdit (i); }
    };

    // ------------------------------------------------------------------ Bilder-Leiste (Animation)
    class FrameStrip : public juce::Component
    {
    public:
        const Korg::Design* design = nullptr;
        int selected = 0, playing = -1;
        std::function<void (int)> onSelect;
        void paint (juce::Graphics& g) override
        {
            g.setColour (Theme::bg); g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
            if (design == nullptr) return;
            float th = (float) getHeight() - 22, tw = th * design->width / (float) design->height;
            for (int i = 0; i < design->numFrames(); ++i)
            {
                auto r = juce::Rectangle<float> (6 + i * (tw + 8), 4, tw, th);
                if (r.getX() > getWidth()) break;
                g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
                g.drawImage (design->render (i), r, juce::RectanglePlacement::stretchToFit);
                g.setColour (i == selected ? juce::Colour (0xff0a84ff) : i == playing ? juce::Colour (0xffff9f0a) : Theme::line);
                g.drawRect (r.expanded (1.5f), i == selected || i == playing ? 2.0f : 1.0f);
                g.setColour (Theme::dim); g.setFont (juce::FontOptions (10.5f));
                g.drawText (juce::String (i + 1) + " · " + juce::String (design->frames[(size_t) i].durationMs) + " ms", r.withY (r.getBottom() + 2).withHeight (14).expanded (4, 0), juce::Justification::centred);
            }
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (design == nullptr) return;
            float th = (float) getHeight() - 22, tw = th * design->width / (float) design->height;
            int i = (int) ((e.position.x - 6) / (tw + 8));
            if (i >= 0 && i < design->numFrames()) { selected = i; repaint(); if (onSelect) onSelect (i); }
        }
    };
}
