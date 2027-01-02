#pragma once
#include <JuceHeader.h>
#include "Motion.h"

// Erscheinungsbild "Liquid Glass": hinter allem liegt ein ruhiger, weicher Farbverlauf, darauf durchscheinende Flaechen mit Lichtkante.
// Der Verlauf ist schon weich, deshalb sieht eine helle, durchscheinende Flaeche darauf wie Milchglas aus, ohne dass je Bild etwas
// unscharf gerechnet werden muss. Er wird einmal je Fenstergroesse berechnet und danach nur noch kopiert.
namespace Glass
{
    inline bool& on() { static bool b = false; return b; }

    struct Blob { float x, y, size, power, r, g, b; };
    constexpr float base[3] = { 0.050f, 0.046f, 0.078f };                  // 0xff0d0c14
    // Farbe an einer Stelle des Fensters (x, y von 0 bis 1). Oben dunkel, damit es an die Titelleiste anschliesst
    inline void colourAt (float x, float y, float aspect, float* out)
    {
        static constexpr Blob blobs[] = {
            { 0.02f, 0.30f, 0.46f, 0.52f, 0.89f, 0.02f, 0.42f },          // Pink aus dem Logo
            { 0.50f, 0.20f, 0.50f, 0.42f, 0.42f, 0.20f, 1.00f },          // Violett
            { 1.02f, 0.46f, 0.52f, 0.40f, 0.04f, 0.46f, 1.00f },          // Blau
            { 0.66f, 1.06f, 0.50f, 0.44f, 0.80f, 0.10f, 0.60f },          // Magenta
            { 0.16f, 1.04f, 0.42f, 0.34f, 0.00f, 0.60f, 0.76f } };        // Tuerkis
        for (int i = 0; i < 3; ++i) out[i] = base[i];
        const float top = juce::jlimit (0.0f, 1.0f, y / 0.16f), ease = 0.25f + 0.75f * top * top * (3.0f - 2.0f * top);
        for (auto& b : blobs)
        {
            const float dx = (x - b.x) * aspect / 1.5f, dy = y - b.y, a = b.power * ease * std::exp (-(dx * dx + dy * dy) / (b.size * b.size * 0.5f));
            const float c[3] = { b.r, b.g, b.b };
            for (int i = 0; i < 3; ++i) out[i] = 1.0f - (1.0f - out[i]) * (1.0f - c[i] * a * 0.62f);
        }
    }
    inline juce::Colour colourAt (float x, float y, float aspect = 1.5f) { float c[3]; colourAt (x, y, aspect, c); return juce::Colour::fromFloatRGBA (c[0], c[1], c[2], 1.0f); }

    // grobes Raster rechnen, weich auf Bildschirmgroesse bringen und ganz leicht koernen (sonst saehe man Streifen im Verlauf)
    inline juce::Image render (int w, int h)
    {
        w = juce::jlimit (1, 8000, w); h = juce::jlimit (1, 8000, h);
        constexpr int gw = 96, gh = 64; std::vector<float> grid ((size_t) ((gw + 1) * (gh + 1) * 3)); const float aspect = (float) w / (float) h;
        for (int y = 0; y <= gh; ++y) for (int x = 0; x <= gw; ++x) colourAt ((float) x / gw, (float) y / gh, aspect, &grid[(size_t) ((y * (gw + 1) + x) * 3)]);
        juce::Image img (juce::Image::ARGB, w, h, false);                   // RGB legt JUCE auf dem Mac ohnehin als ARGB an
        juce::Image::BitmapData d (img, juce::Image::BitmapData::writeOnly);
        std::vector<float> row ((size_t) ((gw + 2) * 3)); juce::uint32 seed = 0x9e3779b9u;
        for (int y = 0; y < h; ++y)
        {
            const float fy = (float) y * gh / (float) h; const int iy = juce::jmin (gh - 1, (int) fy); const float ty = fy - (float) iy;
            const float* a = &grid[(size_t) (iy * (gw + 1) * 3)]; const float* b = a + (gw + 1) * 3;
            for (int i = 0; i < (gw + 1) * 3; ++i) row[(size_t) i] = (a[i] + (b[i] - a[i]) * ty) * 255.0f;
            auto* p = d.getLinePointer (y); const float step = (float) gw / (float) w;
            for (int x = 0; x < w; ++x, p += d.pixelStride)
            {
                const float fx = (float) x * step; const int ix = juce::jmin (gw - 1, (int) fx) * 3; const float tx = fx - (float) (ix / 3);
                seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; const float grain = (float) (seed & 1023u) / 1023.0f;
                auto at = [&] (int i) { return (juce::uint8) juce::jlimit (0.0f, 255.0f, row[(size_t) (ix + i)] + (row[(size_t) (ix + 3 + i)] - row[(size_t) (ix + i)]) * tx + grain); };
                ((juce::PixelARGB*) p)->setARGB (255, at (0), at (1), at (2));
            }
        }
        return img;
    }

    // Der Verlauf gehoert zum Fenster, nicht zur Seite: jede Komponente zeigt genau ihren Ausschnitt davon
    struct Store { juce::Image image; bool waiting = false; };
    inline Store& store() { static Store s; return s; }
    inline void forget() { store().image = {}; }                          // beim Abschalten: Speicher frei
    inline void backdrop (juce::Graphics& g, const juce::Component& c, float alpha = 1.0f)
    {
        auto* top = c.getTopLevelComponent();
        const auto full = top == &c ? c.getLocalBounds().toFloat() : c.getLocalArea (top, top->getLocalBounds().toFloat());
        if (full.isEmpty()) return;
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        const int w = juce::jlimit (1, 8000, juce::roundToInt (full.getWidth() * scale)), h = juce::jlimit (1, 8000, juce::roundToInt (full.getHeight() * scale));
        auto& s = store(); auto fits = [&] { return s.image.isValid() && std::abs (s.image.getWidth() - w) < 2 && std::abs (s.image.getHeight() - h) < 2; };
        if (! fits())
        {
            if (s.image.isNull() || Motion::still (c)) s.image = render (w, h);
            else if (! s.waiting)                                          // Fenster wird gerade gezogen: so lange gestreckt zeigen, danach scharf
            {
                s.waiting = true;
                juce::Timer::callAfterDelay (160, [safe = juce::Component::SafePointer<juce::Component> (top)] { store().waiting = false; if (on()) { forget(); if (safe != nullptr) safe->repaint(); } });
            }
        }
        g.setOpacity (alpha);
        // Passt die Groesse, liegt Bildpunkt genau auf Bildpunkt: das ist zehnmal schneller als auch nur minimal gestreckt
        if (fits()) g.drawImageTransformed (s.image, juce::AffineTransform::scale (1.0f / scale).translated (std::round (full.getX() * scale) / scale, std::round (full.getY() * scale) / scale));
        else g.drawImageTransformed (s.image, juce::AffineTransform::scale (full.getWidth() / (float) s.image.getWidth(), full.getHeight() / (float) s.image.getHeight()).translated (full.getX(), full.getY()));
    }
    // Hintergrund einer Seite
    inline void page (juce::Graphics& g, const juce::Component& c, juce::Colour solid) { if (on()) backdrop (g, c); else g.fillAll (solid); }

    // Lichtkante: oben links hell, zur Seite fast weg, unten rechts noch einmal schwach
    inline void rim (juce::Graphics& g, juce::Rectangle<float> r, float radius, float power = 1.0f)
    {
        r = r.reduced (0.5f); if (r.getWidth() < 2.0f || r.getHeight() < 2.0f) return;
        if (r.getWidth() * r.getHeight() > 12000.0f)                       // grosse Flaechen: gleiches Bild mit einem Bruchteil der Rechenzeit
        {
            g.setColour (juce::Colours::white.withAlpha (juce::jmin (1.0f, 0.15f * power))); g.drawRoundedRectangle (r, juce::jmax (1.0f, radius - 0.5f), 1.0f);
            auto shine = [&] (float y, float from, float peak, float to, float a)
            {
                const float x0 = r.getX() + radius * 0.6f, w = r.getWidth() - radius * 1.2f; juce::ColourGradient c (juce::Colours::white.withAlpha (0.0f), x0 + w * from, 0, juce::Colours::white.withAlpha (0.0f), x0 + w * to, 0, false);
                c.addColour (peak, juce::Colours::white.withAlpha (juce::jmin (1.0f, a * power))); g.setGradientFill (c); g.fillRect (x0 + w * from, y, w * (to - from), 1.0f);
            };
            shine (r.getY() - 0.5f, 0.0f, 0.18f, 0.85f, 0.40f); shine (r.getBottom() - 0.5f, 0.35f, 0.8f, 1.0f, 0.18f);
            return;
        }
        const float lean = juce::jmin (r.getWidth(), r.getHeight() * 1.6f);
        juce::ColourGradient c (juce::Colours::white.withAlpha (juce::jmin (1.0f, 0.46f * power)), r.getX(), r.getY(), juce::Colours::white.withAlpha (juce::jmin (1.0f, 0.24f * power)), r.getX() + lean, r.getBottom(), false);
        c.addColour (0.35, juce::Colours::white.withAlpha (0.12f * power)); c.addColour (0.7, juce::Colours::white.withAlpha (0.07f * power));
        g.setGradientFill (c); g.drawRoundedRectangle (r, juce::jmax (1.0f, radius - 0.5f), 1.0f);
    }
    // Glasflaeche. tint: durchsichtig = farbloses Glas, sonst gefaerbt
    inline void fill (juce::Graphics& g, juce::Rectangle<float> r, float radius, float strength = 1.0f, juce::Colour tint = juce::Colours::white)
    {
        if (r.getWidth() * r.getHeight() > 12000.0f)                       // gross: ruhige Flaeche, nur oben faellt Licht darauf (ein Verlauf ueber alles kostet dreimal so viel)
        {
            g.setColour (tint.withMultipliedAlpha (0.072f * strength)); g.fillRoundedRectangle (r, radius);
            const float h = juce::jmin (44.0f, r.getHeight()); juce::Path top; top.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), h, radius, radius, true, true, false, false);
            g.setGradientFill (juce::ColourGradient (tint.withMultipliedAlpha (0.055f * strength), 0, r.getY(), tint.withMultipliedAlpha (0.0f), 0, r.getY() + h, false)); g.fillPath (top);
            return;
        }
        g.setGradientFill (juce::ColourGradient (tint.withMultipliedAlpha (0.125f * strength), 0, r.getY(), tint.withMultipliedAlpha (0.060f * strength), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, radius);
    }
    inline void sheet (juce::Graphics& g, juce::Rectangle<float> r, float radius, float strength = 1.0f) { fill (g, r, radius, strength); rim (g, r, radius, 0.75f); }
    // Karte: Glas oder die ruhige Flaeche der beiden anderen Erscheinungsbilder
    inline void panel (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour solid) { if (on()) { sheet (g, r, radius); return; } g.setColour (solid); g.fillRoundedRectangle (r, radius); }
    // Karte, die ueber anderem Inhalt liegt: darunter darf nichts durchscheinen
    inline void floating (juce::Graphics& g, const juce::Component& c, juce::Rectangle<float> r, float radius, juce::Colour solid)
    {
        if (on()) { juce::Graphics::ScopedSaveState keep (g); juce::Path p; p.addRoundedRectangle (r, radius); g.reduceClipRegion (p); backdrop (g, c); }
        panel (g, r, radius, solid);
    }
}
