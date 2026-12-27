#pragma once
#include <JuceHeader.h>
#include "Theme.h"
#include "Lang.h"

// Kleine Bausteine fuer das NANO CONTROL CENTER im Apple-Stil
namespace NanoUi
{
    inline bool& noMotion() { static bool b = false; return b; }           // Standbilder: ohne Uebergaenge
    // Segment-Umschalter (wie "segmented control" in macOS/iOS)
    class SegmentBar : public juce::Component
    {
    public:
        explicit SegmentBar (juce::StringArray names) : items (std::move (names)) { setSize (400, 32); }
        std::function<void (int)> onChange;
        void setItems (juce::StringArray names) { items = std::move (names); selected = juce::jlimit (0, juce::jmax (0, items.size() - 1), selected); repaint(); }
        int getNumItems() const { return items.size(); }
        int getSelected() const { return selected; }
        void setSelected (int i, bool notify)
        {
            i = juce::jlimit (0, items.size() - 1, i);
            if (i == selected) return;
            selected = i; repaint();
            if (notify && onChange) onChange (i);
        }
        juce::Rectangle<float> segment (int i) const
        {
            auto r = getLocalBounds().toFloat().reduced (2.0f);
            float w = r.getWidth() / (float) items.size();
            return { r.getX() + w * (float) i, r.getY(), w, r.getHeight() };
        }
        void paint (juce::Graphics& g) override
        {
            // Schiene mit gleitender Auswahl wie bei macOS
            auto all = getLocalBounds().toFloat();
            g.setColour (juce::Colours::white.withAlpha (0.055f)); g.fillRoundedRectangle (all, 8.0f);
            const float want = (float) selected;
            if (noMotion() || ! isShowing() || slide < 0.0f || std::abs (want - slide) < 0.02f) slide = want;
            else
            {
                slide += (want - slide) * 0.36f;
                juce::Timer::callAfterDelay (14, [safe = juce::Component::SafePointer<SegmentBar> (this)] { if (safe != nullptr) safe->repaint(); });
            }
            auto knob = segment (0).translated (segment (0).getWidth() * slide, 0.0f);
            g.setColour (juce::Colours::white.withAlpha (0.15f)); g.fillRoundedRectangle (knob, 6.5f);
            g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawRoundedRectangle (knob.reduced (0.5f), 6.5f, 1.0f);
            for (int i = 0; i < items.size(); ++i)
            {
                auto sr = segment (i);
                g.setColour (i == selected ? juce::Colours::white : i == hover ? Theme::chrome.withAlpha (0.9f) : Theme::dim);
                g.setFont (juce::FontOptions (12.5f, i == selected ? juce::Font::bold : juce::Font::plain));
                g.drawFittedText (Lang::tr (items[i]), sr.toNearestInt().reduced (6, 0), juce::Justification::centred, 1, 0.85f);
            }
        }
        int at (juce::Point<float> p) const { for (int i = 0; i < items.size(); ++i) if (segment (i).contains (p)) return i; return -1; }
        void mouseDown (const juce::MouseEvent& e) override { if (int i = at (e.position); i >= 0) setSelected (i, true); }
        void mouseMove (const juce::MouseEvent& e) override { int h = at (e.position); if (h != hover) { hover = h; repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    private:
        juce::StringArray items;
        int selected = 0, hover = -1; float slide = -1.0f;
    };

    // Reihe von Knoepfen, die bei Bedarf in die naechste Zeile umbricht (feste Spaltenzahl)
    class ButtonFlow : public juce::Component
    {
    public:
        explicit ButtonFlow (int columns = 7) : cols (columns) {}
        juce::TextButton& add (const juce::String& text)
        {
            auto* b = buttons.add (new juce::TextButton (text));
            addAndMakeVisible (b);
            resized();
            return *b;
        }
        void clear() { buttons.clear(); }
        int rowsFor() const { return juce::jmax (1, (buttons.size() + cols - 1) / cols); }
        void resized() override
        {
            const int gap = 6, h = 28;
            int w = (getWidth() - gap * (cols - 1)) / cols;
            for (int i = 0; i < buttons.size(); ++i)
                buttons[i]->setBounds ((i % cols) * (w + gap), (i / cols) * (h + gap), w, h);
        }
        juce::OwnedArray<juce::TextButton> buttons;
    private:
        int cols;
    };

    // Freier Halter: setzt Kinder ueber onResize
    struct Holder : juce::Component
    {
        std::function<void()> onResize;
        void resized() override { if (onResize) onResize(); }
    };

    // Knoepfe gleichmaessig nebeneinander
    inline void spread (juce::Rectangle<int> r, std::initializer_list<juce::Component*> cs, int gap = 8)
    {
        int n = (int) cs.size();
        if (n == 0) return;
        int w = (r.getWidth() - gap * (n - 1)) / n;
        int x = r.getX();
        for (auto* c : cs) { c->setBounds (x, r.getY(), w, r.getHeight()); x += w + gap; }
    }
}
