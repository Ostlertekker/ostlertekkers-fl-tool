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
        if (settings.splashBackground == 1 && settings.splashImage.existsAsFile())
            image = juce::ImageFileFormat::loadFrom (settings.splashImage);

        // Video / GIF / Link laufen in einer Web-Ansicht (Logo, Ladebalken, Wasserzeichen per HTML)
        auto source = settings.splashMediaSource();
        if (source.isNotEmpty())
        {
            Media::Options o;
            o.logo = true;
            o.shade = true;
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
            sound.prepare (settings.sound, settings.volume);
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

        if (image.isValid())
        {
            g.drawImage (image, r, juce::RectanglePlacement::fillDestination);
            g.fillAll (juce::Colours::black.withAlpha (0.38f));
        }
        else
        {
            juce::ColourGradient bgGrad (juce::Colour (0xff222226), r.getCentreX(), r.getCentreY() * 0.8f,
                                         juce::Colour (0xff0b0b0d), r.getX(), r.getBottom(), true);
            g.setGradientFill (bgGrad);
            g.fillRect (r);
        }

        // Logo, sanft eingeblendet
        float fadeIn = juce::jlimit (0.0f, 1.0f, t / 0.6f);
        auto logoArea = r.withSizeKeepingCentre (r.getWidth() * 0.62f, r.getHeight() * 0.3f).translated (0, -r.getHeight() * 0.04f);
        g.setOpacity (fadeIn);
        g.drawImage (Theme::logo(), logoArea, juce::RectanglePlacement::centred);
        g.setOpacity (1.0f);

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
    std::unique_ptr<juce::WebBrowserComponent> browser;
    StartSound sound;
    double start = 0.0;
};
