#pragma once
#include <JuceHeader.h>
#include "KorgCore.h"

// KORG CUSTOM LAB - Stufe 3/4: Pixel-Designs (Startbildschirm, Grafiken, Animationen), Bild-Import,
// Paletten, Themes und visuelle Patches. Alles hier ist eine VIRTUELLE VORSCHAU bzw. EXPORT-RESSOURCE.
// Fuer keine Electribe ist ein Grafikformat in der Firmware belegt - daher gibt es keinen Geraete-Export.
namespace Korg
{
    // ------------------------------------------------------------------ Design (indizierte Pixel, mehrere Bilder)
    struct Design
    {
        int width = 128, height = 64;
        std::vector<juce::Colour> palette { juce::Colour (0xff000000), juce::Colour (0xffffffff) };
        struct Frame { std::vector<uint8_t> px; int durationMs = 100; };
        std::vector<Frame> frames;
        bool loop = true;
        juce::String name = "Startbildschirm";

        Design() { reset (128, 64); }
        void reset (int w, int h)
        {
            width = juce::jlimit (8, 512, w); height = juce::jlimit (8, 512, h);
            frames.assign (1, Frame { std::vector<uint8_t> ((size_t) (width * height), 0), 100 });
        }
        int numFrames() const { return (int) frames.size(); }
        uint8_t get (int f, int x, int y) const
        {
            if (f < 0 || f >= numFrames() || x < 0 || y < 0 || x >= width || y >= height) return 0;
            return frames[(size_t) f].px[(size_t) (y * width + x)];
        }
        void set (int f, int x, int y, uint8_t c)
        {
            if (f < 0 || f >= numFrames() || x < 0 || y < 0 || x >= width || y >= height) return;
            frames[(size_t) f].px[(size_t) (y * width + x)] = (uint8_t) juce::jmin ((int) c, (int) palette.size() - 1);
        }
        // Werkzeuge
        void line (int f, int x0, int y0, int x1, int y1, uint8_t c)
        {
            int dx = std::abs (x1 - x0), dy = -std::abs (y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
            for (int guard = 0; guard < 4096; ++guard)
            {
                set (f, x0, y0, c);
                if (x0 == x1 && y0 == y1) break;
                int e2 = 2 * err;
                if (e2 >= dy) { err += dy; x0 += sx; }
                if (e2 <= dx) { err += dx; y0 += sy; }
            }
        }
        void rect (int f, int x0, int y0, int x1, int y1, uint8_t c, bool filled)
        {
            if (x0 > x1) std::swap (x0, x1);
            if (y0 > y1) std::swap (y0, y1);
            for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x)
                if (filled || x == x0 || x == x1 || y == y0 || y == y1) set (f, x, y, c);
        }
        void fill (int f, int x, int y, uint8_t c)
        {
            auto target = get (f, x, y);
            if (target == c || x < 0 || y < 0 || x >= width || y >= height) return;
            std::vector<std::pair<int, int>> st { { x, y } };
            while (! st.empty())
            {
                auto [px, py] = st.back(); st.pop_back();
                if (px < 0 || py < 0 || px >= width || py >= height || get (f, px, py) != target) continue;
                set (f, px, py, c);
                st.push_back ({ px + 1, py }); st.push_back ({ px - 1, py }); st.push_back ({ px, py + 1 }); st.push_back ({ px, py - 1 });
            }
        }
        // Text als Pixel (Schrift wird gerastert, dann auf die Palette gesetzt)
        void text (int f, int x, int y, const juce::String& t, float size, uint8_t c, bool bold)
        {
            juce::Image img (juce::Image::ARGB, width, height, true);
            { juce::Graphics g (img); g.setColour (juce::Colours::white);
              g.setFont (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
              g.drawSingleLineText (t, x, y + (int) std::round (size * 0.8f)); }
            for (int yy = 0; yy < height; ++yy) for (int xx = 0; xx < width; ++xx)
                if (img.getPixelAt (xx, yy).getAlpha() > 110) set (f, xx, yy, c);
        }
        void clear (int f, uint8_t c = 0) { if (f >= 0 && f < numFrames()) std::fill (frames[(size_t) f].px.begin(), frames[(size_t) f].px.end(), c); }
        void invert (int f)
        {
            if (f < 0 || f >= numFrames()) return;
            int n = (int) palette.size();
            for (auto& p : frames[(size_t) f].px) p = (uint8_t) (n - 1 - juce::jmin ((int) p, n - 1));
        }
        // Bilder
        int addFrame (int after, bool copy)
        {
            after = juce::jlimit (-1, numFrames() - 1, after);
            Frame fr = copy && after >= 0 ? frames[(size_t) after] : Frame { std::vector<uint8_t> ((size_t) (width * height), 0), after >= 0 ? frames[(size_t) after].durationMs : 100 };
            frames.insert (frames.begin() + after + 1, fr);
            return after + 1;
        }
        bool removeFrame (int f) { if (numFrames() <= 1 || f < 0 || f >= numFrames()) return false; frames.erase (frames.begin() + f); return true; }
        bool moveFrame (int f, int to)
        {
            if (f < 0 || f >= numFrames() || to < 0 || to >= numFrames() || f == to) return false;
            auto fr = frames[(size_t) f]; frames.erase (frames.begin() + f); frames.insert (frames.begin() + to, fr); return true;
        }
        int totalMs() const { int t = 0; for (auto& f : frames) t += f.durationMs; return t; }
        int frameAt (int ms) const
        {
            int t = totalMs(); if (t <= 0) return 0;
            ms = loop ? ms % t : juce::jmin (ms, t - 1);
            for (int i = 0; i < numFrames(); ++i) { ms -= frames[(size_t) i].durationMs; if (ms < 0) return i; }
            return numFrames() - 1;
        }
        juce::Image render (int f, int scale = 1) const
        {
            scale = juce::jlimit (1, 16, scale);
            juce::Image img (juce::Image::ARGB, width * scale, height * scale, false);
            juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < height * scale; ++y) for (int x = 0; x < width * scale; ++x)
                bd.setPixelColour (x, y, palette[(size_t) juce::jmin ((int) get (f, x / scale, y / scale), (int) palette.size() - 1)]);
            return img;
        }
        int countColour (int f, uint8_t c) const { int n = 0; if (f >= 0 && f < numFrames()) for (auto p : frames[(size_t) f].px) n += p == c; return n; }

        // Speichern als JSON (Pixel als Hex pro Bild)
        juce::String toJson() const
        {
            auto o = std::make_unique<juce::DynamicObject>();
            o->setProperty ("format", "KORG CUSTOM LAB Design"); o->setProperty ("version", 1);
            o->setProperty ("name", name); o->setProperty ("width", width); o->setProperty ("height", height); o->setProperty ("loop", loop);
            o->setProperty ("status", "Virtuelle Vorschau / Export-Ressource - nicht fuer ein Geraet verifiziert");
            juce::Array<juce::var> pal; for (auto& c : palette) pal.add (c.toDisplayString (false));
            o->setProperty ("palette", pal);
            juce::Array<juce::var> fr;
            for (auto& f : frames)
            {
                auto fo = std::make_unique<juce::DynamicObject>();
                fo->setProperty ("ms", f.durationMs);
                fo->setProperty ("px", juce::String::toHexString (f.px.data(), (int) f.px.size(), 0));
                fr.add (juce::var (fo.release()));
            }
            o->setProperty ("frames", fr);
            return juce::JSON::toString (juce::var (o.release()), true);
        }
        static bool fromJson (const juce::String& json, Design& d)
        {
            auto v = juce::JSON::parse (json);
            if (v["format"].toString() != "KORG CUSTOM LAB Design") return false;
            Design n;
            n.width = juce::jlimit (8, 512, (int) v["width"]); n.height = juce::jlimit (8, 512, (int) v["height"]);
            n.loop = (bool) v["loop"]; n.name = v["name"].toString();
            n.palette.clear();
            if (auto* p = v["palette"].getArray()) for (auto& c : *p) if (n.palette.size() < 256) n.palette.push_back (juce::Colour::fromString ("ff" + c.toString()));
            if (n.palette.size() < 2) return false;
            n.frames.clear();
            if (auto* fr = v["frames"].getArray())
                for (auto& f : *fr)
                {
                    juce::MemoryBlock mb; mb.loadFromHexString (f["px"].toString());
                    if ((int) mb.getSize() != n.width * n.height) return false;
                    Frame frame; frame.durationMs = juce::jlimit (10, 10000, (int) f["ms"]);
                    auto* d8 = static_cast<const uint8_t*> (mb.getData());
                    frame.px.assign (d8, d8 + mb.getSize());
                    for (auto& px : frame.px) px = (uint8_t) juce::jmin ((int) px, (int) n.palette.size() - 1);
                    n.frames.push_back (std::move (frame));
                    if (n.frames.size() >= 256) break;
                }
            if (n.frames.empty()) return false;
            d = std::move (n);
            return true;
        }
    };

    // Rueckgaengig / Wiederholen (Schnappschuesse des Designs)
    struct History
    {
        std::vector<Design> undo, redo;
        void push (const Design& d) { undo.push_back (d); if (undo.size() > 60) undo.erase (undo.begin()); redo.clear(); }
        bool doUndo (Design& d) { if (undo.empty()) return false; redo.push_back (d); d = undo.back(); undo.pop_back(); return true; }
        bool doRedo (Design& d) { if (redo.empty()) return false; undo.push_back (d); d = redo.back(); redo.pop_back(); return true; }
    };

    // ------------------------------------------------------------------ Paletten
    struct PaletteInfo { const char* name; std::vector<juce::uint32> colours; };
    inline const std::vector<PaletteInfo>& palettes()
    {
        static const std::vector<PaletteInfo> p {
            { "Mono (Schwarz/Weiss)", { 0xff000000, 0xffffffff } },
            { "Mono Rot (LED-Look)", { 0xff120000, 0xffff2a1a } },
            { "Mono Blau (LCD-Look)", { 0xff0a1a3a, 0xff9fd8ff } },
            { "4 Graustufen", { 0xff000000, 0xff555555, 0xffaaaaaa, 0xffffffff } },
            { "OstlerTekker 8", { 0xff000000, 0xff1c1c1e, 0xffe4066c, 0xff8a0441, 0xff9e9ea4, 0xfff5f5f7, 0xff0a84ff, 0xffff9f0a } },
            { "16 Farben", { 0xff000000, 0xff1d2b53, 0xff7e2553, 0xff008751, 0xffab5236, 0xff5f574f, 0xffc2c3c7, 0xfffff1e8,
                             0xffff004d, 0xffffa300, 0xffffec27, 0xff00e436, 0xff29adff, 0xff83769c, 0xffff77a8, 0xffffccaa } } };
        return p;
    }
    // Palette wechseln: vorhandene Pixel werden auf die naechste neue Farbe umgerechnet
    inline void applyPalette (Design& d, const std::vector<juce::Colour>& pal)
    {
        if (pal.size() < 2) return;
        std::vector<uint8_t> map (d.palette.size());
        for (size_t i = 0; i < d.palette.size(); ++i)
        {
            int best = 0; float bd = 1e9f;
            for (size_t j = 0; j < pal.size(); ++j)
            {
                auto a = d.palette[i], b = pal[j];
                float dist = (float) juce::square (a.getRed() - b.getRed()) + (float) juce::square (a.getGreen() - b.getGreen()) + (float) juce::square (a.getBlue() - b.getBlue());
                // Helligkeitsreihenfolge erhalten (bei Mono-Paletten wichtiger als Farbton)
                dist += 3.0f * juce::square (a.getPerceivedBrightness() - b.getPerceivedBrightness()) * 65025.0f;
                if (dist < bd) { bd = dist; best = (int) j; }
            }
            map[i] = (uint8_t) best;
        }
        for (auto& f : d.frames) for (auto& p : f.px) p = map[juce::jmin ((size_t) p, map.size() - 1)];
        d.palette = pal;
    }

    // ------------------------------------------------------------------ Bild-Import (GraphicsConversionService)
    enum class Fit { fit, fill, stretch };
    // Bild auf die Designgroesse bringen (einpassen mit Rand / fuellen mit Zuschnitt / strecken) und
    // auf die Palette rechnen (optional mit Floyd-Steinberg-Dithering). Ergebnis in Bild f.
    inline void importImage (Design& d, int f, const juce::Image& src, Fit fit, bool dither, float brightness = 0.0f, float contrast = 1.0f)
    {
        if (! src.isValid() || f < 0 || f >= d.numFrames()) return;
        const int W = d.width, H = d.height;
        juce::Image canvas (juce::Image::ARGB, W, H, true);
        {
            juce::Graphics g (canvas);
            g.fillAll (d.palette[0]);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            auto sw = (float) src.getWidth(), sh = (float) src.getHeight();
            juce::Rectangle<float> dst (0, 0, (float) W, (float) H);
            if (fit != Fit::stretch)
            {
                float s = fit == Fit::fit ? juce::jmin (W / sw, H / sh) : juce::jmax (W / sw, H / sh);
                dst = juce::Rectangle<float> (sw * s, sh * s).withCentre ({ W * 0.5f, H * 0.5f });
            }
            g.drawImage (src, dst, juce::RectanglePlacement::stretchToFit);
        }
        std::vector<float> r ((size_t) (W * H)), gg ((size_t) (W * H)), b ((size_t) (W * H));
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x)
        {
            auto c = canvas.getPixelAt (x, y);
            auto adj = [&] (float v) { return juce::jlimit (0.0f, 255.0f, (v - 128.0f) * contrast + 128.0f + brightness * 255.0f); };
            size_t i = (size_t) (y * W + x);
            r[i] = adj (c.getRed()); gg[i] = adj (c.getGreen()); b[i] = adj (c.getBlue());
        }
        auto nearest = [&] (float rr, float g2, float bb)
        {
            int best = 0; float bd = 1e12f;
            for (size_t j = 0; j < d.palette.size(); ++j)
            {
                auto& p = d.palette[j];
                float dist = juce::square (rr - p.getRed()) * 0.30f + juce::square (g2 - p.getGreen()) * 0.59f + juce::square (bb - p.getBlue()) * 0.11f;
                if (dist < bd) { bd = dist; best = (int) j; }
            }
            return best;
        };
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x)
        {
            size_t i = (size_t) (y * W + x);
            int c = nearest (r[i], gg[i], b[i]);
            d.set (f, x, y, (uint8_t) c);
            if (! dither) continue;
            auto& p = d.palette[(size_t) c];
            float er = r[i] - p.getRed(), eg = gg[i] - p.getGreen(), eb = b[i] - p.getBlue();
            auto spread = [&] (int dx, int dy, float k)
            {
                int xx = x + dx, yy = y + dy;
                if (xx < 0 || xx >= W || yy >= H) return;
                size_t j = (size_t) (yy * W + xx);
                r[j] += er * k; gg[j] += eg * k; b[j] += eb * k;
            };
            spread (1, 0, 7 / 16.0f); spread (-1, 1, 3 / 16.0f); spread (0, 1, 5 / 16.0f); spread (1, 1, 1 / 16.0f);
        }
    }
    // Bilddatei laden (PNG, BMP, GIF = erstes Bild, JPEG); Groesse und Pixelzahl begrenzt
    inline juce::Image loadImageFile (const juce::File& f, juce::String* err = nullptr)
    {
        if (! f.existsAsFile() || f.getSize() > 32 * 1024 * 1024) { if (err) *err = u8 ("Datei fehlt oder größer als 32 MB"); return {}; }
        auto img = juce::ImageFileFormat::loadFrom (f);
        if (! img.isValid()) { if (err) *err = u8 ("Kein lesbares Bild (PNG, BMP, GIF, JPEG)"); return {}; }
        if ((juce::int64) img.getWidth() * img.getHeight() > 40'000'000) { if (err) *err = u8 ("Bild zu groß"); return {}; }
        return img;
    }

    // ------------------------------------------------------------------ Export (Design-Export, kein Geraete-Export)
    inline bool writePng (const juce::Image& img, const juce::File& f)
    {
        f.deleteFile();
        juce::FileOutputStream o (f);
        return o.openedOk() && juce::PNGImageFormat().writeImageToStream (img, o);
    }
    // PNG je Bild + Sprite-Sheet + Design-JSON + Info. Gibt Anzahl geschriebener Dateien zurueck.
    inline int exportDesign (const Design& d, const juce::File& folder, int scale = 1)
    {
        folder.createDirectory();
        int n = 0;
        auto base = safeName (d.name);
        for (int i = 0; i < d.numFrames(); ++i)
            n += writePng (d.render (i, scale), folder.getChildFile (base + "_" + juce::String (i + 1).paddedLeft ('0', 3) + ".png")) ? 1 : 0;
        if (d.numFrames() > 1)
        {
            juce::Image sheet (juce::Image::ARGB, d.width * scale * d.numFrames(), d.height * scale, true);
            { juce::Graphics g (sheet); for (int i = 0; i < d.numFrames(); ++i) g.drawImageAt (d.render (i, scale), i * d.width * scale, 0); }
            n += writePng (sheet, folder.getChildFile (base + "_spritesheet.png")) ? 1 : 0;
        }
        n += writeAtomic (folder.getChildFile (base + ".kldesign"), d.toJson()) ? 1 : 0;
        juce::String info;
        info << "KORG CUSTOM LAB - Design-Export\n" << "Name: " << d.name << "\n" << u8 ("Größe: ") << d.width << " x " << d.height << " Pixel, "
             << (int) d.palette.size() << " Farben, " << d.numFrames() << " Bild(er), " << d.totalMs() << " ms" << (d.loop ? ", Schleife" : "") << "\n\n"
             << u8 ("STATUS: Virtuelle Vorschau / Export-Ressource. Für keine Electribe ist ein Grafikformat der Firmware belegt.\n"
                    "Diese Dateien lassen sich NICHT direkt auf ein KORG-Gerät installieren.\n");
        n += writeAtomic (folder.getChildFile ("LIESMICH.txt"), info) ? 1 : 0;
        log ("Design exportiert: " + d.name + " -> " + folder.getFullPathName());
        return n;
    }

    // ------------------------------------------------------------------ Themes (ThemeService)
    struct LabTheme
    {
        juce::String name;
        juce::Colour body, panel, display, displayText, led, knob, label, accent;
        bool builtIn = false;
        juce::String toJson() const
        {
            auto o = std::make_unique<juce::DynamicObject>();
            o->setProperty ("format", "KORG CUSTOM LAB Theme"); o->setProperty ("version", 1); o->setProperty ("name", name);
            for (auto [k, c] : { std::pair<const char*, juce::Colour> { "body", body }, { "panel", panel }, { "display", display }, { "displayText", displayText },
                                 { "led", led }, { "knob", knob }, { "label", label }, { "accent", accent } })
                o->setProperty (k, c.toDisplayString (false));
            return juce::JSON::toString (juce::var (o.release()), true);
        }
        static bool fromJson (const juce::String& json, LabTheme& t)
        {
            auto v = juce::JSON::parse (json);
            if (v["format"].toString() != "KORG CUSTOM LAB Theme" || v["name"].toString().trim().isEmpty()) return false;
            auto col = [&] (const char* k, juce::Colour def) { auto s = v[k].toString(); return s.length() == 6 && s.containsOnly ("0123456789abcdefABCDEF") ? juce::Colour::fromString ("ff" + s) : def; };
            t.name = safeName (v["name"].toString());
            t.body = col ("body", juce::Colours::grey); t.panel = col ("panel", juce::Colours::darkgrey); t.display = col ("display", juce::Colours::black);
            t.displayText = col ("displayText", juce::Colours::white); t.led = col ("led", juce::Colours::red); t.knob = col ("knob", juce::Colours::black);
            t.label = col ("label", juce::Colours::white); t.accent = col ("accent", juce::Colours::orange);
            t.builtIn = false;
            return true;
        }
    };
    inline LabTheme makeTheme (const char* n, juce::uint32 body, juce::uint32 panel, juce::uint32 disp, juce::uint32 dt, juce::uint32 led, juce::uint32 knob, juce::uint32 label, juce::uint32 acc)
    {
        return { u8 (n), juce::Colour (body), juce::Colour (panel), juce::Colour (disp), juce::Colour (dt), juce::Colour (led), juce::Colour (knob), juce::Colour (label), juce::Colour (acc), true };
    }
    inline const std::vector<LabTheme>& builtInThemes()
    {
        static const std::vector<LabTheme> t {
            makeTheme ("Classic Electribe", 0, 0, 0, 0, 0, 0, 0, 0),                       // Platzhalter: Original je Geraet
            makeTheme ("Cyber Blue",       0xff0b1f3a, 0xff12284a, 0xff02060d, 0xff36d6ff, 0xff36d6ff, 0xff0a0f18, 0xffbfe9ff, 0xff36d6ff),
            makeTheme ("Dark Red",         0xff3a0408, 0xff250306, 0xff0a0000, 0xffff3b30, 0xffff2a1a, 0xff120202, 0xffffd0cc, 0xffe4066c),
            makeTheme ("Vintage Green",    0xff2f3b2a, 0xff1f281c, 0xff0e1a0c, 0xff7dff6b, 0xff7dff6b, 0xff141a12, 0xffe3f0d0, 0xffb6d36a),
            makeTheme ("Purple Night",     0xff241536, 0xff1a0f28, 0xff07030d, 0xffc58bff, 0xffbf5af2, 0xff0f0918, 0xffe9d9ff, 0xffbf5af2),
            makeTheme ("Industrial Black", 0xff151515, 0xff0c0c0c, 0xff000000, 0xffff9f0a, 0xffff9f0a, 0xff1f1f1f, 0xff9e9ea4, 0xffff9f0a) };
        return t;
    }
    // Original-Farben je Geraet (schematisch, angelehnt an die Gehaeusefarbe: ESX rot, EMX blau, electribe sampler rot, electribe blau)
    inline LabTheme originalTheme (const juce::String& device)
    {
        bool red = device.startsWith ("esx") || device == "electribe2_sampler";
        bool sd = device.endsWith ("_sd");
        auto body = red ? juce::Colour (sd ? 0xffa3121a : 0xffb3141c) : juce::Colour (sd ? 0xff1d4f9c : 0xff2361b8);
        return { u8 ("Classic Electribe"), body, body.darker (0.35f), juce::Colour (0xff1a0a06), juce::Colour (0xffff4a2a),
                 juce::Colour (0xffff3020), juce::Colour (0xff1b1b1d), juce::Colour (0xfff2f2f2), juce::Colour (0xffffffff), true };
    }
    inline juce::File themesDir() { return dir ("Themes"); }
    inline std::vector<LabTheme> userThemes()
    {
        std::vector<LabTheme> r;
        for (auto& f : themesDir().findChildFiles (juce::File::findFiles, false, "*.kltheme"))
            if (LabTheme t; LabTheme::fromJson (f.loadFileAsString(), t)) r.push_back (t);
        std::sort (r.begin(), r.end(), [] (auto& a, auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });
        return r;
    }
    inline juce::File themeFile (const juce::String& name) { return themesDir().getChildFile (safeName (name) + ".kltheme"); }
    inline juce::String uniqueThemeName (const juce::String& base)
    {
        auto n = safeName (base);
        bool taken = true;
        for (int i = 2; taken; ++i)
        {
            taken = themeFile (n).existsAsFile();
            for (auto& b : builtInThemes()) taken |= b.name.equalsIgnoreCase (n);
            if (taken) n = safeName (base) + " " + juce::String (i);
        }
        return n;
    }
    inline bool saveTheme (LabTheme t) { t.name = safeName (t.name); return writeAtomic (themeFile (t.name), t.toJson()); }
    inline bool deleteTheme (const juce::String& name) { auto f = themeFile (name); return f.existsAsFile() && (f.moveToTrash() || f.deleteFile()); }
    inline bool renameTheme (const juce::String& from, const juce::String& to)
    {
        LabTheme t;
        if (! LabTheme::fromJson (themeFile (from).loadFileAsString(), t)) return false;
        t.name = uniqueThemeName (to);
        if (! saveTheme (t)) return false;
        return deleteTheme (from);
    }
    inline juce::String importTheme (const juce::File& f, LabTheme* out = nullptr)
    {
        if (f.getSize() > 64 * 1024) return u8 ("Datei zu groß für ein Theme");
        LabTheme t;
        if (! LabTheme::fromJson (f.loadFileAsString(), t)) return u8 ("Kein gültiges KORG-CUSTOM-LAB-Theme");
        t.name = uniqueThemeName (t.name);
        if (! saveTheme (t)) return "Speichern fehlgeschlagen";
        if (out) *out = t;
        return {};
    }

    // ------------------------------------------------------------------ Visuelle Patches (PatchService)
    // Ein Patch buendelt ein visuelles Projekt (Theme + Design). Er aendert KEINE Firmware.
    struct Patch
    {
        juce::String id, device, firmware, description, author, category = "Visual";
        juce::String themeJson, designJson, sha256;
        juce::Time created;
        juce::File file;
        juce::String compatibility() const { return u8 ("Nur virtuelle Vorschau im KORG CUSTOM LAB – keine Geräte-Installation"); }
        juce::String verification() const { return u8 ("Nicht auf Hardware geprüft (kein Firmware-Format belegt)"); }
        juce::String reversibility() const { return u8 ("Vollständig umkehrbar – verändert weder Gerät noch Firmware"); }
        juce::String contentHash() const { return juce::SHA256 ((themeJson + "\n" + designJson).toUTF8()).toHexString().toLowerCase(); }
    };
    inline juce::File patchesDir() { return dir ("Patches"); }
    inline juce::String patchToJson (const Patch& p)
    {
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty ("format", "KORG CUSTOM LAB Patch"); o->setProperty ("version", 1);
        o->setProperty ("id", p.id); o->setProperty ("device", p.device); o->setProperty ("firmware", p.firmware);
        o->setProperty ("description", p.description); o->setProperty ("author", p.author); o->setProperty ("category", p.category);
        o->setProperty ("compatibility", p.compatibility()); o->setProperty ("verification", p.verification()); o->setProperty ("reversibility", p.reversibility());
        o->setProperty ("created", p.created.toISO8601 (true));
        o->setProperty ("theme", p.themeJson); o->setProperty ("design", p.designJson);
        o->setProperty ("sha256", p.contentHash());
        return juce::JSON::toString (juce::var (o.release()), true);
    }
    inline bool patchFromJson (const juce::String& json, Patch& p)
    {
        auto v = juce::JSON::parse (json);
        if (v["format"].toString() != "KORG CUSTOM LAB Patch" || profile (v["device"].toString()) == nullptr) return false;
        p.id = v["id"].toString().retainCharacters ("ABCDEFabcdef0123456789-"); p.device = v["device"].toString(); p.firmware = v["firmware"].toString();
        p.description = v["description"].toString().substring (0, 500); p.author = v["author"].toString().substring (0, 80);
        p.themeJson = v["theme"].toString(); p.designJson = v["design"].toString(); p.sha256 = v["sha256"].toString();
        p.created = juce::Time::fromISO8601 (v["created"].toString());
        return p.id.isNotEmpty();
    }
    inline bool patchIntact (const Patch& p) { return p.sha256.isNotEmpty() && p.sha256 == p.contentHash(); }
    inline Patch createPatch (const juce::String& device, const juce::String& firmware, const juce::String& description, const juce::String& author,
                              const LabTheme& theme, const Design& design)
    {
        Patch p;
        p.id = juce::Uuid().toDashedString();
        p.device = device; p.firmware = firmware; p.description = description.substring (0, 500); p.author = author.substring (0, 80);
        p.themeJson = theme.toJson(); p.designJson = design.toJson(); p.created = juce::Time::getCurrentTime();
        p.sha256 = p.contentHash();
        p.file = patchesDir().getChildFile (p.id + ".klpatch");
        writeAtomic (p.file, patchToJson (p));
        log ("Visueller Patch angelegt: " + p.id + " (" + device + ")");
        return p;
    }
    inline std::vector<Patch> listPatches()
    {
        std::vector<Patch> r;
        for (auto& f : patchesDir().findChildFiles (juce::File::findFiles, false, "*.klpatch"))
            if (f.getSize() < 8 * 1024 * 1024)
                if (Patch p; patchFromJson (f.loadFileAsString(), p)) { p.file = f; r.push_back (p); }
        std::sort (r.begin(), r.end(), [] (auto& a, auto& b) { return a.created > b.created; });
        return r;
    }
    inline juce::String importPatch (const juce::File& f, Patch* out = nullptr)
    {
        if (f.getSize() > 8 * 1024 * 1024) return u8 ("Datei zu groß");
        Patch p;
        if (! patchFromJson (f.loadFileAsString(), p)) return u8 ("Kein gültiger KORG-CUSTOM-LAB-Patch");
        if (! patchIntact (p)) return u8 ("Prüfsumme stimmt nicht – Patch beschädigt oder verändert");
        p.file = patchesDir().getChildFile (p.id + ".klpatch");
        if (p.file.existsAsFile()) return "Patch ist schon vorhanden";
        writeAtomic (p.file, patchToJson (p));
        log ("Patch importiert: " + p.id);
        if (out) *out = p;
        return {};
    }
}
