#pragma once
#include <JuceHeader.h>
#include "AppSettings.h"
#include "Platform.h"
#include "Theme.h"
#include "Media.h"

// Durchsichtiges Fenster genau ueber FL Studio. Klicks gehen durch, FL bleibt bedienbar.
// Bewusst OHNE Web-Ansicht: die wurde auf dem Mac weiss und hat FL komplett verdeckt.
// Das OstlerTekker-Wasserzeichen unten rechts ist immer da, die Effekte nur mit "Overlay an".
class OverlayWindow : public juce::Component, private juce::Timer
{
public:
    explicit OverlayWindow (AppSettings& s) : app (s), settings (s.overlay)
    {
        setOpaque (false);
        setInterceptsMouseClicks (false, false);
        addToDesktop (juce::ComponentPeer::windowIsTemporary
                      | juce::ComponentPeer::windowIgnoresMouseClicks
                      | juce::ComponentPeer::windowIsSemiTransparent);
        setAlwaysOnTop (true);
        Platform::makeOverlayWindow (*this);
        settingsChanged();
    }

    ~OverlayWindow() override = default;

    // Bewegter Effekt als Ebene: nur auf dem Mac (unter Windows nimmt FL selbst HTML als Hintergrund)
    static bool mediaSupported()
    {
       #if JUCE_MAC || JUCE_LINUX      // Linux = nur Test-Build
        return true;
       #else
        return false;
       #endif
    }

    void settingsChanged()
    {
        juce::String source = (mediaSupported() && settings.mediaOn) ? app.overlayMediaSource() : juce::String();
        effect = HoloFx::fromSource (source);
        fxSpeed = HoloFx::speedOf (source);
        fxPalette = HoloFx::paletteFor (source);
        bool needTimer = effect != HoloFx::Effect::none || (settings.enabled && settings.flicker);
        if (needTimer) startTimerHz (effect != HoloFx::Effect::none ? 15 : 20); else { stopTimer(); flick = 0.0f; }
        if (effect != HoloFx::Effect::none) renderEffectFrame();
        repaint();
    }

    // Effekt-Bild in kleiner Aufloesung rechnen, beim Zeichnen weich hochskaliert
    void renderEffectFrame()
    {
        constexpr int W = 160, H = 90;
        if (! frame.isValid()) frame = juce::Image (juce::Image::RGB, W, H, false);
        float T = (float) (juce::Time::getMillisecondCounterHiRes() / 1000.0) * fxSpeed;
        juce::Image::BitmapData d (frame, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
            {
                auto c = HoloFx::pixel (effect, fxPalette, (float) x / (W - 1), (float) y / (H - 1), T, 0.9f);
                d.setPixelColour (x, y, juce::Colour (HoloFx::byte (c.r), HoloFx::byte (c.g), HoloFx::byte (c.b)));
            }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        float a = 1.0f - flick;

        if (effect != HoloFx::Effect::none && frame.isValid())
        {
            g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
            g.setOpacity (juce::jlimit (0.05f, 1.0f, settings.mediaOpacity));
            g.drawImage (frame, r, juce::RectanglePlacement::stretchToFit);
            g.setOpacity (1.0f);
        }

        if (settings.enabled)
        {
            if (settings.tint > 0 && settings.tintAmount > 0.0f)
                g.fillAll (OverlaySettings::tintColour (settings.tint).withAlpha (settings.tintAmount * a));

            if (settings.scanlines > 0.0f)
            {
                g.setColour (juce::Colours::black.withAlpha (juce::jlimit (0.0f, 0.6f, settings.scanlines * 0.6f) * a));
                for (int y = 0; y < getHeight(); y += 3)
                    g.fillRect (0, y, getWidth(), 1);
            }

            if (settings.vignette > 0.0f)
            {
                juce::ColourGradient vig (juce::Colours::transparentBlack, r.getCentreX(), r.getCentreY(),
                                          juce::Colours::black.withAlpha (juce::jlimit (0.0f, 0.9f, settings.vignette * 0.9f)),
                                          0.0f, 0.0f, true);
                vig.addColour (0.55, juce::Colours::transparentBlack);
                g.setGradientFill (vig);
                g.fillRect (r);
            }

            if (settings.border)
            {
                auto c = settings.tint > 0 ? OverlaySettings::tintColour (settings.tint) : Theme::red;
                for (int i = 0; i < 6; ++i)
                {
                    g.setColour (c.withAlpha ((0.5f - i * 0.08f) * a));
                    g.drawRect (r.reduced ((float) i), 1.0f);
                }
            }

            if (settings.watermark)
            {
                auto logo = Theme::logo();
                float w = r.getWidth() * settings.watermarkSize;
                float h = w * (float) logo.getHeight() / (float) juce::jmax (1, logo.getWidth());
                float m = juce::jmax (16.0f, r.getWidth() * 0.015f);
                float x = (settings.corner % 2 == 0) ? m : r.getRight() - w - m;
                float y = (settings.corner < 2) ? m + 28.0f : r.getBottom() - h - m - 40.0f;   // Platz fuer das feste Zeichen
                g.setOpacity (settings.watermarkOpacity * a);
                g.drawImage (logo, { x, y, w, h }, juce::RectanglePlacement::stretchToFit);
                g.setOpacity (1.0f);
            }
        }

        // Festes, dezentes Wasserzeichen unten rechts: immer an, nicht abschaltbar
        Media::paintWatermark (g, r, 0.32f);
    }

private:
    void timerCallback() override
    {
        if (settings.enabled && settings.flicker)
            flick = rnd.nextFloat() < 0.08f ? 0.25f + rnd.nextFloat() * 0.3f : rnd.nextFloat() * 0.06f;
        if (effect != HoloFx::Effect::none) renderEffectFrame();
        repaint();
    }

    AppSettings& app;
    OverlaySettings& settings;
    HoloFx::Effect effect = HoloFx::Effect::none;
    float fxSpeed = 1.0f;
    std::vector<HoloFx::Rgb> fxPalette;
    juce::Image frame;
    juce::Random rnd;
    float flick = 0.0f;
};

// Folgt dem FL-Fenster, blendet das Overlay ein/aus und merkt, wenn FL beendet wird
class OverlayController : private juce::Timer
{
public:
    OverlayController (AppSettings& s, std::function<void()> flClosed)
        : app (s), settings (s.overlay), onFLClosed (std::move (flClosed))
    {
        started = juce::Time::getMillisecondCounterHiRes();
        startTimerHz (8);
    }

    // Vorschau ohne FL: einige Sekunden ueber dem Hauptbildschirm
    void preview (double secondsToShow)
    {
        previewUntil = juce::Time::getMillisecondCounterHiRes() + secondsToShow * 1000.0;
        if (! isTimerRunning()) startTimerHz (8);
        timerCallback();
    }

    void settingsChanged() { if (window != nullptr) window->settingsChanged(); }

private:
    void timerCallback() override
    {
        double now = juce::Time::getMillisecondCounterHiRes();
        auto fl = Platform::findFL();
        if (fl.running) { seenFL = true; lastSeen = now; }

        juce::Rectangle<int> target;
        bool show = false;
        if (now < previewUntil)
        {
            if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
                target = d->userArea;
            show = true;
        }
        else if (fl.found && (fl.frontmost || (settings.enabled && ! settings.onlyWhenFront)))
        {
            // Wasserzeichen immer ueber FL; mit "Overlay an" auch die Effekte
            target = fl.bounds;
            show = true;
        }

        if (show)
        {
            if (window == nullptr) window = std::make_unique<OverlayWindow> (app);
            if (window->getBounds() != target) window->setBounds (target);
            if (! window->isVisible()) window->setVisible (true);
        }
        else if (window != nullptr && window->isVisible())
        {
            window->setVisible (false);
        }

        // Reine Vorschau (ohne FL-Start) vorbei: Fenster weg, nicht weiter im Hintergrund pruefen
        if (! onFLClosed && now >= previewUntil)
        {
            stopTimer();
            window.reset();
            return;
        }

        // FL beendet (oder nie gestartet): Bescheid geben
        bool closed = seenFL ? (now - lastSeen > 4000.0) : (now - started > 120000.0);
        if (closed && now >= previewUntil && onFLClosed)
        {
            stopTimer();
            window.reset();
            juce::MessageManager::callAsync (onFLClosed);
        }
    }

    AppSettings& app;
    OverlaySettings& settings;
    std::function<void()> onFLClosed;
    std::unique_ptr<OverlayWindow> window;
    bool seenFL = false;
    double started = 0.0, lastSeen = 0.0, previewUntil = 0.0;
};
