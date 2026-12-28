#pragma once
#include <JuceHeader.h>
#include "Lang.h"

// Schwarz, Chrome und Blutrot
namespace Theme
{
    // Dunkles macOS-Farbschema mit einer Akzentfarbe (Pink aus dem Logo). Vier Ebenen: Seitenleiste, Inhalt, Karte, Bedienelement.
    // Die Flaechen sind umschaltbar (Einstellungen -> Erscheinungsbild): Anthrazit oder tiefes Schwarz
    inline juce::Colour bg      { 0xff1c1c1e };     // Inhalt
    inline juce::Colour sidebar { 0xff28282b };     // Seitenleiste
    inline juce::Colour card    { 0xff272729 };     // Karten
    inline juce::Colour panel   { 0xff272729 };     // Listen und Flaechen in Karten
    inline juce::Colour raised  { 0xff313134 };     // Dialoge, Menues
    const juce::Colour control { 0xff3a3a3c };     // Buttons, Felder (tertiaryFill)
    const juce::Colour line    { 0xff3d3d40 };     // Trennlinien (separator)
    constexpr float cardRadius = 14.0f, controlRadius = 8.0f, barRadius = 16.0f;
    // Knoepfe und Auswahlfelder: rund wie im aktuellen macOS, sehr kleine Tasten nur leicht gerundet
    inline float pill (juce::Rectangle<float> r) { return r.getWidth() < r.getHeight() * 1.5f ? juce::jmin (7.0f, r.getHeight() * 0.3f) : juce::jmin (20.0f, r.getHeight() * 0.5f); }
    inline void setTone (bool black)
    {
        bg = juce::Colour (black ? 0xff000000 : 0xff1c1c1e); sidebar = juce::Colour (black ? 0xff151517 : 0xff28282b);
        card = panel = juce::Colour (black ? 0xff161618 : 0xff272729); raised = juce::Colour (black ? 0xff232326 : 0xff313134);
    }
    // Karte: eine ruhige Flaeche ohne Rahmen, ueberall gleich
    inline void paintCard (juce::Graphics& g, juce::Rectangle<float> r, bool hover = false, float radius = cardRadius)
    {
        g.setColour (hover ? card.brighter (0.06f) : card); g.fillRoundedRectangle (r, radius);
    }
    const juce::Colour chrome  { 0xfff5f5f7 };     // Haupttext (label)
    const juce::Colour dim     { 0xff98989f };     // Nebentext (secondaryLabel)
    const juce::Colour red     { 0xffe4066c };     // Akzent
    const juce::Colour redDark { 0xff8a0441 };
    const juce::Colour ok      { 0xff30d158 };
    const juce::Colour warn    { 0xffff9f0a };

    // Kleine Symbole fuer die Seitenleiste (wie in den macOS-Systemeinstellungen):
    // weisses Zeichen auf farbiger Kachel mit leichtem Verlauf
    enum class Symbol { home, display, palette, sliders, layers, update, kick, chip, pads, gear, bars, folder };

    inline void drawSymbol (juce::Graphics& g, Symbol s, juce::Rectangle<float> r, juce::Colour tile)
    {
        const auto ground = tile.darker (0.12f); const auto ink = juce::Colours::white;
        g.setGradientFill (juce::ColourGradient (tile.brighter (0.10f), r.getX(), r.getY(), tile.darker (0.22f), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, r.getWidth() * 0.27f);
        auto c = r.reduced (r.getWidth() * 0.23f);
        float u = c.getWidth();
        juce::Path p;
        juce::PathStrokeType stroke (u * 0.12f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (ink);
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
                g.setColour (ground);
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
                    g.setColour (ink.withAlpha (i == 0 ? 1.0f : 0.5f));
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
            case Symbol::gear:
                for (int i = 0; i < 8; ++i)
                {
                    juce::Path t; t.addRoundedRectangle (-u * 0.09f, -u * 0.5f, u * 0.18f, u * 0.26f, u * 0.04f);
                    g.fillPath (t, juce::AffineTransform::rotation ((float) i * juce::MathConstants<float>::twoPi / 8.0f).translated (c.getCentre()));
                }
                g.drawEllipse (c.reduced (u * 0.2f), u * 0.16f);
                break;
            case Symbol::bars:                              // Pegel (NovaStage)
                for (int i = 0; i < 4; ++i)
                {
                    const float h = u * (i == 0 ? 0.4f : i == 1 ? 0.8f : i == 2 ? 1.0f : 0.55f);
                    g.fillRoundedRectangle (c.getX() + u * (0.04f + 0.25f * (float) i), c.getCentreY() - h * 0.5f, u * 0.15f, h, u * 0.07f);
                }
                break;
            case Symbol::folder:
                g.fillRoundedRectangle (c.getX(), c.getY() + u * 0.12f, u * 0.46f, u * 0.3f, u * 0.08f);
                g.fillRoundedRectangle (c.getX(), c.getY() + u * 0.24f, u, u * 0.64f, u * 0.1f);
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

    // Beide Logos in 4K-Breite fuer die Seitenleiste. Nicht zwischengespeichert: GlitchLogo verkleinert sie einmal auf die gebrauchte Groesse
    inline juce::Image logo4k()    { return juce::ImageFileFormat::loadFrom (BinaryData::logo_4k_png, (size_t) BinaryData::logo_4k_pngSize); }
    inline juce::Image logoBwk4k() { return juce::ImageFileFormat::loadFrom (BinaryData::logo_bwk_4k_png, (size_t) BinaryData::logo_bwk_4k_pngSize); }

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

    // Schrift: auf dem Mac die Systemschrift (San Francisco), die jeder Mac mitbringt. Unter Windows Inter (frei, SIL Open
    // Font License), die ihr nachempfunden ist. Fett = Semibold, Stil Heavy = Bold (Titel).
    inline juce::Typeface::Ptr appleFont (int weight)          // 0 = normal, 1 = semibold, 2 = bold
    {
        auto load = [] (const char* style, const void* data, int size)
        {
           #if JUCE_MAC
            if (auto t = juce::Typeface::createSystemTypefaceFor (juce::Font (juce::FontOptions (".AppleSystemUIFont", style, 13.0f))); t != nullptr) return t;
           #else
            juce::ignoreUnused (style);
           #endif
            return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
        };
        static juce::Typeface::Ptr faces[3] = { load ("Regular",  BinaryData::InterRegular_ttf,  BinaryData::InterRegular_ttfSize),
                                                load ("Semibold", BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize),
                                                load ("Bold",     BinaryData::InterBold_ttf,     BinaryData::InterBold_ttfSize) };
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

        LookAndFeel() { applyColours(); }
        void applyColours()                                  // nach Theme::setTone noch einmal aufrufen
        {
            setColourScheme ({ bg, panel, panel, line, chrome, red, juce::Colours::white, panel, chrome });
            setColour (juce::ResizableWindow::backgroundColourId, bg);
            setColour (juce::ComboBox::backgroundColourId, control);
            setColour (juce::ComboBox::outlineColourId, line);
            setColour (juce::ComboBox::textColourId, chrome);
            setColour (juce::ComboBox::arrowColourId, dim);
            setColour (juce::PopupMenu::backgroundColourId, raised.withAlpha (0.99f));   // nicht deckend: runde Ecken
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
            setColour (juce::AlertWindow::backgroundColourId, raised);
            setColour (juce::AlertWindow::textColourId, chrome);
        }

        juce::Font getTextButtonFont (juce::TextButton&, int h) override
        {
            return juce::FontOptions (juce::jmin (14.0f, h * 0.5f), juce::Font::plain);
        }
        juce::Font getComboBoxFont (juce::ComboBox&) override  { return juce::FontOptions (14.0f); }
        juce::Font getPopupMenuFont() override                  { return juce::FontOptions (14.5f); }
        juce::Font getLabelFont (juce::Label& l) override       { return l.getFont(); }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
        {
            auto r = b.getLocalBounds().toFloat().reduced (0.5f);
            bool primary = b.getProperties()["hot"];
            const float radius = pill (r);
            if (! primary)                                  // ruhige Flaeche, wird beim Zeigen etwas heller
            {
                const float a = ! b.isEnabled() ? 0.035f : down ? 0.24f : over ? 0.17f : 0.12f;
                g.setColour (juce::Colours::white.withAlpha (a)); g.fillRoundedRectangle (r, radius);
                if (b.hasKeyboardFocus (false)) { g.setColour (red.withAlpha (0.8f)); g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.5f); }
                return;
            }
            auto fill = red;
            if (over) fill = fill.brighter (0.1f);
            if (down) fill = fill.darker (0.15f);
            if (! b.isEnabled()) fill = fill.withMultipliedAlpha (0.4f);
            g.setColour (fill); g.fillRoundedRectangle (r, radius);
            if (b.hasKeyboardFocus (false)) { g.setColour (juce::Colours::white.withAlpha (0.5f)); g.drawRoundedRectangle (r.reduced (1.0f), radius - 1.0f, 1.5f); }
        }

        void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
        {
            g.setColour (b.isEnabled() ? juce::Colours::white.withAlpha (0.95f) : dim.withAlpha (0.6f));
            bool primary = b.getProperties()["hot"];
            g.setFont (juce::FontOptions (primary && b.getHeight() > 34 ? 15.0f : 14.0f, primary ? juce::Font::bold : juce::Font::plain));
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
            if (isHighlighted && isActive && ! isSeparator)
            {
                g.setColour (red); g.fillRoundedRectangle (area.toFloat().reduced (5.0f, 1.0f), 7.0f);
                isHighlighted = false; static const juce::Colour white = juce::Colours::white; textColour = &white;
            }
            juce::LookAndFeel_V4::drawPopupMenuItem (g, area, isSeparator, isActive, isHighlighted, isTicked, hasSubMenu,
                                                     Lang::tr (text), shortcutKeyText, icon, textColour);
        }

        void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
        {
            auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
            const bool over = box.isMouseOver (true) && box.isEnabled();
            const float radius = pill (r);
            g.setColour (juce::Colours::white.withAlpha (! box.isEnabled() ? 0.035f : over ? 0.17f : 0.12f)); g.fillRoundedRectangle (r, radius);
            if (box.hasKeyboardFocus (true)) { g.setColour (red.withAlpha (0.8f)); g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.5f); }
            auto tile = juce::Rectangle<float> (r.getRight() - (float) h + 2.0f, r.getY(), (float) h - 4.0f, r.getHeight());   // Doppelpfeil rechts, wie bei macOS
            juce::Path p;
            float cx = tile.getCentreX(), cy = tile.getCentreY();
            p.startNewSubPath (cx - 3.5f, cy - 1.8f); p.lineTo (cx, cy - 5.0f); p.lineTo (cx + 3.5f, cy - 1.8f);
            p.startNewSubPath (cx - 3.5f, cy + 1.8f); p.lineTo (cx, cy + 5.0f); p.lineTo (cx + 3.5f, cy + 1.8f);
            g.setColour (box.isEnabled() ? chrome.withAlpha (0.8f) : dim.withAlpha (0.4f));
            g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
        {
            label.setBounds (10, 0, box.getWidth() - box.getHeight() - 12, box.getHeight());
            label.setFont (getComboBoxFont (box));
        }

        void drawComboBoxTextWhenNothingSelected (juce::Graphics& g, juce::ComboBox& box, juce::Label& label) override
        {
            g.setColour (dim); g.setFont (getComboBoxFont (box));          // an derselben Stelle wie ein gewaehlter Eintrag
            g.drawText (Lang::tr (box.getTextWhenNothingSelected()), getLabelBorderSize (label).subtractedFrom (label.getBounds()), juce::Justification::centredLeft, true);
        }

        void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                               juce::Slider::SliderStyle, juce::Slider& s) override
        {
            float cy = y + h * 0.5f;
            auto track = juce::Rectangle<float> ((float) x, cy - 2.0f, (float) w, 4.0f);
            g.setColour (juce::Colours::white.withAlpha (0.16f));
            g.fillRoundedRectangle (track, 2.0f);
            g.setColour (s.isEnabled() ? red : dim);
            g.fillRoundedRectangle (track.withRight (pos), 2.0f);
            for (int i = 3; i > 0; --i)
            {
                g.setColour (juce::Colours::black.withAlpha (0.08f * (float) i));
                g.fillRoundedRectangle (pos - 11.0f - (float) i * 0.5f, cy - 7.5f - (float) i * 0.5f + 1.0f, 22.0f + (float) i, 15.0f + (float) i, 7.5f + (float) i * 0.5f);
            }
            g.setColour (juce::Colours::white);
            g.fillRoundedRectangle (pos - 11.0f, cy - 7.5f, 22.0f, 15.0f, 7.5f);       // laengliche Kappe wie im aktuellen macOS
        }

        juce::Slider::SliderLayout getSliderLayout (juce::Slider& s) override
        {
            juce::Slider::SliderLayout l;
            auto r = s.getLocalBounds();
            if (s.getTextBoxPosition() == juce::Slider::TextBoxRight)
                l.textBoxBounds = r.removeFromRight (52);
            l.sliderBounds = r.reduced (11, 0);
            return l;
        }

        // Schalter (iOS-artig) statt Haekchen
        void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
        {
            auto r = b.getLocalBounds().toFloat();
            auto sw = juce::Rectangle<float> (b.getButtonText().isEmpty() && r.getWidth() < 60.0f ? r.getRight() - 42.0f : 0.0f, r.getCentreY() - 11.5f, 42, 23);     // allein in der Zeile: buendig rechts
            const bool on = b.getToggleState(); const float want = on ? 1.0f : 0.0f;
            float at = (float) (double) b.getProperties().getWithDefault ("pos", want);
            if (! b.isShowing()) at = want;                  // Standbild / unsichtbar: gleich am Ziel
            else if (std::abs (want - at) < 0.04f) at = want;
            else
            {
                at += (want - at) * 0.34f;
                juce::Timer::callAfterDelay (14, [safe = juce::Component::SafePointer<juce::ToggleButton> (&b)] { if (safe != nullptr) safe->repaint(); });
            }
            b.getProperties().set ("pos", at);
            g.setColour (juce::Colour (0xff545458).interpolatedWith (red, at).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.45f));
            g.fillRoundedRectangle (sw, 11.5f);
            auto knob = juce::Rectangle<float> (sw.getX() + 2.0f + 13.0f * at, sw.getY() + 2, 25, 19);
            g.setColour (juce::Colours::black.withAlpha (0.18f));
            g.fillRoundedRectangle (knob.translated (0.0f, 0.8f).expanded (0.4f), 9.9f);
            g.setColour (juce::Colours::white.withAlpha (over ? 1.0f : 0.97f));
            g.fillRoundedRectangle (knob, 9.5f);
            if (b.getButtonText().isNotEmpty())
            {
                g.setColour (b.isEnabled() ? chrome : dim);
                g.setFont (juce::FontOptions (14.0f));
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
            auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
            if (! juce::Desktop::canUseSemiTransparentWindows()) g.fillAll (raised);
            g.setColour (raised); g.fillRoundedRectangle (r, 11.0f);
            g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (r.reduced (0.5f), 10.5f, 1.0f);
        }

        // Eingabefelder: abgerundet, Fokus-Ring in Akzentfarbe (wie macOS)
        void fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& e) override
        {
            g.setColour (juce::Colours::white.withAlpha (0.07f).overlaidWith (e.findColour (juce::TextEditor::backgroundColourId)));
            g.fillRoundedRectangle (juce::Rectangle<float> (0, 0, (float) w, (float) h), controlRadius);
        }

        void drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& e) override
        {
            if (! e.isEnabled()) return;
            auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.75f);
            bool focus = e.hasKeyboardFocus (true) && ! e.isReadOnly();
            auto outline = e.findColour (focus ? juce::TextEditor::focusedOutlineColourId : juce::TextEditor::outlineColourId);
            g.setColour (focus ? outline.withAlpha (0.9f) : juce::Colours::white.withAlpha (0.09f));
            g.drawRoundedRectangle (r, controlRadius - 0.5f, focus ? 2.0f : 1.0f);
            if (! focus && outline != line && outline.getRed() > 200)     // roter Rahmen (ungueltiger Link)
            {
                g.setColour (outline);
                g.drawRoundedRectangle (r, controlRadius - 0.5f, 1.2f);
            }
        }

        // Dialoge: flach, ohne grosses Symbol
        void drawAlertBox (juce::Graphics& g, juce::AlertWindow& alert, const juce::Rectangle<int>& textArea, juce::TextLayout& layout) override
        {
            auto r = alert.getLocalBounds().toFloat();
            g.setColour (raised);
            g.fillRect (r);
            g.setColour (juce::Colours::white.withAlpha (0.1f));
            g.drawRect (r, 1.0f);
            layout.draw (g, textArea.toFloat().withTrimmedTop (6.0f));
        }

        int getAlertWindowButtonHeight() override { return 30; }
        juce::Font getAlertWindowTitleFont() override   { return juce::FontOptions (15.0f, juce::Font::bold); }
        juce::Font getAlertWindowMessageFont() override { return juce::FontOptions (14.0f); }
        juce::Font getAlertWindowFont() override        { return juce::FontOptions (14.0f); }

        void drawCallOutBoxBackground (juce::CallOutBox&, juce::Graphics& g, const juce::Path& path, juce::Image&) override
        {
            g.setColour (raised);
            g.fillPath (path);
            g.setColour (line);
            g.strokePath (path, juce::PathStrokeType (1.0f));
        }
    };
}
