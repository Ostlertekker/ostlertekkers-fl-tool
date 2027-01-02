#pragma once
#include <JuceHeader.h>
#include <array>
#include <vector>

// Das nanoKONTROL2 als saubere Zeichnung. Masse in Einheiten eines 2600 x 664 grossen Bildes, am echten Geraet abgenommen.
// Gehaeuse und leuchtende Tasten werden je Fenstergroesse einmal gezeichnet und danach nur noch kopiert: bei 60 Bildern je Sekunde zaehlt das.
namespace NanoArt
{
    constexpr float W = 2600.0f, H = 664.0f;
    constexpr int keys = 35, lit = 30;                                      // 0-23 S M R, 24 CYCLE, 25-29 Transport, ab 30 ohne LED
    constexpr float glowRoom = 46.0f;                                       // so weit reicht das Leuchten um eine Taste
    inline float channelX (int ch) { return 905.0f + (float) ch * 221.7f; }    // Mitte von Regler und Fader

    inline juce::Rectangle<float> key (int i)
    {
        if (i < 24) { const float rowY[] = { 257.0f, 379.0f, 502.0f }; return { 770.0f + (float) (i % 8) * 221.7f, rowY[i / 8], 74.0f, 71.0f }; }
        if (i == 24) return { 83.0f, 392.0f, 98.0f, 44.0f };
        if (i >= 30) { const float bx[] = { 86.0f, 211.0f, 336.0f, 461.0f, 586.0f }, by[] = { 292.0f, 292.0f, 392.0f, 392.0f, 392.0f }; return { bx[i - 30], by[i - 30], 98.0f, 44.0f }; }
        return { 83.0f + (float) (i - 25) * 125.0f, 491.0f, 95.0f, 87.0f };
    }
    inline float corner (int i) { return i < 24 ? 15.0f : i == 24 || i >= 30 ? 22.0f : 17.0f; }

    inline void triangle (juce::Path& p, float cx, float cy, float w, float h, bool right) { const float d = right ? 0.5f : -0.5f; p.addTriangle (cx - w * d, cy - h * 0.5f, cx - w * d, cy + h * 0.5f, cx + w * d, cy); }
    inline void glyph (juce::Graphics& g, int i, juce::Colour c)
    {
        const auto r = key (i); const float x = r.getCentreX(), y = r.getCentreY(); g.setColour (c);
        if (i < 24 || i == 24 || i == 32)
        {
            const char* rows[] = { "S", "M", "R" };
            g.setFont (juce::FontOptions (i < 24 ? 40.0f : 23.0f, juce::Font::bold)); g.drawText (i < 24 ? rows[i / 8] : i == 24 ? "CYCLE" : "SET", r, juce::Justification::centred, false); return;
        }
        juce::Path p;
        if (i == 25 || i == 26) { const bool right = i == 26; triangle (p, x - 10.0f, y, 20.0f, 27.0f, right); triangle (p, x + 10.0f, y, 20.0f, 27.0f, right); }
        else if (i == 27) p.addRoundedRectangle (x - 13.0f, y - 13.0f, 26.0f, 26.0f, 3.0f);
        else if (i == 28) triangle (p, x + 2.0f, y, 27.0f, 31.0f, true);
        else if (i == 29) p.addEllipse (x - 15.0f, y - 15.0f, 30.0f, 30.0f);
        else triangle (p, x, y, 17.0f, 19.0f, i == 31 || i == 34);
        g.fillPath (p);
    }

    inline void shadow (juce::Graphics& g, juce::Rectangle<float> r, float round, juce::Colour c, float blur, float down)
    {
        // weicher Schatten aus vielen hauchduennen Schichten, in jeder Vergroesserung gleich
        constexpr int n = 14; for (int k = 0; k < n; ++k) { const float e = blur * (1.0f - (float) k / (float) n); g.setColour (c.withMultipliedAlpha (1.9f / (float) n * (1.0f - 0.55f * e / blur))); g.fillRoundedRectangle (r.expanded (e).translated (0, down), round + e); }
    }
    inline void fade (juce::Graphics& g, juce::uint32 a, float y0, juce::uint32 b, float y1) { g.setGradientFill (juce::ColourGradient (juce::Colour (a), 0, y0, juce::Colour (b), 0, y1, false)); }

    inline void drawKey (juce::Graphics& g, int i)
    {
        const auto r = key (i); const float c = corner (i);
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (r.expanded (5.0f).translated (0, 2.0f), c + 5.0f);      // Mulde im Gehaeuse
        fade (g, 0xff8d9099, r.getY(), 0xff5b5e66, r.getBottom()); g.fillRoundedRectangle (r, c);                                              // heller Rand wie am Geraet
        fade (g, 0xff3b3d44, r.getY(), 0xff25262b, r.getBottom()); g.fillRoundedRectangle (r.reduced (4.5f), c - 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f)); g.drawRoundedRectangle (r.reduced (5.5f), c - 5.0f, 1.6f);
        glyph (g, i, juce::Colour (0xffdfe1e6));
    }
    // dieselbe Taste, wenn ihre LED an ist (nur das, was dazukommt)
    inline void drawLit (juce::Graphics& g, int i)
    {
        const auto r = key (i); const float c = corner (i);
        shadow (g, r, c, juce::Colour (0xffff1e2d).withAlpha (0.30f), glowRoom - 6.0f, 0);
        fade (g, 0xffff8087, r.getY(), 0xffff2b38, r.getBottom()); g.fillRoundedRectangle (r, c);
        juce::ColourGradient in (juce::Colour (0xffff4a50), r.getCentreX(), r.getCentreY(), juce::Colour (0xffc90d1f), r.getX(), r.getY(), true); g.setGradientFill (in); g.fillRoundedRectangle (r.reduced (4.5f), c - 4.0f);
        glyph (g, i, juce::Colours::white);
    }

    inline void drawKnob (juce::Graphics& g, float x, float y)
    {
        auto disc = [&] (float rad, float dy = 0) { return juce::Rectangle<float> (x - rad, y - rad + dy, rad * 2, rad * 2); };
        g.setColour (juce::Colours::black.withAlpha (0.22f)); for (float e : { 14.0f, 10.0f, 6.0f }) g.fillEllipse (disc (56.0f + e, 7.0f));
        fade (g, 0xff17181b, y - 56, 0xff0a0a0c, y + 56); g.fillEllipse (disc (56.0f));
        for (int k = 0; k < 40; ++k)                                         // Riffelung
        {
            const float a = juce::MathConstants<float>::twoPi * (float) k / 40.0f, s = std::sin (a), c = std::cos (a);
            g.setColour (juce::Colours::white.withAlpha (0.05f + 0.09f * juce::jmax (0.0f, c))); g.drawLine (x + s * 47.0f, y - c * 47.0f, x + s * 54.0f, y - c * 54.0f, 2.6f);
        }
        fade (g, 0xff4a4c54, y - 44, 0xff1d1e22, y + 44); g.fillEllipse (disc (44.0f));
        fade (g, 0xff34363c, y - 39, 0xff26272c, y + 39); g.fillEllipse (disc (39.0f));
        g.setColour (juce::Colour (0xfff2f3f5)); g.fillRoundedRectangle (x - 2.8f, y - 37.0f, 5.6f, 27.0f, 2.8f);
    }
    inline void drawFader (juce::Graphics& g, float x)
    {
        // heller Streifen und Skala wie aufgedruckt
        fade (g, 0xffaaadb6, 190, 0xff74777f, 620); juce::Path band; band.addRoundedRectangle (x + 2.0f, 186.0f, 42.0f, 434.0f, 9.0f); g.fillPath (band);
        for (int k = 0; k <= 10; ++k)
        {
            const float y = 292.0f + (float) k * 24.4f; const bool big = k % 5 == 0;
            g.setColour (juce::Colour (0xffc9ccd4).withAlpha (big ? 0.9f : 0.55f)); g.fillRect (x - (big ? 42.0f : 32.0f), y - 1.5f, big ? 30.0f : 20.0f, 3.0f);
            g.setColour (juce::Colours::black.withAlpha (big ? 0.55f : 0.35f)); g.fillRect (x + 12.0f, y - 1.5f, big ? 30.0f : 20.0f, 3.0f);
        }
        g.setColour (juce::Colour (0xff3a3c43)); g.fillRoundedRectangle (x - 11.0f, 252.0f, 22.0f, 336.0f, 11.0f);
        fade (g, 0xff020203, 256, 0xff101114, 584); g.fillRoundedRectangle (x - 7.5f, 256.0f, 15.0f, 328.0f, 7.5f);

        const juce::Rectangle<float> cap (x - 36.0f, 452.0f, 72.0f, 148.0f);
        shadow (g, cap, 9.0f, juce::Colours::black.withAlpha (0.50f), 16.0f, 7.0f);
        fade (g, 0xff3d3f46, cap.getY(), 0xff121316, cap.getBottom()); g.fillRoundedRectangle (cap, 9.0f);
        fade (g, 0xff4b4e56, cap.getY(), 0xff2b2d32, cap.getY() + 42.0f); g.fillRoundedRectangle (cap.reduced (4.0f).withHeight (38.0f), 6.0f);
        fade (g, 0xff232428, cap.getBottom() - 42.0f, 0xff33353b, cap.getBottom()); g.fillRoundedRectangle (cap.reduced (4.0f).removeFromBottom (38.0f), 6.0f);
        for (int k = 0; k < 7; ++k) { const float y = cap.getCentreY() - 27.0f + (float) k * 9.0f; g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRect (cap.getX() + 5.0f, y, 62.0f, 4.0f); g.setColour (juce::Colours::white.withAlpha (0.10f)); g.fillRect (cap.getX() + 5.0f, y + 4.0f, 62.0f, 2.0f); }
        g.setColour (juce::Colour (0xfff2f3f5)); g.fillRoundedRectangle (cap.getX() + 5.0f, cap.getCentreY() - 2.0f, 62.0f, 5.0f, 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.13f)); g.drawRoundedRectangle (cap.reduced (0.8f), 8.5f, 1.6f);
    }

    inline void drawBody (juce::Graphics& g)
    {
        const juce::Rectangle<float> b (14.0f, 6.0f, W - 28.0f, H - 30.0f);
        shadow (g, b.reduced (6.0f), 44.0f, juce::Colours::black.withAlpha (0.42f), 18.0f, 6.0f);
        fade (g, 0xff4a4c54, b.getY(), 0xff101114, b.getBottom()); g.fillRoundedRectangle (b, 46.0f);                     // Kante
        fade (g, 0xff303238, b.getY(), 0xff1c1d21, b.getBottom()); g.fillRoundedRectangle (b.reduced (4.0f), 42.0f);      // Deckplatte
        { juce::ColourGradient s (juce::Colours::white.withAlpha (0.07f), b.getX() + 300.0f, b.getY(), juce::Colours::transparentWhite, b.getX() + 1100.0f, b.getBottom(), false); g.setGradientFill (s); g.fillRoundedRectangle (b.reduced (4.0f), 42.0f); }

        // Betriebsanzeige, Schriftzuege, Beschriftung
        shadow (g, { 62.0f, 66.0f, 58.0f, 20.0f }, 10.0f, juce::Colour (0xffcfe0ff).withAlpha (0.20f), 22.0f, 0); g.setColour (juce::Colour (0xfff4f8ff)); g.fillRoundedRectangle (62.0f, 66.0f, 58.0f, 20.0f, 10.0f);
        const juce::Colour ink (0xffe9eaee);
        g.setColour (ink); g.setFont (juce::FontOptions (48.0f).withStyle ("Heavy").withKerningFactor (0.02f)); g.drawText ("KORG", juce::Rectangle<float> (333.0f, 54.0f, 300.0f, 50.0f), juce::Justification::centredLeft, false);
        juce::Font thin (juce::FontOptions (66.0f, juce::Font::italic)), fat (juce::FontOptions (66.0f, juce::Font::bold | juce::Font::italic)); const float w1 = juce::GlyphArrangement::getStringWidth (thin, "nano");
        g.setFont (thin); g.drawText ("nano", juce::Rectangle<float> (124.0f, 144.0f, w1 + 20.0f, 70.0f), juce::Justification::centredLeft, false); g.setFont (fat); g.drawText ("KONTROL2", juce::Rectangle<float> (124.0f + w1, 144.0f, 500.0f, 70.0f), juce::Justification::centredLeft, false);
        g.setColour (ink.withAlpha (0.8f)); g.setFont (juce::FontOptions (25.0f, juce::Font::bold));
        g.drawText ("TRACK", juce::Rectangle<float> (86.0f, 250.0f, 223.0f, 28.0f), juce::Justification::centred, false); g.drawText ("MARKER", juce::Rectangle<float> (336.0f, 348.0f, 348.0f, 28.0f), juce::Justification::centred, false);
        g.setColour (ink.withAlpha (0.5f)); g.fillRect (336.0f, 361.0f, 108.0f, 3.0f); g.fillRect (576.0f, 361.0f, 108.0f, 3.0f);
        for (int ch = 0; ch < 8; ++ch) { drawFader (g, channelX (ch)); drawKnob (g, channelX (ch), 108.0f); }
        for (int i = 0; i < keys; ++i) drawKey (g, i);
    }

    // fertige Bilder fuer eine Groesse in Bildpunkten
    struct Picture
    {
        juce::Image body; std::array<juce::Image, (size_t) lit> on; std::array<juce::Point<int>, (size_t) lit> at; double made = -1.0e9;
        bool fits (int w, int h) const { return body.isValid() && body.getWidth() == w && body.getHeight() == h; }
        void make (int w, int h)
        {
            const auto t = juce::AffineTransform::scale ((float) w / W, (float) h / H);
            body = juce::Image (juce::Image::ARGB, w, h, true); { juce::Graphics g (body); g.addTransform (t); drawBody (g); }
            for (int i = 0; i < lit; ++i)
            {
                const auto r = key (i).expanded (glowRoom).transformedBy (t).getSmallestIntegerContainer(); at[(size_t) i] = r.getPosition();
                auto& im = on[(size_t) i]; im = juce::Image (juce::Image::ARGB, juce::jmax (1, r.getWidth()), juce::jmax (1, r.getHeight()), true); juce::Graphics g (im); g.addTransform (t.translated ((float) -r.getX(), (float) -r.getY())); drawLit (g, i);
            }
            made = juce::Time::getMillisecondCounterHiRes();
        }
    };
}
