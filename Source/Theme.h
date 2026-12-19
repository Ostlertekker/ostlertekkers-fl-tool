#pragma once
#include <JuceHeader.h>
#include "Lang.h"

// Schwarz, Chrome und Blutrot
namespace Theme
{
    // Neutrales, ruhiges Dunkel mit einer Akzentfarbe (Pink aus dem Logo)
    const juce::Colour bg      { 0xff161618 };     // Fensterhintergrund
    const juce::Colour sidebar { 0xff1c1c1f };
    const juce::Colour panel   { 0xff222226 };     // Karten
    const juce::Colour control { 0xff2c2c31 };     // Buttons, Felder
    const juce::Colour line    { 0xff313137 };     // Trennlinien, Rahmen
    const juce::Colour chrome  { 0xffececf0 };     // Haupttext
    const juce::Colour dim     { 0xff9a9aa3 };     // Nebentext
    const juce::Colour red     { 0xffe4066c };     // Akzent
    const juce::Colour redDark { 0xff8a0441 };
    const juce::Colour ok      { 0xff3ccf6e };
    const juce::Colour warn    { 0xffffb020 };
    const juce::Colour led     { 0xffff2020 };

    inline juce::Image logo()
    {
        static juce::Image img = juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
        return img;
    }

    inline juce::Image flToolMark()   // "FL TOOL" aus den Buchstaben des Logos
    {
        static juce::Image img = juce::ImageCache::getFromMemory (BinaryData::fltool_png, BinaryData::fltool_pngSize);
        return img;
    }

    // Dunkle Farbschlieren wie Oel auf Wasser (t = Zeit, bewegt die Schlieren)
    inline void paintOil (juce::Graphics& g, juce::Rectangle<float> r, float t, int style = 0)
    {
        g.setColour (bg);
        g.fillRect (r);
        const juce::uint32 oil[]  = { 0xff3a0a10, 0xff1a1c22, 0xff4a4e58, 0xff230408, 0xff2b2e36 };
        const juce::uint32 pink[] = { 0xff5a0230, 0xff1a1c22, 0xffe4066c, 0xff2a0418, 0xff2b2e36 };
        if (style == 1) return;                                   // nur Schwarz
        for (int i = 0; i < 5; ++i)
        {
            auto col = juce::Colour (style == 2 ? pink[i] : oil[i]);
            float alpha = (style == 2 && i == 2) ? 0.35f : 0.85f;
            float a = t * (0.07f + 0.03f * (float) i) + (float) i * 1.9f;
            float cx = r.getCentreX() + std::cos (a) * r.getWidth() * 0.32f;
            float cy = r.getCentreY() + std::sin (a * 1.3f) * r.getHeight() * 0.3f;
            float rad = r.getWidth() * (0.35f + 0.08f * std::sin (t * 0.4f + (float) i));
            juce::ColourGradient cg (col.withAlpha (alpha), cx, cy, col.withAlpha (0.0f), cx + rad, cy, true);
            g.setGradientFill (cg);
            g.fillRect (r);
        }
    }

    inline void chromeText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
                            float height, float shimmer = 0.0f)
    {
        juce::Font f (juce::FontOptions (height, juce::Font::bold));
        juce::GlyphArrangement ga;
        ga.addFittedText (f, text, area.getX(), area.getY(), area.getWidth(), area.getHeight(),
                          juce::Justification::centred, 1, 0.7f);
        juce::Path p;
        ga.createPath (p);
        auto b = p.getBounds();
        float s = b.getHeight() * shimmer;
        juce::ColourGradient cg (juce::Colour (0xfff6f8fb), b.getX(), b.getY() - s,
                                 juce::Colour (0xff3a3d44), b.getX(), b.getBottom() - s, false);
        cg.addColour (0.42, juce::Colour (0xffb9bec8));
        cg.addColour (0.50, juce::Colour (0xff4b4f58));
        cg.addColour (0.56, juce::Colour (0xffe9edf3));
        cg.addColour (0.80, juce::Colour (0xff8c919b));
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.fillPath (p, juce::AffineTransform::translation (3.0f, 4.0f));
        g.setGradientFill (cg);
        g.fillPath (p);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
    }

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel()
        {
            setColourScheme ({ bg, panel, panel, line, chrome, red, juce::Colours::white, panel, chrome });
            setColour (juce::ResizableWindow::backgroundColourId, bg);
            setColour (juce::ComboBox::backgroundColourId, control);
            setColour (juce::ComboBox::outlineColourId, line);
            setColour (juce::ComboBox::textColourId, chrome);
            setColour (juce::ComboBox::arrowColourId, dim);
            setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff26262b));
            setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff3a3a42));
            setColour (juce::PopupMenu::textColourId, chrome);
            setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff1b1b1e));
            setColour (juce::TextEditor::outlineColourId, line);
            setColour (juce::TextEditor::focusedOutlineColourId, red);
            setColour (juce::TextEditor::textColourId, chrome);
            setColour (juce::TextEditor::highlightColourId, red.withAlpha (0.35f));
            setColour (juce::CaretComponent::caretColourId, chrome);
            setColour (juce::Slider::thumbColourId, juce::Colours::white);
            setColour (juce::Slider::trackColourId, red);
            setColour (juce::Slider::backgroundColourId, line);
            setColour (juce::Slider::textBoxTextColourId, dim);
            setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
            setColour (juce::Label::textColourId, chrome);
            setColour (juce::TextButton::textColourOffId, chrome);
            setColour (juce::TextButton::textColourOnId, chrome);
            setColour (juce::ScrollBar::thumbColourId, juce::Colour (0xff4a4a52));
            setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff2c2c31));
            setColour (juce::TooltipWindow::textColourId, chrome);
            setColour (juce::TooltipWindow::outlineColourId, line);
            setColour (juce::AlertWindow::backgroundColourId, panel);
            setColour (juce::AlertWindow::textColourId, chrome);
        }

        juce::Font getTextButtonFont (juce::TextButton&, int h) override
        {
            return juce::FontOptions (juce::jmin (14.0f, h * 0.45f), juce::Font::plain);
        }
        juce::Font getComboBoxFont (juce::ComboBox&) override  { return juce::FontOptions (13.5f); }
        juce::Font getPopupMenuFont() override                  { return juce::FontOptions (14.0f); }
        juce::Font getLabelFont (juce::Label& l) override       { return l.getFont(); }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
        {
            auto r = b.getLocalBounds().toFloat().reduced (0.5f);
            bool primary = b.getProperties()["hot"];
            auto fill = primary ? red : control;
            if (over) fill = fill.brighter (0.08f);
            if (down) fill = fill.darker (0.12f);
            if (! b.isEnabled()) fill = fill.withMultipliedAlpha (0.45f);
            g.setColour (fill);
            g.fillRoundedRectangle (r, 6.0f);
            if (! primary)
            {
                g.setColour (line.brighter (0.1f));
                g.drawRoundedRectangle (r, 6.0f, 1.0f);
            }
        }

        void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
        {
            g.setColour (b.isEnabled() ? juce::Colours::white.withAlpha (0.95f) : dim.withAlpha (0.6f));
            bool primary = b.getProperties()["hot"];
            g.setFont (juce::FontOptions (primary ? 15.0f : 13.5f, primary ? juce::Font::bold : juce::Font::plain));
            g.drawText (Lang::tr (b.getButtonText()), b.getLocalBounds().reduced (10, 0), juce::Justification::centred, true);
        }

        // Beschriftungen: beim Anzeigen uebersetzen (nicht bei Eingabefeldern)
        void drawLabel (juce::Graphics& g, juce::Label& label) override
        {
            g.fillAll (label.findColour (juce::Label::backgroundColourId));
            if (label.isBeingEdited()) return;
            auto alpha = label.isEnabled() ? 1.0f : 0.5f;
            auto font = getLabelFont (label);
            g.setColour (label.findColour (juce::Label::textColourId).withMultipliedAlpha (alpha));
            g.setFont (font);
            auto area = getLabelBorderSize (label).subtractedFrom (label.getLocalBounds());
            auto text = label.isEditable() ? label.getText() : Lang::tr (label.getText());
            g.drawFittedText (text, area, label.getJustificationType(),
                              juce::jmax (1, (int) ((float) area.getHeight() / font.getHeight())), label.getMinimumHorizontalScale());
        }

        void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted,
                                bool isTicked, bool hasSubMenu, const juce::String& text, const juce::String& shortcutKeyText,
                                const juce::Drawable* icon, const juce::Colour* textColour) override
        {
            juce::LookAndFeel_V4::drawPopupMenuItem (g, area, isSeparator, isActive, isHighlighted, isTicked, hasSubMenu,
                                                     Lang::tr (text), shortcutKeyText, icon, textColour);
        }

        void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
        {
            auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
            g.setColour (box.isEnabled() ? control : control.withMultipliedAlpha (0.5f));
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (box.hasKeyboardFocus (true) ? red : line.brighter (0.1f));
            g.drawRoundedRectangle (r, 6.0f, 1.0f);
            juce::Path p;
            float cx = (float) w - 16.0f, cy = h * 0.5f;
            p.startNewSubPath (cx - 4, cy - 2);
            p.lineTo (cx, cy + 2);
            p.lineTo (cx + 4, cy - 2);
            g.setColour (dim);
            g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
        {
            label.setBounds (8, 0, box.getWidth() - 34, box.getHeight());
            label.setFont (getComboBoxFont (box));
        }

        void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                               juce::Slider::SliderStyle, juce::Slider& s) override
        {
            float cy = y + h * 0.5f;
            auto track = juce::Rectangle<float> ((float) x, cy - 2.0f, (float) w, 4.0f);
            g.setColour (line.brighter (0.15f));
            g.fillRoundedRectangle (track, 2.0f);
            g.setColour (s.isEnabled() ? red : dim);
            g.fillRoundedRectangle (track.withRight (pos), 2.0f);
            g.setColour (juce::Colours::black.withAlpha (0.3f));
            g.fillEllipse (pos - 8.0f, cy - 7.0f, 16.0f, 16.0f);
            g.setColour (juce::Colours::white);
            g.fillEllipse (pos - 8.0f, cy - 8.0f, 16.0f, 16.0f);
        }

        juce::Slider::SliderLayout getSliderLayout (juce::Slider& s) override
        {
            juce::Slider::SliderLayout l;
            auto r = s.getLocalBounds();
            if (s.getTextBoxPosition() == juce::Slider::TextBoxRight)
                l.textBoxBounds = r.removeFromRight (52);
            l.sliderBounds = r.reduced (9, 0);
            return l;
        }

        // Schalter (iOS-artig) statt Haekchen
        void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
        {
            auto r = b.getLocalBounds().toFloat();
            auto sw = juce::Rectangle<float> (0, r.getCentreY() - 11, 38, 22);
            bool on = b.getToggleState();
            g.setColour ((on ? red : juce::Colour (0xff3a3a41)).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.45f));
            g.fillRoundedRectangle (sw, 11.0f);
            auto knob = juce::Rectangle<float> (on ? sw.getRight() - 20 : sw.getX() + 2, sw.getY() + 2, 18, 18);
            g.setColour (juce::Colours::white.withAlpha (over ? 1.0f : 0.95f));
            g.fillEllipse (knob);
            if (b.getButtonText().isNotEmpty())
            {
                g.setColour (b.isEnabled() ? chrome : dim);
                g.setFont (juce::FontOptions (13.5f));
                g.drawText (Lang::tr (b.getButtonText()), r.withTrimmedLeft (48), juce::Justification::centredLeft, true);
            }
        }

        void drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                            int thumbStart, int thumbSize, bool over, bool) override
        {
            auto t = vertical ? juce::Rectangle<float> ((float) x + w * 0.3f, (float) thumbStart, w * 0.4f, (float) thumbSize)
                              : juce::Rectangle<float> ((float) thumbStart, (float) y + h * 0.3f, (float) thumbSize, h * 0.4f);
            g.setColour (juce::Colour (0xff55555e).withAlpha (over ? 0.9f : 0.6f));
            g.fillRoundedRectangle (t, juce::jmin (t.getWidth(), t.getHeight()) * 0.5f);
        }

        void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
        {
            g.fillAll (findColour (juce::PopupMenu::backgroundColourId));
            g.setColour (line);
            g.drawRect (0, 0, w, h);
        }

        // Dialoge: flach, ohne grosses Symbol
        void drawAlertBox (juce::Graphics& g, juce::AlertWindow& alert, const juce::Rectangle<int>& textArea, juce::TextLayout& layout) override
        {
            auto r = alert.getLocalBounds().toFloat();
            g.setColour (panel);
            g.fillRect (r);
            g.setColour (line);
            g.drawRect (r, 1.0f);
            g.setColour (red);
            g.fillRect (r.removeFromTop (3.0f));
            layout.draw (g, textArea.toFloat().withTrimmedTop (6.0f));
        }

        int getAlertWindowButtonHeight() override { return 34; }
        juce::Font getAlertWindowTitleFont() override   { return juce::FontOptions (17.0f, juce::Font::bold); }
        juce::Font getAlertWindowMessageFont() override { return juce::FontOptions (14.0f); }
        juce::Font getAlertWindowFont() override        { return juce::FontOptions (14.0f); }

        void drawCallOutBoxBackground (juce::CallOutBox&, juce::Graphics& g, const juce::Path& path, juce::Image&) override
        {
            g.setColour (panel);
            g.fillPath (path);
            g.setColour (line);
            g.strokePath (path, juce::PathStrokeType (1.0f));
        }
    };
}
