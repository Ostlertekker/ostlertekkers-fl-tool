#pragma once
#include <JuceHeader.h>
#include "Theme.h"
#include "Text.h"

// Einheitliche Bausteine fuer alle Seiten: Abschnitte mit Karten, Zeilen "Beschriftung links,
// Bedienelement rechts", scrollbare Seiten. Damit sieht jede Seite gleich und aufgeraeumt aus.
namespace Ui
{
    inline juce::Label& caption (juce::Label& l, float size = 13.0f, juce::Colour c = Theme::dim)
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
            titleLabel.setFont (juce::FontOptions (14.0f));
            titleLabel.setColour (juce::Label::textColourId, Theme::chrome);
            titleLabel.setInterceptsMouseClicks (false, false);
            titleLabel.setBorderSize ({});
            descLabel.setBorderSize ({});
            descLabel.setText (description, juce::dontSendNotification);
            caption (descLabel, 12.5f);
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
            if (width == 0) return 9 + 18 + descLines (totalWidth - 32) * 16 + (control != nullptr ? control->getHeight() + 7 : 0) + 10;
            return juce::jmax (44, 18 + descLines (totalWidth - controlWidthFor (totalWidth - 32) - 48) * 16 + 16);   // 44 = Apple-Zeilenhoehe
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
                if (lines > 0) descLabel.setBounds (r.removeFromTop (lines * 16));
                r.removeFromTop (7);
                if (control != nullptr) control->setBounds (r.removeFromTop (control->getHeight()));
                return;
            }
            auto right = r.removeFromRight (controlWidthFor (r.getWidth()));
            r.removeFromRight (16);
            int lines = descLines (r.getWidth());
            auto text = r.withSizeKeepingCentre (r.getWidth(), 18 + lines * 16);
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
            // Gruppe wie in den macOS-Einstellungen: ruhige Flaeche, Zeilen durch Haarlinien getrennt
            auto r = getLocalBounds().toFloat();
            if (r.getHeight() < 2.0f) return;
            if (! plain) Theme::paintCard (g, r);
            g.setColour (juce::Colours::white.withAlpha (0.08f));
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
                g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
                g.drawText (Lang::tr (s->title), 6, s->titleY, getWidth() - 12, 18, juce::Justification::centredLeft);
                if (s->hint.isNotEmpty())
                {
                    g.setColour (Theme::dim);
                    g.setFont (juce::FontOptions (13.0f));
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

    // Statuszeile am Ende einer Seite. Ist sie gerade weggescrollt, zeigt die Seite die Meldung als schwebende Kapsel
    class StatusLabel : public juce::Label
    {
    public:
        std::function<void (const juce::String&)> onMessage;
        void setText (const juce::String& t, juce::NotificationType n) { juce::Label::setText (t, n); if (onMessage && t.isNotEmpty()) onMessage (t); }
        void setQuietly (const juce::String& t) { juce::Label::setText (t, juce::dontSendNotification); }      // laufender Zustand, keine Meldung
    };

    // Schwebende Kapsel unten in der Mitte: kommt von unten, bleibt kurz, geht wieder. Klicks gehen hindurch
    class Toast : public juce::Component, private juce::Timer
    {
    public:
        Toast() { setInterceptsMouseClicks (false, false); setVisible (false); }
        void show (const juce::String& message, juce::Rectangle<int> parent)
        {
            text = Lang::tr (message); const juce::Font font (juce::FontOptions (13.5f));
            const float most = (float) juce::jmin (560, parent.getWidth() - 60) - 40.0f, needs = juce::GlyphArrangement::getStringWidth (font, text) + 4.0f;
            const int w = (int) std::ceil (juce::jmin (most, needs)) + 40 + 2 * margin, h = (needs > most ? 52 : 36) + 2 * margin;
            setBounds (parent.getCentreX() - w / 2, parent.getBottom() - h - 14 + margin, w, h);
            wanted = true; setVisible (true); toFront (false); repaint();
            startTimer (juce::jlimit (2600, 6000, 1400 + 45 * text.length()));        // laengere Texte bleiben laenger stehen
            run();
        }
        void hide() { stopTimer(); wanted = false; at = speed = 0; setVisible (false); }
        bool isWanted() const { return wanted; }
        juce::String getText() const { return text; }
        void paint (juce::Graphics& g) override
        {
            const float a = juce::jlimit (0.0f, 1.0f, at);
            auto r = getLocalBounds().toFloat().reduced ((float) margin).translated (0.0f, (1.0f - a) * (float) margin);
            const float round = juce::jmin (18.0f, r.getHeight() * 0.5f);
            for (int i = 4; i > 0; --i) { g.setColour (juce::Colours::black.withAlpha (0.05f * a)); g.fillRoundedRectangle (r.expanded ((float) i * 1.5f).translated (0.0f, 2.0f), round + (float) i * 1.5f); }
            g.setColour (Theme::raised.brighter (0.08f).withMultipliedAlpha (Glass::on() ? 0.90f * a : a)); g.fillRoundedRectangle (r, round);
            if (Glass::on()) Glass::rim (g, r, round, 1.3f * a);
            else { g.setColour (juce::Colours::white.withAlpha (0.14f * a)); g.drawRoundedRectangle (r.reduced (0.5f), round - 0.5f, 1.0f); }
            g.setColour (Theme::chrome.withMultipliedAlpha (a)); g.setFont (juce::FontOptions (13.5f));
            g.drawFittedText (text, r.toNearestInt().reduced (18, 4), juce::Justification::centred, 2, 1.0f);
        }
    private:
        static constexpr int margin = 10;
        void timerCallback() override { stopTimer(); wanted = false; run(); }
        void run()
        {
            if (Motion::still (*this)) { at = wanted ? 1.0f : 0.0f; speed = 0; moving = false; setVisible (wanted); repaint(); return; }
            if (moving) return;
            moving = true;
            Motion::Runner::start (*this, [this] (double ms)
            {
                if (! moving) return false;
                const float want = wanted ? 1.0f : 0.0f;
                Motion::Glide::spring (at, speed, want, 20.0f, (float) ms * 0.001f); repaint();
                if (std::abs (want - at) > 0.004f || std::abs (speed) > 0.05f) return true;
                at = want; speed = 0; moving = false; if (! wanted) setVisible (false);
                return false;
            });
        }
        juce::String text; float at = 0, speed = 0; bool wanted = false, moving = false;
    };

    // Inhalt laeuft beim Scrollen weich unter den oberen und unteren Rand, statt hart abgeschnitten zu werden
    class ScrollEdges : public juce::Component
    {
    public:
        explicit ScrollEdges (juce::Viewport& v) : view (v) { setInterceptsMouseClicks (false, false); }
        static constexpr int depth = 22;
        // wie stark ein Rand verlaeuft: 0 = dort ist Schluss, 1 = dahinter geht es weiter
        static float strength (int hidden) { return juce::jlimit (0.0f, 1.0f, (float) hidden / 26.0f); }
        float above() const { return strength (view.getViewPositionY()); }
        float below() const { auto* c = view.getViewedComponent(); return c == nullptr ? 0.0f : strength (c->getHeight() - view.getViewPositionY() - view.getViewHeight()); }
        void paint (juce::Graphics& g) override
        {
            if (! view.isVisible()) return;
            edge (g, getLocalBounds().removeFromTop (depth), true, above());
            edge (g, getLocalBounds().removeFromBottom (depth), false, below());
        }
    private:
        void edge (juce::Graphics& g, juce::Rectangle<int> r, bool top, float a)
        {
            if (a <= 0.0f) return;
            if (Glass::on())                                               // kein einfarbiger Grund: den Verlauf streifenweise darueberlegen
            {
                for (int y = 0; y < r.getHeight(); y += 2)
                {
                    const float t = 1.0f - ((float) y + 1.0f) / (float) r.getHeight(); juce::Graphics::ScopedSaveState keep (g);
                    if (g.reduceClipRegion (r.getX(), top ? r.getY() + y : r.getBottom() - y - 2, r.getWidth(), 2)) Glass::backdrop (g, *this, a * juce::jmin (1.0f, t * (0.75f + 0.45f * t)));
                }
                return;
            }
            auto f = r.toFloat(); const auto solid = Theme::bg.withAlpha (a), clear = Theme::bg.withAlpha (0.0f);
            juce::ColourGradient c (solid, 0, top ? f.getY() : f.getBottom(), clear, 0, top ? f.getBottom() : f.getY(), false);
            c.addColour (0.45, Theme::bg.withAlpha (a * 0.6f));
            g.setGradientFill (c); g.fillRect (r);
        }
        juce::Viewport& view;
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
            viewport.onMove = [this] { edges.repaint (edges.getLocalBounds().removeFromTop (ScrollEdges::depth)); edges.repaint (edges.getLocalBounds().removeFromBottom (ScrollEdges::depth)); };
            addAndMakeVisible (viewport);
            addAndMakeVisible (edges); addChildComponent (toast);
        }

        // Meldungen dieser Zeile schweben ueber der Seite, solange die Zeile selbst nicht zu sehen ist
        void floatMessages (StatusLabel& label)
        {
            label.onMessage = [this, &label] (const juce::String& t)
            {
                if (! isShowing()) return;
                if (viewport.isVisible() && viewport.getBounds().contains (getLocalArea (&label, label.getLocalBounds()).getCentre())) { toast.hide(); return; }
                toast.show (t, getLocalBounds());
            };
        }
        Toast toast;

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
            Glass::page (g, *this, Theme::bg);
            auto r = getLocalBounds().reduced (36, 0);
            g.setColour (Theme::chrome);
            g.setFont (juce::FontOptions (26.0f).withStyle ("Heavy"));
            g.drawText (Lang::tr (title), r.getX(), 20, r.getWidth(), 36, juce::Justification::centredLeft);
            g.setColour (Theme::dim);
            g.setFont (juce::FontOptions (14.0f));
            g.drawText (Lang::tr (subtitle), r.getX(), 55, r.getWidth(), 18, juce::Justification::centredLeft, true);
        }

        void resized() override
        {
            viewport.setBounds (contentArea());
            relayout();
            edges.setBounds (viewport.getBounds().withTrimmedRight (viewport.getScrollBarThickness()));
        }

        Form form;

    protected:
        virtual juce::Rectangle<int> contentArea() const
        {
            // Inhalt nicht endlos breit ziehen (wie die macOS-Einstellungen): hoechstens 820 Pixel
            auto r = getLocalBounds().withTrimmedTop (88).withTrimmedLeft (36).withTrimmedRight (22).withTrimmedBottom (30);
            return r.withWidth (juce::jmin (r.getWidth(), 820));
        }

        struct Scroller : juce::Viewport
        {
            std::function<void()> onMove;
            void visibleAreaChanged (const juce::Rectangle<int>&) override { if (onMove) onMove(); }
        };
        Scroller viewport;
        ScrollEdges edges { viewport };
        juce::String title, subtitle;
    };

    // Datei-Auswahl: Dateiname + Button
    class FilePickRow : public juce::Component
    {
    public:
        FilePickRow()
        {
            caption (name, 13.0f);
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
