#pragma once
#include <JuceHeader.h>
#include <cmath>
#include <vector>
#include <deque>

// Eigenes Bild als Fenster-Anhaenger: alles lokal, ohne Dienste aus dem Netz.
//  1. Freistellen: PNG mit Transparenz -> Transparenz wird uebernommen. Sonst wird der Hintergrund
//     vom Bildrand aus erkannt (Farbe des Randes, Flutfuellung mit Toleranz) und entfernt.
//  2. Der Anhaenger hat die Umrissform des Motivs - kein Rahmen. Er bekommt nur Tiefe wie ein
//     echter Acryl-/Emaille-Anhaenger: Seitenkante, leichte Kantenschattierung, Glanz, Schatten.
//  3. Aufgehaengt wird er an der vorhandenen Kugelkette ueber einen kleinen Bieglring
//     (durch ein Loch im Motiv oder - wenn oben kein Platz ist - eine Metall-Oese an der Oberkante).
namespace CharmImage
{
    enum class Mode { Alpha, Removed, Whole, Kept };       // Kept: Nutzer will den Hintergrund behalten

    struct Cutout
    {
        juce::Image image;          // ARGB, freigestellt und zugeschnitten
        Mode mode = Mode::Whole;
        float foreground = 1.0f;    // Anteil des Motivs an der Bildflaeche (vor dem Zuschnitt)
    };

    inline juce::String describe (Mode m, bool en)
    {
        switch (m)
        {
            case Mode::Alpha:   return en ? "Transparency taken from the PNG" : juce::String::fromUTF8 ("Transparenz aus der PNG übernommen");
            case Mode::Removed: return en ? "Background removed automatically" : juce::String::fromUTF8 ("Hintergrund automatisch entfernt");
            case Mode::Kept:    return en ? "Picture with its background" : juce::String ("Bild mit Hintergrund");
            default:            return en ? "No plain background found - whole picture used" : juce::String::fromUTF8 ("Kein einfarbiger Hintergrund erkannt – ganzes Bild verwendet");
        }
    }

    // ------------------------------------------------------------------ Hilfen
    struct Rgb { float r, g, b; };
    inline float dist (Rgb a, Rgb b) { const float dr = a.r - b.r, dg = a.g - b.g, db = a.b - b.b; return std::sqrt (dr * dr * 0.30f + dg * dg * 0.59f + db * db * 0.11f) * 1.6f; }

    // separierbarer Kastenfilter (zweimal = fast Gauss)
    inline void boxBlur (std::vector<float>& v, int w, int h, int r)
    {
        if (r <= 0 || w <= 0 || h <= 0) return;
        std::vector<float> t (v.size());
        for (int pass = 0; pass < 2; ++pass)
        {
            for (int y = 0; y < h; ++y)
            {
                double acc = 0; const float* row = &v[(size_t) y * w];
                for (int x = -r; x <= r; ++x) acc += row[juce::jlimit (0, w - 1, x)];
                for (int x = 0; x < w; ++x)
                {
                    t[(size_t) y * w + x] = (float) (acc / (2 * r + 1));
                    acc += row[juce::jmin (w - 1, x + r + 1)] - row[juce::jmax (0, x - r)];
                }
            }
            for (int x = 0; x < w; ++x)
            {
                double acc = 0;
                for (int y = -r; y <= r; ++y) acc += t[(size_t) juce::jlimit (0, h - 1, y) * w + x];
                for (int y = 0; y < h; ++y)
                {
                    v[(size_t) y * w + x] = (float) (acc / (2 * r + 1));
                    acc += t[(size_t) juce::jmin (h - 1, y + r + 1) * w + x] - t[(size_t) juce::jmax (0, y - r) * w + x];
                }
            }
        }
    }

    inline juce::Image toArgb (const juce::Image& src, int maxSide)
    {
        if (! src.isValid()) return {};
        auto img = src.convertedToFormat (juce::Image::ARGB);
        const int big = juce::jmax (img.getWidth(), img.getHeight());
        if (big > maxSide)
        {
            const float k = (float) maxSide / (float) big;
            img = img.rescaled (juce::jmax (1, juce::roundToInt (img.getWidth() * k)), juce::jmax (1, juce::roundToInt (img.getHeight() * k)), juce::Graphics::highResamplingQuality);
        }
        img.duplicateIfShared();
        return img;
    }

    // ------------------------------------------------------------------ 1. Freistellen
    inline Cutout cutout (const juce::Image& source, int maxSide = 420, bool removeBackground = true)
    {
        Cutout out;
        auto img = toArgb (source, maxSide);
        if (! img.isValid()) return out;
        const int w = img.getWidth(), h = img.getHeight();
        const size_t n = (size_t) w * h;
        std::vector<float> alpha (n);
        std::vector<Rgb> col (n);
        {
            juce::Image::BitmapData bd (img, juce::Image::BitmapData::readOnly);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    auto c = bd.getPixelColour (x, y);
                    alpha[(size_t) y * w + x] = c.getFloatAlpha();
                    col[(size_t) y * w + x] = { (float) c.getRed(), (float) c.getGreen(), (float) c.getBlue() };
                }
        }
        // Hat das Bild schon echte Transparenz?
        size_t clear = 0; for (float a : alpha) if (a < 0.5f) ++clear;
        std::vector<float> mask (n, 1.0f);
        if (clear > n / 50)
        {
            mask = alpha;
            out.mode = Mode::Alpha;
        }
        else if (! removeBackground)
            out.mode = Mode::Kept;
        else
        {
            // Randfarbe: Median aller Randpixel
            std::vector<Rgb> border;
            for (int x = 0; x < w; ++x) { border.push_back (col[(size_t) x]); border.push_back (col[(size_t) (h - 1) * w + x]); }
            for (int y = 1; y < h - 1; ++y) { border.push_back (col[(size_t) y * w]); border.push_back (col[(size_t) y * w + w - 1]); }
            auto median = [&] (int ch)
            {
                std::vector<float> v; v.reserve (border.size());
                for (auto& c : border) v.push_back (ch == 0 ? c.r : ch == 1 ? c.g : c.b);
                std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
                return v[v.size() / 2];
            };
            const Rgb bg { median (0), median (1), median (2) };
            std::vector<float> bd; for (auto& c : border) bd.push_back (dist (c, bg));
            std::sort (bd.begin(), bd.end());
            const float spread = bd[(size_t) (bd.size() * 0.85)];
            const float tol = juce::jlimit (22.0f, 85.0f, spread * 1.5f + 20.0f);
            size_t borderBg = 0; for (float d : bd) if (d < tol) ++borderBg;
            if (borderBg > border.size() * 6 / 10)        // der Rand ist ueberwiegend eine Hintergrundfarbe
            {
                // Flutfuellung vom Rand: Nachbarn gehoeren zum Hintergrund, wenn sie der Randfarbe aehneln
                // und sich zum Nachbarn nur sanft aendern (Verlaeufe im Hintergrund gehen mit, Motivkanten nicht)
                std::vector<uint8_t> isBg (n, 0);
                std::deque<int> q;
                auto seed = [&] (int i) { if (! isBg[(size_t) i] && dist (col[(size_t) i], bg) < tol) { isBg[(size_t) i] = 1; q.push_back (i); } };
                for (int x = 0; x < w; ++x) { seed (x); seed ((h - 1) * w + x); }
                for (int y = 0; y < h; ++y) { seed (y * w); seed (y * w + w - 1); }
                while (! q.empty())
                {
                    const int i = q.front(); q.pop_front();
                    const int x = i % w, y = i / w;
                    const int nb[4] = { x > 0 ? i - 1 : -1, x < w - 1 ? i + 1 : -1, y > 0 ? i - w : -1, y < h - 1 ? i + w : -1 };
                    for (int j : nb)
                        if (j >= 0 && ! isBg[(size_t) j] && dist (col[(size_t) j], bg) < tol * 1.35f && dist (col[(size_t) j], col[(size_t) i]) < tol * 0.55f)
                        { isBg[(size_t) j] = 1; q.push_back (j); }
                }
                for (size_t i = 0; i < n; ++i) mask[i] = isBg[i] ? 0.0f : 1.0f;
                out.mode = Mode::Removed;
            }
        }
        // nur das Motiv behalten: Reste/Krümel des alten Hintergrunds fallen weg, Schrift und Einzelteile bleiben
        // (bei echter PNG-Transparenz wird nichts weggenommen - die hat der Nutzer so gewollt)
        if (out.mode == Mode::Removed)
        {
            std::vector<int> label (n, -1); std::vector<size_t> sizes;
            for (size_t s = 0; s < n; ++s)
            {
                if (mask[s] < 0.5f || label[s] >= 0) continue;
                const int id = (int) sizes.size(); size_t cnt = 0;
                std::vector<int> st { (int) s }; label[s] = id;
                while (! st.empty())
                {
                    const int i = st.back(); st.pop_back(); ++cnt;
                    const int x = i % w, y = i / w;
                    for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx)
                    {
                        const int xx = x + dx, yy = y + dy;
                        if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
                        const size_t j = (size_t) yy * w + xx;
                        if (mask[j] >= 0.5f && label[j] < 0) { label[j] = id; st.push_back ((int) j); }
                    }
                }
                sizes.push_back (cnt);
            }
            size_t biggest = 0; for (auto c : sizes) biggest = juce::jmax (biggest, c);
            for (size_t i = 0; i < n; ++i)
                if (label[i] >= 0 && sizes[(size_t) label[i]] < juce::jmax (n * 15 / 10000, biggest / 100)) mask[i] = 0.0f;
                else if (label[i] < 0 && out.mode == Mode::Removed) mask[i] = 0.0f;
            out.foreground = (float) biggest / (float) n;
            if (biggest < n / 100 || (out.mode == Mode::Removed && biggest > n * 97 / 100))
            {   // nichts Brauchbares erkannt -> ganzes Bild
                std::fill (mask.begin(), mask.end(), 1.0f); out.mode = Mode::Whole; out.foreground = 1.0f;
            }
        }
        // weiche Kante (kein harter Treppenrand, kein Saum der alten Hintergrundfarbe)
        if (out.mode == Mode::Removed)
        {
            auto soft = mask; boxBlur (soft, w, h, 1);
            for (size_t i = 0; i < n; ++i) mask[i] = juce::jlimit (0.0f, 1.0f, (soft[i] - 0.3f) / 0.6f);
        }
        // Zuschneiden auf das Motiv
        int x0 = w, y0 = h, x1 = -1, y1 = -1;
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
            if (mask[(size_t) y * w + x] > 0.05f) { x0 = juce::jmin (x0, x); y0 = juce::jmin (y0, y); x1 = juce::jmax (x1, x); y1 = juce::jmax (y1, y); }
        if (x1 < x0) { x0 = 0; y0 = 0; x1 = w - 1; y1 = h - 1; std::fill (mask.begin(), mask.end(), 1.0f); out.mode = Mode::Whole; }
        const int cw = x1 - x0 + 1, chh = y1 - y0 + 1;
        juce::Image res (juce::Image::ARGB, cw, chh, true);
        {
            juce::Image::BitmapData wd (res, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < chh; ++y) for (int x = 0; x < cw; ++x)
            {
                const size_t i = (size_t) (y + y0) * w + (x + x0);
                const auto& c = col[i];
                wd.setPixelColour (x, y, juce::Colour ((juce::uint8) c.r, (juce::uint8) c.g, (juce::uint8) c.b, juce::jlimit (0.0f, 1.0f, mask[i])));
            }
        }
        // Ganzes Bild: weich gerundete Ecken, damit es wie ein Anhaenger wirkt (die Form bleibt das Bild selbst)
        if (out.mode == Mode::Whole || out.mode == Mode::Kept)
        {
            juce::Image m (juce::Image::ARGB, cw, chh, true);
            { juce::Graphics g (m); g.setColour (juce::Colours::white); g.fillRoundedRectangle (0, 0, (float) cw, (float) chh, juce::jmin (cw, chh) * 0.12f); }
            juce::Image::BitmapData md (m, juce::Image::BitmapData::readOnly);
            juce::Image::BitmapData rd (res, juce::Image::BitmapData::readWrite);
            for (int y = 0; y < chh; ++y) for (int x = 0; x < cw; ++x)
                rd.setPixelColour (x, y, rd.getPixelColour (x, y).withAlpha (md.getPixelColour (x, y).getFloatAlpha()));
        }
        out.image = res;
        return out;
    }

    // ------------------------------------------------------------------ 2. Anhaenger bauen
    struct Pendant
    {
        static constexpr float pxPerUnit = 3.0f;     // Aufloesung der fertigen Grafik (scharf bis ~2,4x Zoom)
        static constexpr float maxUnits = 80.0f;     // laengste Seite in Anhaenger-Einheiten (Becher: ~94 hoch)
        juce::Image art, shadow;                     // fertige Grafik + weicher Schatten (gleich gross)
        juce::Point<float> hook;                     // Aufhaengepunkt in art-Pixeln
        bool hole = true;                            // true: Loch im Motiv, false: Oese an der Oberkante
        int pad = 0;                                 // Rand um das Motiv in art-Pixeln (fuer Seitenkante/Schatten)
        bool isValid() const { return art.isValid(); }
    };

    inline Pendant makePendant (const juce::Image& cut)
    {
        Pendant p;
        if (! cut.isValid() || cut.getWidth() < 2 || cut.getHeight() < 2) return p;
        const float k = Pendant::maxUnits * Pendant::pxPerUnit / (float) juce::jmax (cut.getWidth(), cut.getHeight());
        const int mw = juce::jmax (2, juce::roundToInt (cut.getWidth() * k)), mh = juce::jmax (2, juce::roundToInt (cut.getHeight() * k));
        auto motif = cut.rescaled (mw, mh, juce::Graphics::highResamplingQuality).convertedToFormat (juce::Image::ARGB);
        const int pad = juce::roundToInt (8 * Pendant::pxPerUnit);
        const int W = mw + pad * 2, H = mh + pad * 2;
        p.pad = pad;
        const size_t n = (size_t) W * H;
        std::vector<float> a (n, 0.0f);
        std::vector<juce::Colour> c (n, juce::Colours::transparentBlack);
        {
            juce::Image::BitmapData bd (motif, juce::Image::BitmapData::readOnly);
            for (int y = 0; y < mh; ++y) for (int x = 0; x < mw; ++x)
            {
                auto px = bd.getPixelColour (x, y);
                a[(size_t) (y + pad) * W + x + pad] = px.getFloatAlpha();
                c[(size_t) (y + pad) * W + x + pad] = px;
            }
        }
        // Kantennaehe: weichgezeichnete Deckkraft (1 = tief im Motiv, < 1 = nahe am Rand)
        auto b = a; boxBlur (b, W, H, juce::roundToInt (1.4f * Pendant::pxPerUnit));
        // Seitenkante (Dicke): Umriss leicht nach rechts unten versetzt, dunkle Fassung der Motivfarben
        const int ox = juce::roundToInt (1.0f * Pendant::pxPerUnit), oy = juce::roundToInt (1.8f * Pendant::pxPerUnit);
        juce::Image art (juce::Image::ARGB, W, H, true);
        {
            juce::Image::BitmapData wd (art, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x)
            {
                const size_t i = (size_t) y * W + x;
                // Seitenkante darunter
                juce::Colour side = juce::Colours::transparentBlack;
                for (int s = 1; s <= 3; ++s)
                {
                    const int sx = x - ox * s / 3, sy = y - oy * s / 3;
                    if (sx < 0 || sy < 0) continue;
                    const size_t j = (size_t) sy * W + sx;
                    if (a[j] > side.getFloatAlpha())
                        side = c[j].withMultipliedBrightness (0.38f).withMultipliedSaturation (0.8f).withAlpha (a[j]);
                }
                // Vorderseite: Kante etwas dunkler, oben-links Lichtkante, unten-rechts Schattenkante
                juce::Colour front = c[i];
                const float al = a[i];
                if (al > 0.0f)
                {
                    const float edge = juce::jlimit (0.0f, 1.0f, (1.0f - b[i]) * 2.2f);
                    const float gx = (b[(size_t) y * W + juce::jmin (W - 1, x + 1)] - b[(size_t) y * W + juce::jmax (0, x - 1)]);
                    const float gy = (b[(size_t) juce::jmin (H - 1, y + 1) * W + x] - b[(size_t) juce::jmax (0, y - 1) * W + x]);
                    const float facing = juce::jlimit (-1.0f, 1.0f, (gx + gy) * 6.0f);      // > 0: Kante zeigt nach oben links
                    float r = front.getFloatRed(), g = front.getFloatGreen(), bl = front.getFloatBlue();
                    const float dark = 1.0f - 0.22f * edge;
                    r *= dark; g *= dark; bl *= dark;
                    const float lift = juce::jmax (0.0f, facing) * edge * 0.45f, drop = juce::jmax (0.0f, -facing) * edge * 0.25f;
                    r = r + (1.0f - r) * lift - r * drop; g = g + (1.0f - g) * lift - g * drop; bl = bl + (1.0f - bl) * lift - bl * drop;
                    // Glanz: sanfter heller Streifen schraeg ueber das obere Drittel
                    const float u = ((float) x / W + (float) y / H);
                    const float gloss = 0.10f * std::exp (-std::pow ((u - 0.55f) / 0.16f, 2.0f));
                    r += (1.0f - r) * gloss; g += (1.0f - g) * gloss; bl += (1.0f - bl) * gloss;
                    front = juce::Colour::fromFloatRGBA (r, g, bl, al);
                }
                wd.setPixelColour (x, y, side.getFloatAlpha() > 0.0f ? side.overlaidWith (front) : front);
            }
        }
        // Schatten: weichgezeichnete Silhouette
        std::vector<float> sh = a; boxBlur (sh, W, H, juce::roundToInt (2.5f * Pendant::pxPerUnit));
        juce::Image shadow (juce::Image::ARGB, W, H, true);
        {
            juce::Image::BitmapData wd (shadow, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x)
                wd.setPixelColour (x, y, juce::Colours::black.withAlpha (juce::jlimit (0.0f, 1.0f, sh[(size_t) y * W + x])));
        }
        // Aufhaengepunkt: ueber dem Schwerpunkt, so haengt das Motiv gerade
        double sx = 0, sw = 0;
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) { const float v = a[(size_t) y * W + x]; sx += v * x; sw += v; }
        const int cx = sw > 0 ? (int) std::round (sx / sw) : W / 2;
        int best = -1, bestY = H;
        for (int x = juce::jmax (0, cx - (int) (3 * Pendant::pxPerUnit)); x <= juce::jmin (W - 1, cx + (int) (3 * Pendant::pxPerUnit)); ++x)
            for (int y = 0; y < H; ++y)
                if (a[(size_t) y * W + x] > 0.5f) { if (y < bestY || (y == bestY && std::abs (x - cx) < std::abs (best - cx))) { bestY = y; best = x; } break; }
        if (best < 0)
        {   // ueber dem Schwerpunkt ist nichts: naechste Spalte mit Motiv
            for (int d = 0; d < W && best < 0; ++d)
                for (int x : { cx - d, cx + d })
                    if (x >= 0 && x < W)
                        for (int y = 0; y < H; ++y) if (a[(size_t) y * W + x] > 0.5f) { best = x; bestY = y; break; }
            if (best < 0) { best = W / 2; bestY = pad; }
        }
        // Loch moeglich? Ein Kreis von 2 Einheiten muss rundum im Motiv liegen (hoechstens 6 Einheiten unter der Oberkante)
        const float rHole = 2.2f * Pendant::pxPerUnit;
        auto fits = [&] (float hx, float hy)
        {
            for (int k2 = 0; k2 < 24; ++k2)
            {
                const float ang = k2 * juce::MathConstants<float>::twoPi / 24.0f;
                for (float rr : { rHole * 0.5f, rHole + 1.2f * Pendant::pxPerUnit })
                {
                    const int px = juce::roundToInt (hx + std::cos (ang) * rr), py = juce::roundToInt (hy + std::sin (ang) * rr);
                    if (px < 0 || py < 0 || px >= W || py >= H || a[(size_t) py * W + px] < 0.6f) return false;
                }
            }
            return true;
        };
        p.hole = false;
        p.hook = { (float) best, (float) bestY };
        for (float dy = rHole + 1.4f * Pendant::pxPerUnit; dy <= 7.0f * Pendant::pxPerUnit; dy += 0.5f * Pendant::pxPerUnit)
            if (fits ((float) best, (float) bestY + dy)) { p.hole = true; p.hook = { (float) best, (float) bestY + dy }; break; }
        p.art = art; p.shadow = shadow;
        return p;
    }

    // ------------------------------------------------------------------ 3. Speichern / Laden
    inline juce::File folder()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("OstlerTekkers FL Tool").getChildFile ("Anhaenger");
    }
    inline juce::File originalFile() { return folder().getChildFile ("original.png"); }
    // Bild freistellen und als PNG (mit Transparenz) ablegen. Das Original bleibt unangetastet.
    inline juce::File importImage (const juce::File& source, Mode& mode, juce::String& error, bool removeBackground = true)
    {
        auto src = juce::ImageFileFormat::loadFrom (source);
        if (! src.isValid()) { error = juce::String::fromUTF8 ("Bild konnte nicht gelesen werden (JPG oder PNG)."); return {}; }
        auto cut = cutout (src, 420, removeBackground);
        if (! cut.image.isValid()) { error = juce::String::fromUTF8 ("Bild konnte nicht verarbeitet werden."); return {}; }
        mode = cut.mode;
        auto dir = folder(); dir.createDirectory();
        juce::MemoryOutputStream mem; juce::PNGImageFormat().writeImageToStream (cut.image, mem);
        const auto hash = juce::String::toHexString ((juce::int64) juce::DefaultHashFunctions::generateHash (juce::String::toHexString (mem.getData(), (int) mem.getDataSize(), 0), 0x7fffffff));
        auto f = dir.getChildFile ("motiv_" + hash + ".png");
        if (! f.replaceWithData (mem.getData(), mem.getDataSize())) { error = juce::String::fromUTF8 ("Konnte nicht speichern: ") + f.getFullPathName(); return {}; }
        // die Modus-Info (fuer die Anzeige) daneben merken
        f.withFileExtension ("txt").replaceWithText (cut.mode == Mode::Alpha ? "alpha" : cut.mode == Mode::Removed ? "removed" : cut.mode == Mode::Kept ? "kept" : "whole");
        // das Bild mit Hintergrund dazu merken (verkleinert), damit "Hintergrund entfernen" jederzeit umschaltbar ist
        if (source != originalFile())
        {
            juce::MemoryOutputStream o; juce::PNGImageFormat().writeImageToStream (toArgb (src, 840), o);
            originalFile().replaceWithData (o.getData(), o.getDataSize());
        }
        // alte Motive aufraeumen (nur in unserem eigenen Ordner)
        for (auto& old : dir.findChildFiles (juce::File::findFiles, false, "motiv_*"))
            if (old.getFileNameWithoutExtension() != f.getFileNameWithoutExtension()) old.deleteFile();
        return f;
    }
    inline Mode storedMode (const juce::File& png)
    {
        auto t = png.withFileExtension ("txt").loadFileAsString().trim();
        return t == "alpha" ? Mode::Alpha : t == "removed" ? Mode::Removed : t == "kept" ? Mode::Kept : Mode::Whole;
    }
    inline Pendant loadPendant (const juce::File& png)
    {
        if (! png.existsAsFile()) return {};
        auto img = juce::ImageFileFormat::loadFrom (png);
        return img.isValid() ? makePendant (img.convertedToFormat (juce::Image::ARGB)) : Pendant {};
    }
}
