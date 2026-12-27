#pragma once
#include <JuceHeader.h>
#include "Theme.h"
#include "Text.h"

// Einheitliche Bausteine fuer alle Seiten: Abschnitte mit Karten, Zeilen "Beschriftung links,
// Bedienelement rechts", scrollbare Seiten. Damit sieht jede Seite gleich und aufgeraeumt aus.
namespace Ui
{
    inline juce::Label& caption (juce::Label& l, float size = 12.5f, juce::Colour c = Theme::dim)
    {
        l.setFont (juce::FontOptions (size));
        l.setColour (juce::Label::textColourId, c);
        l.setJustificationType (juce::Justification::topLeft);
        l.setMinimumHorizontalScale (1.0f);
        l.setBorderSize ({});
        return l;
    }

    // Eine Zeile in einer Karte
    class Row : public juce::Component
    {
    public:
        // controlWidth > 0: Bedienelement rechts; 0: Bedienelement ueber die ganze Breite unter dem Titel
        Row (const juce::String& title, const juce::String& description, juce::Component* c, int controlWidth, int customHeight = 0)
            : control (c), width (controlWidth), height (customHeight)
        {
            titleLabel.setText (title, juce::dontSendNotification);
            titleLabel.setFont (juce::FontOptions (13.5f));
            titleLabel.setColour (juce::Label::textColourId, Theme::chrome);
            titleLabel.setInterceptsMouseClicks (false, false);
            titleLabel.setBorderSize ({});
            descLabel.setBorderSize ({});
            descLabel.setText (description, juce::dontSendNotification);
            caption (descLabel, 11.5f);
            descLabel.setInterceptsMouseClicks (false, false);
            addAndMakeVisible (titleLabel);
            addChildComponent (descLabel);
            descLabel.setVisible (description.isNotEmpty());
            if (control != nullptr) addAndMakeVisible (control);
        }

        void setDescription (const juce::String& d)
        {
            descLabel.setText (d, juce::dontSendNotification);
            descLabel.setVisible (d.isNotEmpty());
        }

        int idealHeight (int totalWidth) const
        {
            if (height > 0) return height;
            if (width == 0) return 9 + 18 + descLines (totalWidth - 32) * 15 + (control != nullptr ? control->getHeight() + 7 : 0) + 10;
            return juce::jmax (44, 18 + descLines (totalWidth - controlWidthFor (totalWidth - 32) - 48) * 15 + 16);   // 44 = Apple-Zeilenhoehe
        }

        // Bedienelement nimmt hoechstens 55 % der Zeile, damit die Beschriftung lesbar bleibt
        int controlWidthFor (int rowWidth) const { return juce::jmin (width, (int) (rowWidth * 0.55f)); }

        int descLines (int textW) const
        {
            if (! descLabel.isVisible()) return 0;
            float w = juce::GlyphArrangement::getStringWidth (descLabel.getFont(), descLabel.getText());
            return juce::jmax (1, (int) std::ceil (w / (float) juce::jmax (120, textW)));
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (16, 0);
            if (width < 0) return;                                  // freier Inhalt (setzt die Karte)
            if (width == 0)
            {
                r.removeFromTop (9);
                titleLabel.setBounds (r.removeFromTop (18));
                int lines = descLines (r.getWidth());
                if (lines > 0) descLabel.setBounds (r.removeFromTop (lines * 15));
                r.removeFromTop (7);
                if (control != nullptr) control->setBounds (r.removeFromTop (control->getHeight()));
                return;
            }
            auto right = r.removeFromRight (controlWidthFor (r.getWidth()));
            r.removeFromRight (16);
            int lines = descLines (r.getWidth());
            auto text = r.withSizeKeepingCentre (r.getWidth(), 18 + lines * 15);
            titleLabel.setBounds (text.removeFromTop (18));
            if (lines > 0) descLabel.setBounds (text);
            if (control != nullptr)
            {
                int ch = juce::jmin (control->getHeight() > 0 ? control->getHeight() : 28, getHeight() - 12);
                control->setBounds (right.withSizeKeepingCentre (right.getWidth(), ch));
            }
        }

        juce::Component* control;
        int width, height;
        juce::Label titleLabel, descLabel;
    };

    // Karte mit Zeilen und Trennlinien
    class Card : public juce::Component
    {
    public:
        Row* add (const juce::String& title, const juce::String& desc, juce::Component* control, int controlWidth = 240, int h = 0)
        {
            if (control != nullptr && control->getHeight() == 0)
                control->setSize (controlWidth > 0 ? controlWidth : 300, 28);
            auto* r = rows.add (new Row (title, desc, control, controlWidth, h));
            addAndMakeVisible (r);
            return r;
        }

        // freier Inhalt ueber die ganze Breite (z. B. Vorschau, Gruppen)
        juce::Component* addCustom (juce::Component* c, int h)
        {
            auto* r = rows.add (new Row ({}, {}, nullptr, -1, h));
            r->titleLabel.setVisible (false);
            r->addAndMakeVisible (c);
            customs[r] = c;
            addAndMakeVisible (r);
            return c;
        }

        int idealHeight (int w) const
        {
            int h = 0;
            for (auto* r : rows) if (r->isVisible()) h += r->idealHeight (w);
            return h;
        }

        void paint (juce::Graphics& g) override
        {
            // Gruppe wie in den macOS-Einstellungen: ruhige Flaeche mit feiner Kontur, Zeilen durch Haarlinien getrennt
            auto r = getLocalBounds().toFloat();
            if (r.getHeight() < 2.0f) return;
            if (! plain) Theme::paintCard (g, r);
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            bool first = true;
            for (auto* row : rows)
            {
                if (! row->isVisible()) continue;
                if (! first) g.fillRect (16.0f, (float) row->getY() - 0.5f, r.getWidth() - 32.0f, 0.75f);   // eingerueckte Haarlinie
                first = false;
            }
        }

        void resized() override
        {
            int y = 0;
            for (auto* r : rows)
            {
                if (! r->isVisible()) continue;
                int h = r->idealHeight (getWidth());
                r->setBounds (0, y, getWidth(), h);
                if (auto it = customs.find (r); it != customs.end())
                    it->second->setBounds (r->getLocalBounds().reduced (plain ? 0 : 16, plain ? 0 : 10));
                y += h;
            }
        }

        bool plain = false;                                 // ohne Flaeche (eigene Kacheln darin)
    private:
        juce::OwnedArray<Row> rows;
        std::map<Row*, juce::Component*> customs;
    };

    // Inhalt einer Seite: Abschnittstitel + Karten untereinander
    class Form : public juce::Component
    {
    public:
        Card& section (const juce::String& title, const juce::String& hint = {})
        {
            auto* s = sections.add (new Section { title, hint, std::make_unique<Card>() });
            addAndMakeVisible (*s->card);
            return *s->card;
        }

        // Titel/Hinweis eines Abschnitts nachtraeglich aendern (z. B. "Taste S1")
        void setSectionTitle (Card& card, const juce::String& title, const juce::String& hint)
        {
            for (auto* s : sections)
                if (s->card.get() == &card) { s->title = title; s->hint = hint; }
            repaint();
        }

        void addFooter (juce::Component* c, int h) { footer = c; footerHeight = h; addAndMakeVisible (c); }

        int layout (int w)
        {
            int y = 4;
            for (auto* s : sections)
            {
                if (! s->card->isVisible()) continue;
                s->titleY = y;
                y += s->title.isEmpty() ? 0 : s->hint.isNotEmpty() ? 42 : 26;
                int h = s->card->idealHeight (w);
                s->card->setBounds (0, y, w, h);
                y += h + 24;
            }
            if (footer != nullptr) { footer->setBounds (0, y, w, footerHeight); y += footerHeight + 10; }
            setSize (w, y + 10);
            return y + 10;
        }

        void paint (juce::Graphics& g) override
        {
            for (auto* s : sections)
            {
                if (! s->card->isVisible() || s->title.isEmpty()) continue;
                g.setColour (Theme::chrome.withAlpha (0.92f));
                g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
                g.drawText (Lang::tr (s->title), 6, s->titleY, getWidth() - 12, 18, juce::Justification::centredLeft);
                if (s->hint.isNotEmpty())
                {
                    g.setColour (Theme::dim);
                    g.setFont (juce::FontOptions (12.0f));
                    g.drawText (Lang::tr (s->hint), 6, s->titleY + 18, getWidth() - 12, 17, juce::Justification::centredLeft, true);
                }
            }
        }

    private:
        struct Section { juce::String title, hint; std::unique_ptr<Card> card; int titleY = 0; };
        juce::OwnedArray<Section> sections;
        juce::Component* footer = nullptr;
        int footerHeight = 0;
    };

    // Seite mit Titel, Untertitel und scrollbarem Formular
    class Page : public juce::Component
    {
    public:
        Page (const juce::String& t, const juce::String& sub) : title (t), subtitle (sub)
        {
            viewport.setViewedComponent (&form, false);
            viewport.setScrollBarsShown (true, false);
            viewport.setScrollBarThickness (10);
            addAndMakeVisible (viewport);
        }

        void relayout()
        {
            form.layout (juce::jmax (300, contentArea().getWidth() - 14));
            form.resized();
            for (auto* c : form.getChildren()) c->resized();
            repaint();
        }

        void paint (juce::Graphics& g) override
        {
            // Grosser Titel wie in iOS / macOS
            g.fillAll (Theme::bg);
            auto r = getLocalBounds().reduced (36, 0);
            g.setColour (Theme::chrome);
            g.setFont (juce::FontOptions (24.0f).withStyle ("Heavy"));
            g.drawText (Lang::tr (title), r.getX(), 20, r.getWidth(), 36, juce::Justification::centredLeft);
            g.setColour (Theme::dim);
            g.setFont (juce::FontOptions (13.0f));
            g.drawText (Lang::tr (subtitle), r.getX(), 55, r.getWidth(), 18, juce::Justification::centredLeft, true);
        }

        void resized() override
        {
            viewport.setBounds (contentArea());
            relayout();
        }

        Form form;

    protected:
        virtual juce::Rectangle<int> contentArea() const
        {
            // Inhalt nicht endlos breit ziehen (wie die macOS-Einstellungen): hoechstens 820 Pixel
            auto r = getLocalBounds().withTrimmedTop (88).withTrimmedLeft (36).withTrimmedRight (22).withTrimmedBottom (30);
            return r.withWidth (juce::jmin (r.getWidth(), 820));
        }

        juce::Viewport viewport;
        juce::String title, subtitle;
    };

    // Datei-Auswahl: Dateiname + Button
    class FilePickRow : public juce::Component
    {
    public:
        FilePickRow()
        {
            caption (name, 12.5f);
            name.setJustificationType (juce::Justification::centredRight);
            button.setButtonText (de ("Auswählen …"));
            addAndMakeVisible (name);
            addAndMakeVisible (button);
            setSize (360, 30);
        }
        void resized() override
        {
            auto r = getLocalBounds();
            button.setBounds (r.removeFromRight (110));
            r.removeFromRight (10);
            name.setBounds (r);
        }
        juce::Label name;
        juce::TextButton button;
    };

}
