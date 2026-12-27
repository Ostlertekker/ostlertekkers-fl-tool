#pragma once
#include <JuceHeader.h>
#include "FLTheme.h"
#include "Theme.h"
#include "Text.h"

// Was gerade bearbeitet wird: welche Szene die Vorschau zeigt und was darin pulsiert
struct ThemeFocus
{
    enum Scene { overview, toolbar, rack, mixer, playlist, pianoRoll, eventEditor, waveform };
    enum Target { none, highlightButton, text, selected, mute, option, stepsEven, stepsOdd, meter, wave, grid, background, clips };

    Scene scene = overview;
    Target target = none;
    int index = 0;
    juce::String label;

    bool operator== (const ThemeFocus& o) const { return scene == o.scene && target == o.target && index == o.index; }
};

// Vorschau von FL mit dem Theme. Springt zur Szene der Option, die du gerade bearbeitest.
class ThemePreview : public juce::Component, private juce::Timer
{
public:
    explicit ThemePreview (FLTheme& t) : theme (t) { startTimerHz (30); }

    void refreshBackground() { background = theme.backgroundPicture (480, 300); repaint(); }

    void setFocus (const ThemeFocus& f)
    {
        if (f == focus && f.label == focus.label) return;
        if (f.scene != focus.scene) fade = 0.0f;
        focus = f;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        computeColours();
        auto r = getLocalBounds().toFloat();
        g.setColour (base);
        g.fillRoundedRectangle (r, 6.0f);
        pulse = {};

        auto content = r.reduced (6.0f);
        auto footer = content.removeFromBottom (22.0f);
        g.saveState();
        g.setOpacity (1.0f);

        switch (focus.scene)
        {
            case ThemeFocus::overview:
            {
                drawToolbar (g, content.removeFromTop (24.0f));
                content.removeFromTop (6.0f);
                auto left = content.removeFromLeft (content.getWidth() * 0.42f);
                content.removeFromLeft (6.0f);
                drawRack (g, left.removeFromTop (left.getHeight() * 0.55f), false);
                left.removeFromTop (6.0f);
                drawMixer (g, left, false);
                drawPlaylist (g, content, false);
                break;
            }
            case ThemeFocus::toolbar:
            {
                drawToolbar (g, content.removeFromTop (content.getHeight() * 0.32f));
                content.removeFromTop (8.0f);
                drawPlaylist (g, content, false);
                break;
            }
            case ThemeFocus::rack:        drawRack (g, content, true); break;
            case ThemeFocus::mixer:       drawMixer (g, content, true); break;
            case ThemeFocus::playlist:    drawPlaylist (g, content, true); break;
            case ThemeFocus::pianoRoll:   drawPianoRoll (g, content); break;
            case ThemeFocus::eventEditor: drawEventEditor (g, content); break;
            case ThemeFocus::waveform:    drawWaveform (g, content); break;
        }
        g.restoreState();

        // pulsierender Rahmen um das, was gerade bearbeitet wird
        if (! pulse.isEmpty())
        {
            float a = 0.45f + 0.45f * std::sin (phase);
            g.setColour (juce::Colours::white.withAlpha (a));
            g.drawRoundedRectangle (pulse.expanded (3.0f), 4.0f, 2.0f);
            g.setColour (juce::Colours::white.withAlpha (a * 0.3f));
            g.drawRoundedRectangle (pulse.expanded (6.0f), 6.0f, 2.0f);
        }

        // Einblenden beim Szenenwechsel
        if (fade < 1.0f)
        {
            g.setColour (base.withAlpha (1.0f - fade));
            g.fillRoundedRectangle (r, 6.0f);
        }

        g.setColour (Theme::chrome);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (focus.label.isNotEmpty() ? de ("Du bearbeitest: ") + Lang::tr (focus.label) : juce::String (de ("Übersicht")),
                    footer.withTrimmedLeft (4), juce::Justification::centredLeft, true);
        g.setColour (Theme::dim.withAlpha (0.7f));
        g.setFont (juce::FontOptions (10.0f));
        g.drawText (de ("Vorschau, ungefähr"), footer.withTrimmedRight (4), juce::Justification::centredRight);
    }

private:
    void timerCallback() override
    {
        phase += 0.25f;
        if (fade < 1.0f) fade = juce::jmin (1.0f, fade + 0.15f);
        if (! pulse.isEmpty() || fade < 1.0f) repaint();
    }

    bool is (ThemeFocus::Target t, int index = -1) const
    {
        return focus.target == t && (index < 0 || focus.index == index);
    }

    void mark (juce::Rectangle<float> r) { pulse = pulse.isEmpty() ? r : pulse.getUnion (r); }

    void computeColours()
    {
        // Grundfarbe aus Hue / Saturation / Lightness grob nachbilden (FL-Standard: dunkles Blaugrau)
        float hue = std::fmod (0.58f + theme.hue / 512.0f + 1.0f, 1.0f);
        float sat = juce::jlimit (0.0f, 1.0f, 0.12f + theme.saturation / 300.0f);
        float bri = juce::jlimit (0.04f, 0.9f, 0.27f + theme.lightness / 400.0f + (theme.lightMode ? 0.4f : 0.0f));
        base = juce::Colour::fromHSV (hue, sat, bri, 1.0f);
        panel = base.brighter (0.15f + theme.contrast / 600.0f);
        txt = theme.textColour.withMultipliedBrightness (1.0f + theme.text / 256.0f);
    }

    void header (juce::Graphics& g, juce::Rectangle<float>& r, const juce::String& title)
    {
        auto h = r.removeFromTop (20.0f);
        g.setColour (panel.brighter (0.1f));
        g.fillRect (h);
        g.setColour (txt);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (Lang::tr (title), h.withTrimmedLeft (6), juce::Justification::centredLeft);
        if (is (ThemeFocus::text)) mark (h.withWidth (90.0f));
    }

    void drawToolbar (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (r, 3.0f);
        float bh = juce::jmin (r.getHeight() - 8.0f, 34.0f);
        float bw = bh * 1.2f;
        for (int i = 0; i < 7; ++i)
        {
            auto b = juce::Rectangle<float> (r.getX() + 8 + i * (bw + 6), r.getCentreY() - bh / 2, bw, bh);
            g.setColour (i == 2 ? theme.highlight : panel.brighter (0.2f));
            g.fillRoundedRectangle (b, 3.0f);
            if (i == 2 && is (ThemeFocus::highlightButton)) mark (b);
        }
        auto textArea = juce::Rectangle<float> (r.getX() + 8 + 7 * (bw + 6) + 10, r.getY(), 220.0f, r.getHeight());
        g.setColour (txt);
        g.setFont (juce::FontOptions (juce::jmin (16.0f, bh * 0.55f), juce::Font::bold));
        g.drawText ("150.000   PAT 1   OSTLERTEKKER", textArea, juce::Justification::centredLeft);
        if (is (ThemeFocus::text)) mark (textArea.withSizeKeepingCentre (textArea.getWidth(), bh));
    }

    void drawRack (juce::Graphics& g, juce::Rectangle<float> r, bool big)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (r, 3.0f);
        if (big) header (g, r, "CHANNEL RACK");
        const char* names[] = { "Kick", "Bass", "Clap", "Hat", "Ride", "Lead" };
        int rows = big ? 6 : 4;
        float rowH = (r.getHeight() - 8) / (float) rows;
        float nameW = big ? 60.0f : 34.0f;
        juce::Rectangle<float> optionCol, muteLed, evenCols, oddCols;
        for (int row = 0; row < rows; ++row)
        {
            auto line = juce::Rectangle<float> (r.getX() + 4, r.getY() + 4 + row * rowH, r.getWidth() - 8, rowH - 3);
            bool muted = row == 3;
            float led = big ? 9.0f : 6.0f;
            auto ledRect = juce::Rectangle<float> (line.getX() + 2, line.getCentreY() - led / 2, led, led);
            g.setColour (muted ? theme.mute : theme.option);
            g.fillEllipse (ledRect);
            if (muted) muteLed = ledRect; else optionCol = optionCol.isEmpty() ? ledRect : optionCol.getUnion (ledRect);
            g.setColour (muted ? txt.withAlpha (0.5f) : txt);
            g.setFont (juce::FontOptions (big ? 12.0f : 10.0f));
            g.drawText (names[row], line.withTrimmedLeft (led + 8).withWidth (nameW), juce::Justification::centredLeft);
            float x0 = line.getX() + led + 10 + nameW;
            float sw = (line.getRight() - x0) / 16.0f;
            for (int s = 0; s < 16; ++s)
            {
                bool on = (row == 0 && s % 4 == 0) || (row == 1 && s % 4 == 2) || (row == 2 && s % 8 == 4)
                       || (row == 3 && s % 2 == 1) || (row == 4 && s % 4 == 3) || (row == 5 && (s == 0 || s == 6 || s == 11));
                auto cell = juce::Rectangle<float> (x0 + s * sw, line.getY() + 1, sw - 2, line.getHeight() - 2);
                bool even = (s / 4) % 2 == 0;
                g.setColour (on ? (even ? theme.stepEven : theme.stepOdd) : base.brighter (even ? 0.32f : 0.22f));
                g.fillRoundedRectangle (cell, 1.5f);
                auto& group = even ? evenCols : oddCols;
                group = group.isEmpty() ? cell : group.getUnion (cell);
            }
        }
        if (is (ThemeFocus::option)) mark (optionCol);
        if (is (ThemeFocus::mute)) mark (muteLed);
        if (is (ThemeFocus::stepsEven)) mark (evenCols);
        if (is (ThemeFocus::stepsOdd)) mark (oddCols);
    }

    void drawMixer (juce::Graphics& g, juce::Rectangle<float> r, bool big)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (r, 3.0f);
        if (big)
        {
            header (g, r, "MIXER");
            // Legende der 6 Meter-Farben
            auto legend = r.removeFromRight (70.0f).reduced (6.0f, 8.0f);
            float bh = legend.getHeight() / 6.0f;
            for (int i = 0; i < 6; ++i)
            {
                auto box = juce::Rectangle<float> (legend.getX(), legend.getBottom() - (i + 1) * bh, 18.0f, bh - 3);
                g.setColour (theme.meters[i]);
                g.fillRect (box);
                g.setColour (txt.withAlpha (0.8f));
                g.setFont (juce::FontOptions (10.0f));
                g.drawText (juce::String (i + 1), box.translated (22, 0).withWidth (30), juce::Justification::centredLeft);
                if (is (ThemeFocus::meter, i)) mark (box);
            }
        }
        int strips = big ? 10 : 8;
        float stripW = (r.getWidth() - 8) / (float) strips;
        auto meterArea = r.reduced (4.0f);
        for (int i = 0; i < strips; ++i)
        {
            auto strip = juce::Rectangle<float> (r.getX() + 4 + i * stripW, r.getY() + 4, stripW - 3, r.getHeight() - 8);
            if (i == 1)
            {
                g.setColour (theme.selected.withAlpha (0.35f));
                g.fillRect (strip);
                if (is (ThemeFocus::selected)) mark (strip);
            }
            auto meter = strip.withSizeKeepingCentre (big ? 10.0f : 6.0f, strip.getHeight() - 8);
            meterArea = meter.withX (r.getX() + 4).withWidth (r.getWidth() - 8);
            float level = big ? 0.92f : 0.35f + 0.6f * std::abs (std::sin (i * 1.7f + 0.4f));
            if (big && i % 3 == 2) level = 0.6f;
            juce::ColourGradient cg (theme.meters[0], 0, meter.getBottom(), theme.meters[5], 0, meter.getY(), false);
            for (int k = 1; k < 5; ++k) cg.addColour (k / 5.0, theme.meters[k]);
            g.setColour (base.darker (0.4f));
            g.fillRect (meter);
            g.setGradientFill (cg);
            g.fillRect (meter.withTop (meter.getBottom() - meter.getHeight() * level));
            if (i == 1 && big)
            {
                g.setColour (txt);
                g.setFont (juce::FontOptions (10.0f));
                g.drawText ("Kick", strip.removeFromBottom (14.0f), juce::Justification::centred);
            }
        }
        if (is (ThemeFocus::meter))
        {
            // Hoehenband dieser Meter-Farbe ueber alle Kanaele
            float h = meterArea.getHeight() / 5.0f;
            float cy = meterArea.getBottom() - focus.index * h;
            mark (juce::Rectangle<float> (meterArea.getX(), cy - h * 0.5f, meterArea.getWidth() * (big ? 1.0f : 1.0f), h).getIntersection (meterArea.expanded (0, 4)));
        }
    }

    void drawGrid (juce::Graphics& g, juce::Rectangle<float> r, const FLTheme::Grid& grid, int cols, int rows)
    {
        auto gridCol = grid.custom ? grid.back : base.brighter (0.3f);
        float alpha = 0.12f + grid.contrast / 180.0f;
        for (int i = 0; i <= cols; ++i)
        {
            g.setColour (gridCol.withAlpha (i % 4 == 0 ? juce::jmin (1.0f, alpha * 1.8f) : alpha));
            g.fillRect (r.getX() + r.getWidth() * i / cols, r.getY(), 1.0f, r.getHeight());
        }
        g.setColour (gridCol.withAlpha (alpha));
        for (int j = 0; j <= rows; ++j)
            g.fillRect (r.getX(), r.getY() + r.getHeight() * j / rows, r.getWidth(), 1.0f);
    }

    void drawWaveIn (juce::Graphics& g, juce::Rectangle<float> clip, float density)
    {
        for (int x = 0; x < (int) clip.getWidth(); x += 2)
        {
            float t = x / clip.getWidth();
            float amp = std::abs (std::sin (t * density)) * (0.3f + 0.7f * std::abs (std::sin (t * 7.0f)));
            g.setColour (waveColourFor (amp));
            float h = amp * clip.getHeight() * 0.45f;
            g.fillRect (clip.getX() + x, clip.getCentreY() - h, 1.5f, h * 2);
        }
    }

    juce::Colour waveColourFor (float amp) const
    {
        // Farbverlauf ueber die Positionen der 6 Wellenform-Farben
        for (int i = 0; i < 5; ++i)
        {
            float a = theme.waveSpots[i], b = theme.waveSpots[i + 1];
            if (amp <= b || i == 4)
            {
                float t = b > a ? juce::jlimit (0.0f, 1.0f, (amp - a) / (b - a)) : 0.0f;
                return theme.waveColours[i].interpolatedWith (theme.waveColours[i + 1], t);
            }
        }
        return theme.waveColours[5];
    }

    void drawPlaylist (juce::Graphics& g, juce::Rectangle<float> r, bool big)
    {
        if (big) { g.setColour (panel); g.fillRoundedRectangle (r, 3.0f); header (g, r, "PLAYLIST"); }
        auto tracks = big ? r.removeFromLeft (70.0f) : juce::Rectangle<float>();
        g.saveState();
        g.reduceClipRegion (r.toNearestInt());
        if (background.isValid())
            g.drawImage (background, r, juce::RectanglePlacement::fillDestination);
        else { g.setColour (theme.backColour); g.fillRect (r); }
        if (theme.hasMovingBackground())
        {
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.fillRoundedRectangle (r.withSizeKeepingCentre (170, 24), 4.0f);
            g.setColour (Theme::chrome);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (Lang::tr ("Bewegter Hintergrund: ") + Lang::tr (Media::kindName (Media::kindOf (theme.backgroundMediaSource()))),
                        r.withSizeKeepingCentre (170, 24), juce::Justification::centred);
        }
        drawGrid (g, r, theme.playlist, 16, 6);
        g.restoreState();
        if (is (ThemeFocus::background) || is (ThemeFocus::grid)) mark (r);

        // Spuren mit ausgewaehlter Spur
        if (big)
        {
            float th = r.getHeight() / 6.0f;
            for (int i = 0; i < 6; ++i)
            {
                auto t = juce::Rectangle<float> (tracks.getX(), r.getY() + i * th, tracks.getWidth() - 4, th - 2);
                g.setColour (i == 1 ? theme.selected.withAlpha (0.6f) : panel.brighter (0.1f));
                g.fillRect (t);
                g.setColour (txt);
                g.setFont (juce::FontOptions (10.0f));
                g.drawText ("Track " + juce::String (i + 1), t.reduced (4, 0), juce::Justification::centredLeft);
                if (i == 1 && is (ThemeFocus::selected)) mark (t);
            }
        }

        float th = r.getHeight() / 6.0f;
        auto audio = juce::Rectangle<float> (r.getX() + r.getWidth() * 0.06f, r.getY() + th * 1 + 2, r.getWidth() * 0.7f, th - 4);
        auto clipCol = theme.clipsUseNoteColours ? theme.selected : juce::Colour (0xff5f7a8a);
        g.setColour (clipCol.withAlpha (0.45f));
        g.fillRoundedRectangle (audio, 2.0f);
        drawWaveIn (g, audio, 40.0f);
        auto pattern = juce::Rectangle<float> (r.getX() + r.getWidth() * 0.18f, r.getY() + th * 3 + 2, r.getWidth() * 0.5f, th - 4);
        g.setColour (theme.highlight.withAlpha (0.5f));
        g.fillRoundedRectangle (pattern, 2.0f);
        if (is (ThemeFocus::clips)) mark (audio);
    }

    void drawPianoRoll (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (r, 3.0f);
        header (g, r, "PIANO ROLL");
        auto keys = r.removeFromLeft (44.0f);
        int rows = 14;
        float kh = keys.getHeight() / rows;
        for (int i = 0; i < rows; ++i)
        {
            bool black = juce::Array<int> { 1, 3, 6, 8, 10 }.contains (i % 12);
            g.setColour (black ? juce::Colour (0xff202024) : juce::Colour (0xffe8e8ea));
            g.fillRect (keys.getX(), keys.getY() + i * kh, keys.getWidth() - 2, kh - 1);
        }
        g.setColour (base.darker (0.2f));
        g.fillRect (r);
        drawGrid (g, r, theme.pianoRoll, 16, rows);
        if (is (ThemeFocus::grid)) mark (r);
        // Hardtekk-Bassline als Noten
        int notes[][2] = { { 0, 9 }, { 2, 9 }, { 3, 7 }, { 4, 9 }, { 6, 9 }, { 7, 5 }, { 8, 9 }, { 10, 9 }, { 11, 7 }, { 12, 9 }, { 14, 4 } };
        float cw = r.getWidth() / 16.0f;
        for (auto& n : notes)
        {
            auto note = juce::Rectangle<float> (r.getX() + n[0] * cw + 1, r.getY() + n[1] * kh + 1, cw * 0.9f, kh - 2);
            g.setColour (theme.selected);
            g.fillRoundedRectangle (note, 2.0f);
        }
    }

    void drawEventEditor (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (r, 3.0f);
        header (g, r, "EVENT-EDITOR (Automation)");
        g.setColour (base.darker (0.2f));
        g.fillRect (r);
        drawGrid (g, r, theme.eventEditor, 32, 8);
        if (is (ThemeFocus::grid)) mark (r);
        float bw = r.getWidth() / 64.0f;
        for (int i = 0; i < 64; ++i)
        {
            float v = 0.15f + 0.8f * std::abs (std::sin (i * 0.12f)) * (i % 8 < 6 ? 1.0f : 0.4f);
            g.setColour (theme.highlight.withAlpha (0.85f));
            g.fillRect (r.getX() + i * bw + 1, r.getBottom() - r.getHeight() * v, bw - 2, r.getHeight() * v);
        }
    }

    void drawWaveform (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (r, 3.0f);
        header (g, r, "AUDIO-CLIP (Colorful waveforms)");
        auto legend = r.removeFromBottom (48.0f).reduced (12.0f, 4.0f);
        auto wave = r.reduced (8.0f);
        g.setColour (theme.selected.withAlpha (0.25f));
        g.fillRoundedRectangle (wave, 3.0f);
        drawWaveIn (g, wave, 55.0f);

        // Verlauf mit Markern an den Positionen
        auto bar = legend.removeFromTop (10.0f);
        for (int x = 0; x < (int) bar.getWidth(); ++x)
        {
            g.setColour (waveColourFor (x / bar.getWidth()));
            g.fillRect (bar.getX() + x, bar.getY(), 1.0f, bar.getHeight());
        }
        for (int i = 0; i < 6; ++i)
        {
            float x = bar.getX() + bar.getWidth() * theme.waveSpots[i];
            auto m = juce::Rectangle<float> (x - 6, legend.getY() + 2, 12, 12);
            g.setColour (theme.waveColours[i]);
            g.fillEllipse (m);
            g.setColour (txt);
            g.drawEllipse (m, 1.0f);
            if (is (ThemeFocus::wave, i)) mark (m.expanded (4));
        }
        g.setColour (txt.withAlpha (0.7f));
        g.setFont (juce::FontOptions (10.0f));
        auto words = legend.removeFromBottom (12.0f);
        g.drawText (Lang::tr ("leise"), words, juce::Justification::left);
        g.drawText (Lang::tr ("laut"), words, juce::Justification::right);
    }

    FLTheme& theme;
    juce::Image background;
    ThemeFocus focus;
    juce::Colour base, panel, txt;
    juce::Rectangle<float> pulse;
    float phase = 0.0f, fade = 1.0f;
};
