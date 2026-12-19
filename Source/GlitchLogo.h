#pragma once
#include <JuceHeader.h>
#include "Theme.h"

// OstlerTekker-Logo mit Glitch: alle paar Sekunden (und beim Drueberfahren mit der Maus) ein kurzer Aussetzer
// mit pink/tuerkis versetzten Farbkanaelen und verschobenen Bildstreifen. Dazwischen steht das Logo ruhig.
class GlitchLogo : public juce::Component, private juce::Timer
{
public:
    GlitchLogo()
    {
        setInterceptsMouseClicks (true, false);
        prepare();
        scheduleNext();
        startTimerHz (5);                                     // in Ruhe selten pruefen, beim Glitch schnell
    }

    void mouseEnter (const juce::MouseEvent&) override { burst (0.45); }

    void paint (juce::Graphics& g) override
    {
        auto logo = Theme::logo();
        if (! logo.isValid()) return;
        auto area = getLocalBounds().toFloat();
        auto placement = juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid;
        auto fit = juce::RectanglePlacement (placement).appliedTo (
                       juce::Rectangle<float> (0, 0, (float) logo.getWidth(), (float) logo.getHeight()), area);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

        if (! glitching)
        {
            g.drawImage (logo, fit, juce::RectanglePlacement::stretchToFit);
            return;
        }

        // 1) Farbkanaele auseinander (Tuerkis links, Pink rechts)
        float dx = fit.getWidth() * shift;
        g.setOpacity (0.75f);
        g.drawImage (cyan, fit.translated (-dx, jitterY), juce::RectanglePlacement::stretchToFit);
        g.drawImage (pink, fit.translated (dx, -jitterY), juce::RectanglePlacement::stretchToFit);
        g.setOpacity (1.0f);

        // 2) Logo in Streifen, einzelne Streifen seitlich versetzt
        float y = fit.getY();
        for (auto& s : slices)
        {
            float h = fit.getHeight() * s.height;
            auto dest = juce::Rectangle<float> (fit.getX() + fit.getWidth() * s.offset, y, fit.getWidth(), h);
            auto srcY = (int) std::round ((y - fit.getY()) / fit.getHeight() * logo.getHeight());
            auto srcH = juce::jmax (1, (int) std::round (s.height * logo.getHeight()));
            g.drawImage (logo, dest.getX(), dest.getY(), dest.getWidth(), dest.getHeight(),
                         0, srcY, logo.getWidth(), juce::jmin (srcH, logo.getHeight() - srcY));
            y += h;
            if (y >= fit.getBottom()) break;
        }

        // 3) ein heller Scan-Streifen
        if (scanY >= 0.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            g.fillRect (fit.getX() - 4.0f, fit.getY() + fit.getHeight() * scanY, fit.getWidth() + 8.0f, 1.5f);
        }
    }

private:
    struct Slice { float height, offset; };

    void prepare()
    {
        auto logo = Theme::logo();
        if (! logo.isValid()) return;
        auto tint = [&] (juce::Colour c)
        {
            juce::Image out (juce::Image::ARGB, logo.getWidth(), logo.getHeight(), true);
            juce::Image::BitmapData src (logo, juce::Image::BitmapData::readOnly);
            juce::Image::BitmapData dst (out, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < logo.getHeight(); ++y)
                for (int x = 0; x < logo.getWidth(); ++x)
                    dst.setPixelColour (x, y, c.withAlpha (src.getPixelColour (x, y).getFloatAlpha()));
            return out;
        };
        pink = tint (Theme::red);
        cyan = tint (juce::Colour (0xff10e0ff));
    }

    void scheduleNext() { nextAt = now() + 2.5 + rnd.nextDouble() * 4.0; }
    static double now() { return juce::Time::getMillisecondCounterHiRes() / 1000.0; }

    void burst (double seconds)
    {
        if (glitching) return;
        glitching = true;
        endAt = now() + seconds;
        startTimerHz (30);
        newFrame();
    }

    void newFrame()
    {
        shift = 0.006f + rnd.nextFloat() * 0.02f;
        jitterY = (rnd.nextFloat() - 0.5f) * 2.0f;
        scanY = rnd.nextFloat() < 0.6f ? rnd.nextFloat() : -1.0f;
        slices.clear();
        float left = 1.0f;
        while (left > 0.0f)
        {
            float h = juce::jmin (left, 0.06f + rnd.nextFloat() * 0.22f);
            float off = rnd.nextFloat() < 0.4f ? (rnd.nextFloat() - 0.5f) * 0.09f : 0.0f;
            slices.push_back ({ h, off });
            left -= h;
        }
        repaint();
    }

    void timerCallback() override
    {
        auto t = now();
        if (glitching)
        {
            if (t >= endAt) { glitching = false; scheduleNext(); startTimerHz (5); repaint(); return; }
            if (rnd.nextFloat() < 0.55f) newFrame();          // ruckelig, nicht jedes Bild neu
        }
        else if (t >= nextAt && isShowing())
        {
            burst (0.15 + rnd.nextDouble() * 0.3);
        }
    }

    juce::Image pink, cyan;
    std::vector<Slice> slices;
    juce::Random rnd;
    bool glitching = false;
    double nextAt = 0.0, endAt = 0.0;
    float shift = 0.0f, jitterY = 0.0f, scanY = -1.0f;
};
