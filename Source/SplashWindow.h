#pragma once
#include <JuceHeader.h>
#include "AppSettings.h"
#include "StartSound.h"
#include "Theme.h"
#include "Media.h"

// Startbildschirm: Logo, dezenter Ladebalken, eigener Hintergrund (Bild, Video, GIF, Link).
// Startet FL, spielt den Startton und blendet sich nach der eingestellten Zeit aus.
class SplashWindow : public juce::Component, private juce::Timer
{
public:
    SplashWindow (AppSettings& s, bool startFL, std::function<void()> done)
        : settings (s), launchFL (startFL), onDone (std::move (done))
    {
        auto* disp = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
        auto screen = disp != nullptr ? disp->userArea : juce::Rectangle<int> (0, 0, 1280, 800);
        if (! settings.fullscreen) screen = screen.withSizeKeepingCentre (juce::jmin (960, screen.getWidth()), juce::jmin (540, screen.getHeight()));
        if (settings.splashBackground == 1 && settings.splashImage.existsAsFile())
        {
            image = juce::ImageFileFormat::loadFrom (settings.splashImage);
            imageAsLogo = settings.splashImageMode == 1 || (settings.splashImageMode == 0 && Media::looksLikeLogo (image, screen));
        }

        // Video / GIF / Link laufen in einer Web-Ansicht (Logo, Ladebalken, Wasserzeichen per HTML)
        auto source = settings.splashMediaSource();
        if (source.isNotEmpty())
        {
            Media::Options o;
            bool own = Media::kindOf (source) != Media::Kind::fx;      // eigenes Video/GIF/Link: kein OstlerTekker-Logo darueber
            o.logo = false;                                             // grosses OstlerTekker-Logo nur beim Standard-Startbildschirm
            o.shade = false;
            if (own && Media::kindOf (source) == Media::Kind::gif && settings.splashImageMode != 2)
            {
                auto first = juce::ImageFileFormat::loadFrom (juce::File (settings.splashMediaFile));
                o.mediaAsLogo = settings.splashImageMode == 1 || Media::looksLikeLogo (first, screen);
            }
            else if (own && Media::kindOf (source) == Media::Kind::image)
                o.mediaAsLogo = settings.splashImageMode == 1;
            o.subText = de ("FL Studio wird geladen");
            o.progressSeconds = settings.seconds;
            auto page = Media::writePage (Media::workFolder ("startscreen"), source, o);
            browser = Media::makeBrowser();
            addAndMakeVisible (*browser);
            browser->goToURL (Media::pageUrl (page));
        }

        setOpaque (true);
        auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
        auto area = display != nullptr ? display->userArea : juce::Rectangle<int> (0, 0, 1280, 800);
        if (settings.fullscreen)
            setBounds (display != nullptr ? display->totalArea : area);
        else
            setBounds (area.withSizeKeepingCentre (juce::jmin (960, area.getWidth()), juce::jmin (540, area.getHeight())));

        addToDesktop (juce::ComponentPeer::windowIsTemporary);
        setAlwaysOnTop (true);
        setVisible (true);
        toFront (true);

        if (settings.soundOn)
        {
            sound.prepare (settings.sound, settings.volume, settings.builtInSound);
            sound.play();
        }
        start = juce::Time::getMillisecondCounterHiRes();
        startTimerHz (60);
    }

    ~SplashWindow() override { sound.stop(); browser.reset(); }

    void resized() override { if (browser != nullptr) browser->setBounds (getLocalBounds()); }

    void mouseDown (const juce::MouseEvent&) override { finish(); }     // Klick = ueberspringen

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        float t = (float) elapsed();

        float fadeIn = juce::jlimit (0.0f, 1.0f, t / 0.6f);
        auto logoArea = r.withSizeKeepingCentre (r.getWidth() * 0.5f, r.getHeight() * 0.36f).translated (0, -r.getHeight() * 0.04f);

        if (image.isValid() && ! imageAsLogo)
        {
            // eigenes Bild als ganzer Hintergrund - ohne OstlerTekker-Logo.
            // Erst schwarz fuellen: sonst scheinen durchsichtige Stellen (PNG) bis zum Desktop/FL durch.
            g.fillAll (juce::Colours::black);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (image, r, juce::RectanglePlacement::fillDestination);
            auto low = r.withTop (r.getBottom() - r.getHeight() * 0.32f);              // unten weich abdunkeln, fuer den Ladebalken
            g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, 0, low.getY(),
                                                     juce::Colours::black.withAlpha (0.55f), 0, low.getBottom(), false));
            g.fillRect (low);
        }
        else
        {
            juce::ColourGradient bgGrad (juce::Colour (0xff222226), r.getCentreX(), r.getCentreY() * 0.8f,
                                         juce::Colour (0xff0b0b0d), r.getX(), r.getBottom(), true);
            g.setGradientFill (bgGrad);
            g.fillRect (r);

            // eigenes Logo so gross wie ein normales Programm-Logo (passt in den Kasten, bleibt scharf) - sonst OstlerTekker-Logo
            const auto& shown = image.isValid() ? image : Theme::logo();
            auto box = logoArea;
            if (image.isValid())
            {
                float maxScale = 3.0f;                                          // kleine Logos nicht unscharf aufblasen
                box = box.withSizeKeepingCentre (juce::jmin (box.getWidth(), image.getWidth() * maxScale),
                                                 juce::jmin (box.getHeight(), image.getHeight() * maxScale));
            }
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.setOpacity (fadeIn);
            g.drawImage (shown, box, juce::RectanglePlacement::centred);
            g.setOpacity (1.0f);
        }

        // Ladebalken
        float progress = juce::jlimit (0.0f, 1.0f, t / (float) settings.seconds);
        auto bar = juce::Rectangle<float> (r.getWidth() * 0.32f, r.getBottom() - r.getHeight() * 0.16f, r.getWidth() * 0.36f, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRoundedRectangle (bar, 1.5f);
        g.setColour (Theme::red);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * progress), 1.5f);
        g.setColour (Theme::dim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (de ("FL Studio wird geladen"), bar.translated (0, -24).withHeight (18).expanded (200, 0), juce::Justification::centred);

        Media::paintWatermark (g, r, 0.35f);       // festes Wasserzeichen
    }

private:
    double elapsed() const { return (juce::Time::getMillisecondCounterHiRes() - start) / 1000.0; }

    void timerCallback() override
    {
        double t = elapsed();
        if (launchFL && ! launched && t > 0.4)
        {
            launched = true;
            FLLocator::launch (settings.flPath);
        }
        if (! fading && t >= settings.seconds)
            finish();
        if (browser == nullptr) repaint();
    }

    void finish()
    {
        if (fading) return;
        fading = true;
        if (launchFL && ! launched) { launched = true; FLLocator::launch (settings.flPath); }
        juce::Desktop::getInstance().getAnimator().fadeOut (this, 500);
        juce::Timer::callAfterDelay (600, [safe = juce::Component::SafePointer<SplashWindow> (this)]
        {
            if (safe != nullptr && safe->onDone) safe->onDone();
        });
    }

    AppSettings& settings;
    bool launchFL, launched = false, fading = false;
    std::function<void()> onDone;
    juce::Image image;
    bool imageAsLogo = false;
    std::unique_ptr<juce::WebBrowserComponent> browser;
    StartSound sound;
    double start = 0.0;
};
