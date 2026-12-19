#pragma once
#include <JuceHeader.h>
#include "AppSettings.h"
#include "Platform.h"
#include "Theme.h"
#include "Media.h"

// Durchsichtiges Fenster genau ueber FL Studio. Klicks gehen durch, FL bleibt bedienbar.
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

    ~OverlayWindow() override { browser.reset(); }

    // Video/GIF/Link als Ebene: nur auf dem Mac (unter Windows nimmt FL selbst HTML als Hintergrund)
    static bool mediaSupported()
    {
       #if JUCE_MAC
        return true;
       #else
        return false;
       #endif
    }

    void settingsChanged()
    {
        if (settings.enabled && settings.flicker) startTimerHz (20); else { stopTimer(); flick = 0.0f; }

        juce::String source = (mediaSupported() && settings.mediaOn) ? app.overlayMediaSource() : juce::String();
        juce::String key = source + "|" + juce::String (settings.mediaOpacity, 2);
        if (key != mediaKey)
        {
            mediaKey = key;
            browser.reset();
            if (source.isNotEmpty())
            {
                Media::Options o;
                o.opacity = settings.mediaOpacity;
                o.transparentPage = true;
                o.watermark = false;                 // das Wasserzeichen zeichnet das Overlay selbst
                auto page = Media::writePage (Media::workFolder ("overlay"), source, o);
                browser = Media::makeBrowser();
                browser->setInterceptsMouseClicks (false, false);
                addAndMakeVisible (*browser);
                browser->setBounds (getLocalBounds());
                browser->goToURL (Media::pageUrl (page));
                // Web-Ansicht durchsichtig machen, sobald sie existiert
                for (int ms : { 300, 1200, 3000 })
                    juce::Timer::callAfterDelay (ms, [safe = juce::Component::SafePointer<OverlayWindow> (this)]
                    {
                        if (safe != nullptr) Platform::makeOverlayWindow (*safe);
                    });
            }
        }
        repaint();
    }

    void resized() override { if (browser != nullptr) browser->setBounds (getLocalBounds()); }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        float a = 1.0f - flick;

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
        flick = rnd.nextFloat() < 0.08f ? 0.25f + rnd.nextFloat() * 0.3f : rnd.nextFloat() * 0.06f;
        repaint();
    }

    AppSettings& app;
    OverlaySettings& settings;
    std::unique_ptr<juce::WebBrowserComponent> browser;
    juce::String mediaKey;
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
