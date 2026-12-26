#pragma once
#include <JuceHeader.h>
#include "Lang.h"

// Schwarz, Chrome und Blutrot
namespace Theme
{
    // Dunkles macOS/iOS-Farbschema mit einer Akzentfarbe (Pink aus dem Logo)
    const juce::Colour bg      { 0xff000000 };     // Fensterhintergrund: pures Schwarz (wie iOS/macOS "True Black")
    const juce::Colour sidebar { 0xff000000 };     // Seitenleiste: schwarz, nur feine Trennlinie
    const juce::Colour panel   { 0xff000000 };     // Gruppen verschmelzen mit dem Hintergrund (keine grauen Kaesten)
    const juce::Colour control { 0xff3a3a3c };     // Buttons, Felder (tertiaryFill)
    const juce::Colour line    { 0xff3d3d40 };     // Trennlinien (separator)
    const juce::Colour chrome  { 0xfff5f5f7 };     // Haupttext (label)
    const juce::Colour dim     { 0xff98989f };     // Nebentext (secondaryLabel)
    const juce::Colour red     { 0xffe4066c };     // Akzent
    const juce::Colour redDark { 0xff8a0441 };
    const juce::Colour ok      { 0xff30d158 };
    const juce::Colour warn    { 0xffff9f0a };

    // Kleine Symbole fuer die Seitenleiste (wie in den macOS-Systemeinstellungen):
    // weisses Zeichen auf farbigem, abgerundetem Quadrat
    enum class Symbol { home, display, palette, sliders, layers, update, kick, chip, pads };

    inline void drawSymbol (juce::Graphics& g, Symbol s, juce::Rectangle<float> r, juce::Colour tile)
    {
        juce::ColourGradient grad (tile.brighter (0.18f), r.getX(), r.getY(), tile.darker (0.12f), r.getX(), r.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (r, r.getWidth() * 0.24f);
        auto c = r.reduced (r.getWidth() * 0.22f);
        float u = c.getWidth();
        juce::Path p;
        juce::PathStrokeType stroke (u * 0.12f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (juce::Colours::white);
        switch (s)
        {
            case Symbol::home:
                p.startNewSubPath (c.getX(), c.getY() + u * 0.5f);
                p.lineTo (c.getCentreX(), c.getY() + u * 0.08f);
                p.lineTo (c.getRight(), c.getY() + u * 0.5f);
                g.strokePath (p, stroke);
                g.fillRoundedRectangle (c.getX() + u * 0.18f, c.getY() + u * 0.46f, u * 0.64f, u * 0.5f, u * 0.08f);
                break;
            case Symbol::display:
                g.drawRoundedRectangle (c.getX(), c.getY() + u * 0.1f, u, u * 0.66f, u * 0.1f, u * 0.11f);
                p.addTriangle (c.getX() + u * 0.42f, c.getY() + u * 0.26f, c.getX() + u * 0.42f, c.getY() + u * 0.6f,
                               c.getX() + u * 0.68f, c.getY() + u * 0.43f);
                g.fillPath (p);
                g.fillRoundedRectangle (c.getX() + u * 0.3f, c.getY() + u * 0.86f, u * 0.4f, u * 0.1f, u * 0.05f);
                break;
            case Symbol::palette:
                g.fillEllipse (c);
                g.setColour (tile);
                for (auto d : { juce::Point<float> (0.3f, 0.32f), juce::Point<float> (0.55f, 0.22f),
                                juce::Point<float> (0.74f, 0.42f), juce::Point<float> (0.28f, 0.6f) })
                    g.fillEllipse (c.getX() + u * d.x - u * 0.08f, c.getY() + u * d.y - u * 0.08f, u * 0.16f, u * 0.16f);
                g.fillEllipse (c.getX() + u * 0.55f, c.getY() + u * 0.62f, u * 0.24f, u * 0.24f);
                break;
            case Symbol::sliders:
                for (int i = 0; i < 3; ++i)
                {
                    float x = c.getX() + u * (0.18f + 0.32f * (float) i);
                    g.fillRoundedRectangle (x - u * 0.04f, c.getY(), u * 0.08f, u, u * 0.04f);
                    float y = c.getY() + u * (i == 1 ? 0.25f : i == 0 ? 0.6f : 0.45f);
                    g.fillRoundedRectangle (x - u * 0.14f, y - u * 0.08f, u * 0.28f, u * 0.16f, u * 0.06f);
                }
                break;
            case Symbol::layers:
                for (int i = 2; i >= 0; --i)
                {
                    juce::Path d;
                    float y = c.getY() + u * (0.12f + 0.2f * (float) i);
                    d.addQuadrilateral (c.getCentreX(), y, c.getRight(), y + u * 0.22f, c.getCentreX(), y + u * 0.44f, c.getX(), y + u * 0.22f);
                    g.setColour (juce::Colours::white.withAlpha (i == 0 ? 1.0f : 0.55f));
                    g.fillPath (d);
                }
                break;
            case Symbol::kick:                              // Bassdrum von vorn
                g.drawEllipse (c.reduced (u * 0.04f), u * 0.11f);
                g.fillEllipse (c.reduced (u * 0.3f));
                break;
            case Symbol::pads:                              // 3 x 3 Pads
                for (int i = 0; i < 9; ++i) g.fillRoundedRectangle (juce::Rectangle<float> (u * 0.22f, u * 0.22f).withPosition (c.getX() + u * (0.09f + 0.3f * (float) (i % 3)), c.getY() + u * (0.09f + 0.3f * (float) (i / 3))), u * 0.05f);
                break;
            case Symbol::chip:                              // Chip mit Beinchen (Firmware)
                g.drawRoundedRectangle (c.reduced (u * 0.2f), u * 0.08f, u * 0.1f);
                for (int i = 0; i < 3; ++i)
                {
                    float t = c.getY() + u * (0.32f + 0.18f * (float) i), l = c.getX() + u * (0.32f + 0.18f * (float) i);
                    g.fillRect (c.getX(), t - u * 0.03f, u * 0.18f, u * 0.06f); g.fillRect (c.getRight() - u * 0.18f, t - u * 0.03f, u * 0.18f, u * 0.06f);
                    g.fillRect (l - u * 0.03f, c.getY(), u * 0.06f, u * 0.18f); g.fillRect (l - u * 0.03f, c.getBottom() - u * 0.18f, u * 0.06f, u * 0.18f);
                }
                g.fillRect (c.reduced (u * 0.38f));
                break;
            case Symbol::update:
                g.drawEllipse (c.reduced (u * 0.04f), u * 0.11f);
                p.startNewSubPath (c.getCentreX(), c.getY() + u * 0.24f);
                p.lineTo (c.getCentreX(), c.getY() + u * 0.72f);
                p.startNewSubPath (c.getCentreX() - u * 0.2f, c.getY() + u * 0.52f);
                p.lineTo (c.getCentreX(), c.getY() + u * 0.72f);
                p.lineTo (c.getCentreX() + u * 0.2f, c.getY() + u * 0.52f);
                g.strokePath (p, stroke);
                break;
        }
    }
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

    // Schrift wie bei Apple: Inter (frei, SIL Open Font License) ist dem San Francisco von Apple
    // nachempfunden und sieht auf Mac und Windows gleich aus. Fett = Semibold, Stil Heavy = Bold (Titel).
    inline juce::Typeface::Ptr appleFont (int weight)          // 0 = normal, 1 = semibold, 2 = bold
    {
        static juce::Typeface::Ptr faces[3] = {
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_ttf,  (size_t) BinaryData::InterRegular_ttfSize),
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_ttf, (size_t) BinaryData::InterSemiBold_ttfSize),
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterBold_ttf,     (size_t) BinaryData::InterBold_ttfSize) };
        return faces[juce::jlimit (0, 2, weight)];
    }

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override
        {
            if (f.getTypefaceName() != juce::Font::getDefaultSansSerifFontName())
                return juce::LookAndFeel_V4::getTypefaceForFont (f);
            auto style = f.getTypefaceStyle();
            if (style == "Heavy") return appleFont (2);            // grosse Titel
            return appleFont (f.isBold() ? 1 : 0);
        }

        LookAndFeel()
        {
            setColourScheme ({ bg, panel, panel, line, chrome, red, juce::Colours::white, panel, chrome });
            setColour (juce::ResizableWindow::backgroundColourId, bg);
            setColour (juce::ComboBox::backgroundColourId, control);
            setColour (juce::ComboBox::outlineColourId, line);
            setColour (juce::ComboBox::textColourId, chrome);
            setColour (juce::ComboBox::arrowColourId, dim);
            setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff121214));
            setColour (juce::PopupMenu::highlightedBackgroundColourId, red);
            setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
            setColour (juce::PopupMenu::textColourId, chrome);
            setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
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
            setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff121214));
            setColour (juce::AlertWindow::textColourId, chrome);
        }

        juce::Font getTextButtonFont (juce::TextButton&, int h) override
        {
            return juce::FontOptions (juce::jmin (14.0f, h * 0.45f), juce::Font::plain);
        }
        juce::Font getComboBoxFont (juce::ComboBox&) override  { return juce::FontOptions (13.0f); }
        juce::Font getPopupMenuFont() override                  { return juce::FontOptions (13.5f); }
        juce::Font getLabelFont (juce::Label& l) override       { return l.getFont(); }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
        {
            auto r = b.getLocalBounds().toFloat().reduced (0.5f);
            bool primary = b.getProperties()["hot"];
            float radius = primary ? juce::jmin (12.0f, r.getHeight() * 0.3f) : 7.0f;
            if (! primary)                                  // flach: nur feiner Rand, kein grauer Balken
            {
                float a = ! b.isEnabled() ? 0.08f : down ? 0.5f : over ? 0.38f : 0.22f;
                g.setColour (juce::Colours::white.withAlpha (a));
                g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
                return;
            }
            auto fill = red;
            if (over) fill = fill.brighter (0.1f);
            if (down) fill = fill.darker (0.15f);
            if (! b.isEnabled()) fill = fill.withMultipliedAlpha (0.4f);
            // dezenter Schatten + feiner Glanz oben (wie macOS)
            g.setColour (juce::Colours::black.withAlpha (b.isEnabled() ? 0.25f : 0.1f));
            g.fillRoundedRectangle (r.translated (0.0f, 1.0f), radius);
            juce::ColourGradient grad (fill.brighter (0.06f), 0.0f, r.getY(), fill.darker (0.04f), 0.0f, r.getBottom(), false);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (r, radius);
            g.setColour (juce::Colours::white.withAlpha (b.isEnabled() ? 0.08f : 0.03f));
            g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
        }

        void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
        {
            g.setColour (b.isEnabled() ? juce::Colours::white.withAlpha (0.95f) : dim.withAlpha (0.6f));
            bool primary = b.getProperties()["hot"];
            g.setFont (juce::FontOptions (primary ? 14.5f : 13.0f, primary ? juce::Font::bold : juce::Font::plain));
            if (primary && b.isEnabled()) g.setColour (juce::Colours::white);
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
            g.setColour (box.hasKeyboardFocus (true) ? red.withAlpha (0.8f) : juce::Colours::white.withAlpha (box.isEnabled() ? 0.22f : 0.08f));
            g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, box.hasKeyboardFocus (true) ? 1.5f : 1.0f);
            // Akzent-Quadrat mit Doppelpfeil rechts
            auto tile = juce::Rectangle<float> (r.getRight() - (float) h + 4.0f, r.getY() + 4.0f, (float) h - 8.0f, (float) h - 8.0f);
            g.setColour (box.isEnabled() ? red : dim.withAlpha (0.4f));
            g.fillRoundedRectangle (tile, 5.0f);
            juce::Path p;
            float cx = tile.getCentreX(), cy = tile.getCentreY();
            p.startNewSubPath (cx - 3.5f, cy - 1.8f); p.lineTo (cx, cy - 5.0f); p.lineTo (cx + 3.5f, cy - 1.8f);
            p.startNewSubPath (cx - 3.5f, cy + 1.8f); p.lineTo (cx, cy + 5.0f); p.lineTo (cx + 3.5f, cy + 1.8f);
            g.setColour (juce::Colours::white);
            g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
        {
            label.setBounds (8, 0, box.getWidth() - box.getHeight() - 10, box.getHeight());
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
            for (int i = 3; i > 0; --i)
            {
                g.setColour (juce::Colours::black.withAlpha (0.08f * (float) i));
                g.fillEllipse (pos - 8.0f - (float) i * 0.5f, cy - 7.0f - (float) i * 0.5f + 1.0f, 16.0f + (float) i, 16.0f + (float) i);
            }
            g.setColour (juce::Colours::white);
            g.fillEllipse (pos - 8.5f, cy - 8.5f, 17.0f, 17.0f);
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
            auto sw = juce::Rectangle<float> (0, r.getCentreY() - 12, 40, 24);
            bool on = b.getToggleState();
            g.setColour ((on ? red : juce::Colour (0xff4a4a4e)).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.45f));
            g.fillRoundedRectangle (sw, 12.0f);
            auto knob = juce::Rectangle<float> (on ? sw.getRight() - 22 : sw.getX() + 2, sw.getY() + 2, 20, 20);
            g.setColour (juce::Colours::black.withAlpha (0.25f));
            g.fillEllipse (knob.translated (0.0f, 1.0f).expanded (0.5f));
            g.setColour (juce::Colours::white.withAlpha (over ? 1.0f : 0.97f));
            g.fillEllipse (knob);
            if (b.getButtonText().isNotEmpty())
            {
                g.setColour (b.isEnabled() ? chrome : dim);
                g.setFont (juce::FontOptions (13.0f));
                g.drawText (Lang::tr (b.getButtonText()), r.withTrimmedLeft (50), juce::Justification::centredLeft, true);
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
            g.setColour (juce::Colours::white.withAlpha (0.1f));
            g.drawRect (0, 0, w, h);
        }

        // Eingabefelder: abgerundet, Fokus-Ring in Akzentfarbe (wie macOS)
        void fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& e) override
        {
            g.setColour (e.findColour (juce::TextEditor::backgroundColourId));
            g.fillRoundedRectangle (juce::Rectangle<float> (0, 0, (float) w, (float) h), 7.0f);
        }

        void drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& e) override
        {
            if (! e.isEnabled()) return;
            auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.75f);
            bool focus = e.hasKeyboardFocus (true) && ! e.isReadOnly();
            auto outline = e.findColour (focus ? juce::TextEditor::focusedOutlineColourId : juce::TextEditor::outlineColourId);
            g.setColour (focus ? outline.withAlpha (0.9f) : juce::Colours::white.withAlpha (0.2f));
            g.drawRoundedRectangle (r, 7.0f, focus ? 2.0f : 1.0f);
            if (! focus && outline != line && outline.getRed() > 200)     // roter Rahmen (ungueltiger Link)
            {
                g.setColour (outline);
                g.drawRoundedRectangle (r, 7.0f, 1.2f);
            }
        }

        // Dialoge: flach, ohne grosses Symbol
        void drawAlertBox (juce::Graphics& g, juce::AlertWindow& alert, const juce::Rectangle<int>& textArea, juce::TextLayout& layout) override
        {
            auto r = alert.getLocalBounds().toFloat();
            g.setColour (panel);
            g.fillRect (r);
            g.setColour (juce::Colours::white.withAlpha (0.1f));
            g.drawRect (r, 1.0f);
            layout.draw (g, textArea.toFloat().withTrimmedTop (6.0f));
        }

        int getAlertWindowButtonHeight() override { return 34; }
        juce::Font getAlertWindowTitleFont() override   { return juce::FontOptions (15.0f, juce::Font::bold); }
        juce::Font getAlertWindowMessageFont() override { return juce::FontOptions (13.0f); }
        juce::Font getAlertWindowFont() override        { return juce::FontOptions (13.0f); }

        void drawCallOutBoxBackground (juce::CallOutBox&, juce::Graphics& g, const juce::Path& path, juce::Image&) override
        {
            g.setColour (panel);
            g.fillPath (path);
            g.setColour (line);
            g.strokePath (path, juce::PathStrokeType (1.0f));
        }
    };
}
