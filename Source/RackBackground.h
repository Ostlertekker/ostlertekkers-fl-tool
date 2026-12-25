#pragma once
#include <JuceHeader.h>
#include <cmath>
#include <vector>
#include "AppSettings.h"
#include "Platform.h"

// Eigenes Bild hinter den Elementen des Channel Racks.
//
// FL Studio kennt dafuer keine Schnittstelle: In Themes gibt es keinen Eintrag fuer ein Rack-Bild, die Rack-Flaeche ist
// eine feste Farbe im Programm. FL selbst wird hier NICHT veraendert (keine Dateien, kein Eingriff in den Prozess).
// Stattdessen: Das FL-Fenster wird gelesen, das Rack am Raster seiner Step-Tasten erkannt und das Bild nur auf die Pixel
// gelegt, die genau die leere Hintergrundfarbe haben. Tasten, Namen, Regler und Steps bleiben frei, dadurch sieht es aus,
// als laege das Bild dahinter. Klicks gehen durch die Ebene hindurch zu FL.
namespace RackBg
{
    struct Pixels { const juce::uint8* data = nullptr; int w = 0, h = 0, stride = 0; };        // BGRA, 8 Bit

    struct Rack
    {
        bool found = false;
        juce::Rectangle<int> area;               // in Pixeln der Aufnahme
        juce::uint8 b = 0, g = 0, r = 0;         // Hintergrundfarbe
    };

    inline int diff (const juce::uint8* p, int b, int g, int r)
    {
        return juce::jmax (std::abs (p[0] - b), std::abs (p[1] - g), std::abs (p[2] - r));
    }

    // Channel Rack finden: Step-Tasten stehen in festem Abstand (16 Punkte, dazwischen ~5 Punkte leer).
    // scale = Pixel pro Punkt der Aufnahme (Retina: 2). FLs eigene Skalierung wird aus dem Raster erkannt.
    inline Rack detect (const Pixels& px, float scale)
    {
        Rack out;
        if (px.data == nullptr || px.w < 100 || px.h < 60 || scale <= 0.0f) return out;
        constexpr int tol = 6;
        struct Hit { int y, x0, x1; float pitch; juce::uint8 b, g, r; };
        std::vector<Hit> hits;
        const int stepY = juce::jmax (1, juce::roundToInt (3 * scale));
        struct Run { int a, e; juce::uint8 b, g, r; };
        std::vector<Run> runs;
        for (int y = 0; y < px.h; y += stepY)
        {
            const auto* row = px.data + (size_t) y * px.stride;
            runs.clear();
            for (int x = 0; x < px.w;)
            {
                const auto* p = row + x * 4;
                int e = x + 1;
                while (e < px.w && diff (row + e * 4, p[0], p[1], p[2]) <= tol) ++e;
                const float len = (e - x) / scale;
                if (len >= 2.5f && len <= 14.0f) runs.push_back ({ x, e, p[0], p[1], p[2] });
                x = e;
            }
            // laengste Kette gleichfarbiger Luecken mit gleichem Abstand
            Hit best { y, 0, 0, 0, 0, 0, 0 }; int bestCount = 0;
            for (size_t i = 0; i < runs.size(); ++i)
            {
                int count = 1; float pitch = 0; size_t last = i;
                for (size_t j = i + 1; j < runs.size(); ++j)
                {
                    const auto& c = runs[j]; const auto& f = runs[i];
                    const float d = (float) (c.a - runs[last].a);
                    if (d > 40 * scale) break;
                    const juce::uint8 col[3] = { c.b, c.g, c.r };
                    if (diff (col, f.b, f.g, f.r) > tol) continue;
                    if (pitch == 0)
                    {
                        const float ratio = (float) (c.e - c.a) / d;
                        if (d < 11 * scale) continue;
                        if (ratio < 0.18f || ratio > 0.45f) break;
                        pitch = d;
                    }
                    else if (d < pitch - 1.5f) continue;
                    else if (d > pitch + 1.5f) break;
                    last = j; ++count;
                }
                if (count > bestCount && pitch > 0)
                {
                    bestCount = count;
                    best = { y, runs[i].a, runs[last].e, (float) (runs[last].a - runs[i].a) / (float) (count - 1), runs[i].b, runs[i].g, runs[i].r };
                }
                if (count > 1 && count >= bestCount) i = last;      // Teilketten nicht nochmal pruefen
            }
            if (bestCount >= 11) hits.push_back (best);
        }
        // groesste Gruppe mit gleichem Raster und gleicher Farbe
        size_t bestVotes = 0; Hit ref {};
        auto same = [&] (const Hit& a, const Hit& b)
        {
            const juce::uint8 col[3] = { a.b, a.g, a.r };
            const float phase = std::fmod (std::abs ((float) (a.x0 - b.x0)), b.pitch);
            return std::abs (a.pitch - b.pitch) < 0.35f && diff (col, b.b, b.g, b.r) <= tol
                   && (phase < 0.3f * b.pitch || phase > 0.7f * b.pitch);
        };
        for (auto& h : hits) { size_t v = 0; for (auto& o : hits) v += same (o, h) ? 1 : 0; if (v > bestVotes) { bestVotes = v; ref = h; } }
        if (bestVotes < 4) return out;
        const float k = ref.pitch / 16.0f;                          // Pixel pro FL-Punkt
        int gx0 = px.w, gx1 = 0, top = px.h, bottom = 0;
        std::vector<int> rows;
        for (auto& h : hits)
            if (same (h, ref)) { gx0 = juce::jmin (gx0, h.x0); gx1 = juce::jmax (gx1, h.x1); top = juce::jmin (top, h.y); bottom = juce::jmax (bottom, h.y); rows.push_back (h.y); }
        gx0 = juce::jmax (0, gx0 - juce::roundToInt (11 * k)); gx1 = juce::jmin (px.w, gx1 + juce::roundToInt (11 * k));
        auto isBg = [&] (int x, int y) { return diff (px.data + (size_t) y * px.stride + x * 4, ref.b, ref.g, ref.r) <= tol; };

        // leere Zeilen zwischen den Kanaelen: so weit reicht die Rack-Flaeche nach links und rechts
        std::vector<int> ls, rs;
        const int spanTop = top, spanBottom = juce::jmin (px.h - 1, bottom + juce::roundToInt (8 * k));
        for (int y = spanTop; y <= spanBottom && ls.size() < 40; y += juce::jmax (1, juce::roundToInt (2 * k)))
        {
            bool empty = true;
            for (int x = gx0; x < gx1 && empty; x += juce::jmax (1, juce::roundToInt (3 * k))) empty = isBg (x, y);
            if (! empty) continue;
            int l = gx0, r = gx1 - 1;
            while (l > 0 && isBg (l - 1, y)) --l;
            while (r < px.w - 1 && isBg (r + 1, y)) ++r;
            ls.push_back (l); rs.push_back (r + 1);
        }
        if (ls.empty()) return out;
        std::sort (ls.begin(), ls.end()); std::sort (rs.begin(), rs.end());
        int left = ls[ls.size() / 10], right = rs[rs.size() - 1 - rs.size() / 10];                   // Namen sind hoeher als Steps: nur die ganz leeren Zeilen zaehlen
        // Ist die Umgebung genauso gefaerbt wie das Rack, begrenzt der letzte sichtbare Inhalt die Flaeche
        int cl = gx0, cr = gx1;
        for (int y : rows)
        {
            for (int x = gx0, blank = 0; x > left && blank < 60 * k; --x) { if (isBg (x, y)) ++blank; else { blank = 0; cl = juce::jmin (cl, x); } }
            for (int x = gx1, blank = 0; x < right && blank < 60 * k; ++x) { if (isBg (x, y)) ++blank; else { blank = 0; cr = juce::jmax (cr, x); } }
        }
        left = juce::jmax (left, cl - juce::roundToInt (9 * k));
        right = juce::jmin (right, cr + juce::roundToInt (64 * k));
        // nach unten: leere Flaeche unter dem letzten Kanal
        std::vector<int> bs;
        for (int x = gx0 + juce::roundToInt (13.5f * k); x < gx1; x += juce::roundToInt (ref.pitch * 4))
        {
            int y = bottom;
            const int limit = juce::jmin (px.h, bottom + juce::roundToInt (400 * k));
            while (y < limit && isBg (x, y)) ++y;
            bs.push_back (y);
        }
        if (! bs.empty()) { std::sort (bs.begin(), bs.end()); bottom = juce::jmax (bottom, bs[bs.size() / 2]); }
        top = juce::jmax (0, top - juce::roundToInt (33 * k));      // Titelzeile des Racks
        out.area = juce::Rectangle<int>::leftTopRightBottom (left, top, right, juce::jmin (px.h, bottom));
        out.b = ref.b; out.g = ref.g; out.r = ref.r;
        out.found = out.area.getWidth() > 100 * k && out.area.getHeight() > 30 * k;
        return out;
    }

    // Wie stark das Bild an jedem Pixel sichtbar sein darf: 255 = leerer Hintergrund, 0 = Bedienelement
    inline void makeMask (const Pixels& px, const Rack& rack, std::vector<juce::uint8>& mask)
    {
        const int w = rack.area.getWidth(), h = rack.area.getHeight();
        mask.resize ((size_t) w * h);
        juce::uint8 lut[256];
        for (int d = 0; d < 256; ++d) lut[d] = (juce::uint8) (d <= 3 ? 255 : d >= 14 ? 0 : 255 * (14 - d) / 11);
        for (int y = 0; y < h; ++y)
        {
            const auto* p = px.data + (size_t) (y + rack.area.getY()) * px.stride + rack.area.getX() * 4;
            auto* m = mask.data() + (size_t) y * w;
            for (int x = 0; x < w; ++x, p += 4) m[x] = lut[juce::jmin (255, diff (p, rack.b, rack.g, rack.r))];
        }
    }

    // Bild ohne Verzerrung in die Flaeche einpassen: 100 % = fuellt das Rack ganz aus, Position 0..1 (0.5 = Mitte)
    inline juce::Rectangle<float> placement (int imgW, int imgH, float w, float h, float size, float px, float py)
    {
        if (imgW <= 0 || imgH <= 0) return {};
        const float s = juce::jmax (w / (float) imgW, h / (float) imgH) * size;
        const float dw = imgW * s, dh = imgH * s;
        return { (w - dw) * px, (h - dh) * py, dw, dh };
    }
    inline juce::Image renderArt (const juce::Image& picture, int w, int h, const RackBackgroundSettings& s)
    {
        juce::Image art (juce::Image::ARGB, juce::jmax (1, w), juce::jmax (1, h), true);
        if (! picture.isValid()) return art;
        juce::Graphics g (art);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (picture, placement (picture.getWidth(), picture.getHeight(), (float) w, (float) h, s.size, s.posX, s.posY), juce::RectanglePlacement::stretchToFit);
        return art;
    }
    inline juce::Image compose (const juce::Image& art, const std::vector<juce::uint8>& mask, float opacity)
    {
        const int w = art.getWidth(), h = art.getHeight();
        juce::Image out (juce::Image::ARGB, w, h, true);
        if (mask.size() != (size_t) w * h) return out;
        const int op = juce::roundToInt (juce::jlimit (0.0f, 1.0f, opacity) * 256.0f);
        juce::Image::BitmapData a (art, juce::Image::BitmapData::readOnly), o (out, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y)
        {
            const auto* s = a.getLinePointer (y); auto* d = o.getLinePointer (y); const auto* m = mask.data() + (size_t) y * w;
            for (int x = 0; x < w; ++x, s += a.pixelStride, d += o.pixelStride)
            {
                const int f = (m[x] * op) >> 8;                     // vormultipliziert: alle vier Kanaele gleich skalieren
                for (int c = 0; c < 4; ++c) d[c] = (juce::uint8) ((s[c] * f + 127) / 255);
            }
        }
        return out;
    }

    // ---- gespeichertes Bild (Kopie im Ordner des FL Tools, das Original darf danach verschoben werden)
    inline juce::File folder()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("OstlerTekkers FL Tool").getChildFile ("ChannelRack");
    }
    inline bool importImage (const juce::File& source, RackBackgroundSettings& s)
    {
        if (! source.hasFileExtension ("png;jpg;jpeg") || ! juce::ImageFileFormat::loadFrom (source).isValid()) return false;
        auto dir = folder(); dir.createDirectory();
        auto target = dir.getChildFile ("bild_" + juce::String::toHexString (juce::Time::currentTimeMillis()) + source.getFileExtension().toLowerCase());
        if (! source.copyFileTo (target)) return false;
        const auto old = s.image;
        s.image = target; s.imageName = source.getFileName();
        if (old != target && old.isAChildOf (dir)) old.deleteFile();
        return true;
    }
    inline void removeImage (RackBackgroundSettings& s)
    {
        if (s.image.isAChildOf (folder())) s.image.deleteFile();
        s.image = juce::File(); s.imageName.clear(); s.on = false;
    }

    enum class State { off, noImage, needsPermission, waitingForFL, rackNotVisible, active, unsupported };

    // Durchsichtiges, klick-durchlaessiges Fenster genau ueber dem Rack
    class Layer : public juce::Component
    {
    public:
        Layer()
        {
            setOpaque (false);
            setInterceptsMouseClicks (false, false);
            addToDesktop (juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowIgnoresMouseClicks | juce::ComponentPeer::windowIsSemiTransparent);
            setAlwaysOnTop (true);
            Platform::makeOverlayWindow (*this);
        }
        void paint (juce::Graphics& g) override
        {
            for (auto& c : covers) g.excludeClipRegion (c - getPosition());       // Fenster, die vor FL liegen, bleiben frei
            g.drawImage (picture, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
        }
        void setPicture (juce::Image i) { picture = std::move (i); repaint(); }
        void setCovers (const std::vector<juce::Rectangle<int>>& c) { if (c != covers) { covers = c; repaint(); } }
    private:
        juce::Image picture;
        std::vector<juce::Rectangle<int>> covers;
    };

    // Laeuft im Hintergrund mit, solange das FL Tool offen (oder versteckt) ist
    class Controller : private juce::Timer, private juce::AsyncUpdater
    {
    public:
        explicit Controller (AppSettings& s) : app (s) { startTimer (1000); }
        ~Controller() override { stopTimer(); stopCapture(); cancelPendingUpdate(); }

        void settingsChanged() { artDirty = true; timerCallback(); if (layer != nullptr && layer->isVisible()) triggerAsyncUpdate(); }
        State getState() const { return state; }

    private:
        struct Frame { Rack rack; std::vector<juce::uint8> mask; };

        void timerCallback() override
        {
            const auto& s = app.rackBackground;
            if (! Platform::windowCaptureSupported()) { idle (State::unsupported, 5000); return; }
            if (! s.on)                               { idle (State::off, 1000); return; }
            if (! s.image.existsAsFile())             { idle (State::noImage, 1000); return; }
            host = Platform::findFLMainWindow();
            if (! host.found)                         { idle (State::waitingForFL, 1000); return; }
            if (! Platform::screenCaptureAllowed())   { idle (State::needsPermission, 2000); return; }
            if (capture != nullptr && ! capture->alive())               // macOS hat die Aufnahme beendet (z. B. Ruhezustand)
            {
                if (juce::Time::getMillisecondCounter() - startedAt < 3000) { state = State::rackNotVisible; return; }
                stopCapture();
            }
            if (capture == nullptr || captureId != host.windowId || captureSize != juce::Point<int> (host.bounds.getWidth(), host.bounds.getHeight()))
                startCapture();
            place();
            if (getTimerInterval() != 80) startTimer (80);
        }
        void idle (State st, int ms)
        {
            state = st; stopCapture();
            layer.reset(); picture = {}; pictureFile = juce::File(); art = {};
            if (getTimerInterval() != ms) startTimer (ms);
        }
        void startCapture()
        {
            stopCapture();
            captureId = host.windowId; startedAt = juce::Time::getMillisecondCounter();
            captureSize = { host.bounds.getWidth(), host.bounds.getHeight() };
            capture = Platform::captureWindow (captureId, captureSize.x, captureSize.y, 10,
                [this] (const juce::uint8* data, int w, int h, int stride, float scale) { frameArrived ({ data, w, h, stride }, scale); });
        }
        void stopCapture()
        {
            capture.reset();                                          // wartet, bis kein Rueckruf mehr laeuft
            const juce::ScopedLock sl (lock);
            latest = {}; hasFrame = false;
        }
        // Aufnahme-Thread: nur wenn sich im FL-Fenster etwas geaendert hat
        void frameArrived (const Pixels& px, float scale)
        {
            Frame f; f.rack = detect (px, scale);
            if (f.rack.found) makeMask (px, f.rack, f.mask);
            const juce::ScopedLock sl (lock);
            if (hasFrame && frameScale == scale && latest.rack.found == f.rack.found && latest.rack.area == f.rack.area && latest.mask == f.mask) return;
            latest = std::move (f); frameScale = scale; hasFrame = true;
            triggerAsyncUpdate();
        }
        void handleAsyncUpdate() override
        {
            const auto& s = app.rackBackground;
            if (capture == nullptr) return;
            if (pictureFile != s.image) { picture = juce::ImageFileFormat::loadFrom (s.image); pictureFile = s.image; artDirty = true; }
            juce::Image shown; float sc = 1.0f; juce::Rectangle<int> a;
            {
                const juce::ScopedLock sl (lock);
                if (! hasFrame) return;
                if (latest.rack.found)
                {
                    a = latest.rack.area; sc = frameScale;
                    if (artDirty || art.getWidth() != a.getWidth() || art.getHeight() != a.getHeight())
                    { art = renderArt (picture, a.getWidth(), a.getHeight(), s); artDirty = false; }
                    shown = compose (art, latest.mask, 1.0f - s.transparency);
                }
            }
            rackInWindow = a.toFloat() / sc;
            if (shown.isValid())
            {
                if (layer == nullptr) layer = std::make_unique<Layer>();
                layer->setPicture (shown);
            }
            place();
        }
        void place()
        {
            const bool show = ! rackInWindow.isEmpty() && layer != nullptr;
            state = show ? State::active : State::rackNotVisible;
            if (layer == nullptr) return;
            if (show)
            {
                auto b = (rackInWindow + host.bounds.getPosition().toFloat()).toNearestInt();
                if (layer->getBounds() != b) layer->setBounds (b);
                layer->setCovers (host.covers);
            }
            if (layer->isVisible() != show) layer->setVisible (show);
        }

        AppSettings& app;
        State state = State::off;
        Platform::FLMainWindow host;
        std::unique_ptr<Platform::WindowCapture> capture;
        juce::uint32 captureId = 0, startedAt = 0; juce::Point<int> captureSize;
        juce::CriticalSection lock;
        Frame latest; bool hasFrame = false; float frameScale = 1.0f;
        juce::Rectangle<float> rackInWindow;
        juce::Image picture, art; juce::File pictureFile; bool artDirty = true;
        std::unique_ptr<Layer> layer;
    };
}
