#pragma once
#include <JuceHeader.h>
#include "Theme.h"

// Passt die ganze Oberflaeche automatisch an die Fenster- bzw. Bildschirmgroesse an.
// Die Seiten sind fuer 1180 x 780 Punkte gebaut. Ist das Fenster groesser (grosser Bildschirm, Vollbild),
// wird alles gleichmaessig groesser gezeichnet; ist es kleiner, etwas kleiner. Die Seiten bekommen dabei
// immer mindestens ihre Entwurfsgroesse, es wird also nichts gequetscht oder abgeschnitten.
struct ScaledHost : juce::Component
{
    static constexpr float designW = 1180.0f, designH = 780.0f;
    static constexpr float minScale = 0.75f, maxScale = 2.2f;

    explicit ScaledHost (juce::Component& c) : content (c)
    {
        addAndMakeVisible (content);
        setOpaque (true);
        setSize ((int) designW, (int) designH);
    }

    // Massstab fuer eine Fenstergroesse (fuer Tests oeffentlich)
    static float scaleFor (int w, int h)
    {
        if (w <= 0 || h <= 0) return 1.0f;
        return juce::jlimit (minScale, maxScale, juce::jmin ((float) w / designW, (float) h / designH));
    }

    float currentScale() const { return scale; }

    void paint (juce::Graphics& g) override { g.fillAll (Theme::bg); }

    void resized() override
    {
        scale = scaleFor (getWidth(), getHeight());
        content.setTransform (juce::AffineTransform::scale (scale));
        content.setBounds (0, 0, juce::roundToInt ((float) getWidth() / scale), juce::roundToInt ((float) getHeight() / scale));
    }

    // Startgroesse: 88 % der nutzbaren Bildschirmflaeche, im Seitenverhaeltnis der Oberflaeche
    static juce::Rectangle<int> initialBounds()
    {
        auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
        if (d == nullptr) return { 0, 0, (int) designW, (int) designH };
        auto area = d->userArea;
        float s = juce::jmax (1.0f, juce::jmin (area.getWidth() * 0.88f / designW, area.getHeight() * 0.88f / designH));
        int w = juce::jmin (area.getWidth(), juce::roundToInt (designW * s));
        int h = juce::jmin (area.getHeight(), juce::roundToInt (designH * s));
        return area.withSizeKeepingCentre (w, h);
    }

private:
    juce::Component& content;
    float scale = 1.0f;
};
