#pragma once
#include <JuceHeader.h>
#include "FLTheme.h"
#include "HoloFx.h"
#include "Theme.h"
#include "Text.h"

// Theme-Generator: Galerie des Theme-Packs (mit Live-Animation beim Drueberfahren), Zufalls-Themes
// und eine abspielende Vorschau des FL-Bootlogos.
namespace ThemeGen
{
    // ---------------------------------------------------------------- Zufalls-Theme
    // Harmonische Farben (Komplementaer, Analog oder Triade) auf dunklem Grund, zufaelliger Effekt + Bootlogo
    inline FLTheme random (juce::int64 seed)
    {
        juce::Random r (seed);
        FLTheme t = FLTheme::preset (0);
        float h = r.nextFloat();
        int scheme = r.nextInt (3);
        float h2 = scheme == 0 ? h + 0.5f : scheme == 1 ? h + 0.08f + r.nextFloat() * 0.06f : h + 0.333f;
        h2 -= std::floor (h2);
        auto col = [] (float hue, float sat, float bri) { return juce::Colour::fromHSV (hue - std::floor (hue), sat, bri, 1.0f); };
        t.selected = t.mute = t.stepEven = col (h, 0.85f + r.nextFloat() * 0.15f, 1.0f);
        t.highlight = t.option = t.stepOdd = col (h2, 0.6f + r.nextFloat() * 0.4f, 1.0f);
        t.textColour = col (h, 0.06f, 0.97f);
        for (int i = 0; i < 6; ++i)
        {
            float k = (float) i / 5.0f;
            t.meters[i] = col (h + (h2 - h) * k, 0.9f - 0.5f * k * k, 0.25f + 0.75f * std::sqrt (k));
            t.waveColours[i] = col (h + (h2 - h) * k, 0.85f - 0.6f * k, 0.45f + 0.55f * k);
        }
        auto grid = col (h, 0.4f, 0.05f);
        for (auto* g : { &t.pianoRoll, &t.playlist, &t.eventEditor }) { g->back = grid; g->custom = true; }
        t.hue = juce::roundToInt ((h - 0.5f) * 120.0f);
        t.saturation = -40 - r.nextInt (60);
        t.lightness = -85 - r.nextInt (35);
        t.contrast = 20 + r.nextInt (30);
        t.text = 10;
        t.backgroundSource = FLTheme::firstEffectSource + r.nextInt (HoloFx::effectCount);
        t.fxThemeColours = r.nextBool();
        t.fxSpeed = juce::jlimit (0.25f, 3.0f, 0.6f + r.nextFloat());
        t.flSplashOn = true;
        t.bootSource = 0;
        t.bootStyle = r.nextInt (FLTheme::bootStyleCount);
        t.bootBackdrop = true;
        t.name = "OT Zufall " + juce::String (100 + r.nextInt (900));
        return t;
    }

    // Uebernimmt ein Theme, behaelt aber die eigenen Dateien des Nutzers (Bilder, Video, Link, Bootlogo-Bild/Text)
    inline void applyKeepingFiles (FLTheme& target, FLTheme fresh)
    {
        fresh.backgroundImage = target.backgroundImage;
        fresh.backgroundMediaFile = target.backgroundMediaFile;
        fresh.backgroundLink = target.backgroundLink;
        fresh.flSplashImage = target.flSplashImage;
        fresh.bootText = target.bootText;
        fresh.bootCutout = target.bootCutout;
        if (target.flSplashOn && target.bootSource == 2 && target.flSplashImage.existsAsFile())      // eigenes Bild bleibt auch mit neuem Theme das Bootlogo
        { fresh.flSplashOn = true; fresh.bootSource = 2; fresh.bootBackdrop = target.bootBackdrop; }
        target = fresh;
    }

    // ---------------------------------------------------------------- Galerie
    class Gallery : public juce::Component, private juce::Timer
    {
    public:
        explicit Gallery (std::function<void (int)> picked) : onPick (std::move (picked))
        {
            names = FLTheme::presetNames();
            thumbs.resize ((size_t) names.size());
            showGroup (0);
            setSize (600, 300);
            startTimerHz (30);
        }

        // Das Theme-Pack in drei Gruppen, damit nie alle Karten auf einmal da sind
        static juce::StringArray groupNames() { return { "Schlicht", "Animiert", "Holo" }; }
        int groupOf (int i) const { return i < 6 ? 0 : names[i].startsWith (juce::String::fromUTF8 ("◆")) ? 2 : 1; }
        void showGroup (int g) { shown.clear(); for (int i = 0; i < names.size(); ++i) if (groupOf (i) == g) shown.push_back (i); setHover (-1); repaint(); }
        const std::vector<int>& visible() const { return shown; }

        std::function<void()> onWidthChanged;
        int lastWidth = -1;
        static constexpr int cardW = 142, cardH = 104, gap = 10;

        int columnsFor (int w) const { return juce::jmax (1, (w + gap) / (cardW + gap)); }
        int heightFor (int w) const
        {
            int rows = ((int) shown.size() + columnsFor (w) - 1) / columnsFor (w);
            return rows * (cardH + gap);
        }

        void resized() override { if (getWidth() != lastWidth) { lastWidth = getWidth(); if (onWidthChanged) juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<Gallery> (this)] { if (sp && sp->onWidthChanged) sp->onWidthChanged(); }); } }
        void setSelected (int i) { selected = i; repaint(); }
        int getSelected() const { return selected; }
        int count() const { return names.size(); }
        bool allThumbsReady() const { for (auto& t : thumbs) if (! t.isValid()) return false; return true; }

        juce::Rectangle<int> cardRect (int i) const
        {
            auto it = std::find (shown.begin(), shown.end(), i);
            if (it == shown.end()) return {};
            const int k = (int) (it - shown.begin()), cols = columnsFor (getWidth());
            const int w = juce::jmax (cardW, (getWidth() - (cols - 1) * gap) / cols);      // Karten fuellen die Breite
            return { (k % cols) * (w + gap), (k / cols) * (cardH + gap), w, cardH };
        }

        void paint (juce::Graphics& g) override
        {
            for (int i : shown)
            {
                auto r = cardRect (i).toFloat();
                auto img = r.withTrimmedBottom (26).reduced (1);
                juce::ignoreUnused (r);                     // Karte ohne graue Flaeche: nur Vorschaubild + Name
                {
                    juce::Graphics::ScopedSaveState ss (g);
                    juce::Path clip; clip.addRoundedRectangle (img, 11.0f);
                    g.reduceClipRegion (clip);
                    const auto& pic = (i == hover && live.isValid()) ? live : thumbs[(size_t) i];
                    if (pic.isValid())
                    {
                        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
                        g.drawImage (pic, img, juce::RectanglePlacement::fillDestination);
                    }
                    else
                    {
                        g.setColour (juce::Colour (0xff2c2c2e)); g.fillRect (img);
                    }
                }
                g.setColour (i == selected ? Theme::chrome : Theme::chrome.withAlpha (0.82f));
                g.setFont (juce::FontOptions (12.0f, i == selected ? juce::Font::bold : juce::Font::plain));
                auto label = names[i].replace (juce::String::fromUTF8 ("★ "), "").replace (juce::String::fromUTF8 ("◆ "), "");
                g.drawFittedText (label, r.removeFromBottom (26).reduced (10, 0).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
                auto outline = cardRect (i).toFloat();
                if (i == selected) { g.setColour (juce::Colour (0xff0a84ff)); g.drawRoundedRectangle (outline.reduced (1), 12.0f, 2.5f); }
                else if (i == hover) { g.setColour (juce::Colours::white.withAlpha (0.35f)); g.drawRoundedRectangle (outline.reduced (0.5f), 12.0f, 1.0f); }
            }
        }

        int indexAt (juce::Point<int> p) const { for (int i : shown) if (cardRect (i).contains (p)) return i; return -1; }
        void mouseMove (const juce::MouseEvent& e) override { setHover (indexAt (e.getPosition())); }
        void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            int i = indexAt (e.getPosition());
            if (i < 0 || e.mouseWasDraggedSinceMouseDown()) return;
            selected = i; repaint();
            if (onPick) onPick (i);
        }

        // Test-Zugriff: alle Vorschaubilder sofort rechnen
        void renderAllThumbs() { for (int i = 0; i < names.size(); ++i) renderThumb (i); }

    private:
        void setHover (int i)
        {
            if (i == hover) return;
            hover = i; live = {};
            if (hover >= 0) { hoverTheme = FLTheme::preset (hover); hoverStart = juce::Time::getMillisecondCounterHiRes(); }
            setMouseCursor (hover >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            repaint();
        }

        void renderThumb (int i)
        {
            auto t = FLTheme::preset (i);
            auto pic = t.backgroundPicture (336, 189);
            if (pic.isValid())
            {
                juce::Graphics g (pic);
                g.setColour (t.selected); g.fillRect (0, 0, 336, 5);
                for (int k = 0; k < 6; ++k) { g.setColour (t.meters[k]); g.fillRect (12 + k * 16, 165, 12, 14); }
            }
            thumbs[(size_t) i] = pic;
        }

        void timerCallback() override
        {
            // Vorschaubilder nach und nach rechnen, damit die Seite sofort da ist
            for (int i : shown)
                if (! thumbs[(size_t) i].isValid()) { renderThumb (i); repaint (cardRect (i)); break; }

            // Live-Animation der Karte unter der Maus (nur bei animierten Themes)
            if (hover >= 0 && hoverTheme.effect() != HoloFx::Effect::none)
            {
                constexpr int W = 128, H = 72;
                if (! live.isValid()) live = juce::Image (juce::Image::RGB, W, H, false);
                auto pal = hoverTheme.effectPalette();
                float T = (float) ((juce::Time::getMillisecondCounterHiRes() - hoverStart) / 1000.0) * hoverTheme.fxSpeed;
                juce::Image::BitmapData d (live, juce::Image::BitmapData::writeOnly);
                for (int y = 0; y < H; ++y)
                    for (int x = 0; x < W; ++x)
                    {
                        auto c = HoloFx::pixel (hoverTheme.effect(), pal, (float) x / (W - 1), (float) y / (H - 1), T, 0.6f);
                        d.setPixelColour (x, y, juce::Colour (HoloFx::byte (c.r), HoloFx::byte (c.g), HoloFx::byte (c.b)));
                    }
                repaint (cardRect (hover));
            }
        }

        std::function<void (int)> onPick;
        juce::StringArray names;
        std::vector<int> shown;
        std::vector<juce::Image> thumbs;
        juce::Image live;
        FLTheme hoverTheme;
        double hoverStart = 0;
        int hover = -1, selected = -1;
    };

    // ---------------------------------------------------------------- Bootlogo-Vorschau
    // Rechnet den Bootlogo-Streifen im Hintergrund und spielt ihn ab (wie FL beim Start, danach Pause, dann von vorn)
    class BootPreview : public juce::Component, private juce::Timer
    {
    public:
        BootPreview() { setSize (400, 225); startTimerHz (20); }
        ~BootPreview() override { stopTimer(); pool.removeAllJobs (true, 4000); }

        void update (const FLTheme& t)
        {
            on = t.usesOwnFLSplash();
            if (! on) { repaint(); return; }
            Theme::logo();                                   // Logo einmal auf dem Haupt-Thread laden
            int id = ++generation;
            busy = true;
            juce::Component::SafePointer<BootPreview> safe (this);
            pool.addJob ([safe, t, id]
            {
                int fw = 0, fh = 0;
                auto strip = t.makeBootStrip (fw, fh);
                juce::MessageManager::callAsync ([safe, strip, fw, fh, id]
                {
                    if (safe == nullptr || id != safe->generation) return;
                    safe->strip = strip; safe->frameW = fw; safe->frameH = fh; safe->frame = 0; safe->busy = false; safe->repaint(); if (safe->onReady) safe->onReady();
                });
            });
            repaint();
        }

        std::function<void()> onReady;
        bool isBusy() const { return busy; }
        const juce::Image& getStrip() const { return strip; }
        int getFrameW() const { return frameW; }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat();
            g.setColour (juce::Colours::black); g.fillRoundedRectangle (r, 12.0f);
            if (! on)
            {
                g.setColour (Theme::dim); g.setFont (juce::FontOptions (12.5f));
                g.drawFittedText (de ("FL-Bootlogo aus – FL zeigt sein normales Logo."), getLocalBounds().reduced (16), juce::Justification::centred, 2);
                return;
            }
            if (strip.isValid() && frameW > 0)
            {
                int frames = strip.getWidth() / frameW;
                int f = juce::jmin (frame, frames - 1);
                auto dst = juce::RectanglePlacement (juce::RectanglePlacement::centred).appliedTo (juce::Rectangle<float> ((float) frameW, (float) frameH), r.reduced (6));
                juce::Graphics::ScopedSaveState ss (g);
                juce::Path clip; clip.addRoundedRectangle (r, 12.0f); g.reduceClipRegion (clip);
                g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                g.drawImage (strip, juce::roundToInt (dst.getX()), juce::roundToInt (dst.getY()), juce::roundToInt (dst.getWidth()), juce::roundToInt (dst.getHeight()),
                             f * frameW, 0, frameW, frameH);
            }
            if (busy)
            {
                g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (r.removeFromBottom (26).reduced (8, 3), 8.0f);
                g.setColour (Theme::chrome); g.setFont (juce::FontOptions (11.5f));
                g.drawText (juce::String::fromUTF8 ("Bootlogo wird gerechnet …"), getLocalBounds().removeFromBottom (26), juce::Justification::centred);
            }
            g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 12.0f, 1.0f);
        }

    private:
        void timerCallback() override
        {
            if (! strip.isValid() || frameW <= 0 || ! on) return;
            int frames = strip.getWidth() / frameW;
            frame = (frame + 1) % (frames + 30);             // ~1,5 s auf dem letzten Bild stehen bleiben
            repaint();
        }

        juce::ThreadPool pool { 1 };
        juce::Image strip;
        std::atomic<int> generation { 0 };
        int frameW = 0, frameH = 0, frame = 0;
        bool on = false, busy = false;
    };
}
