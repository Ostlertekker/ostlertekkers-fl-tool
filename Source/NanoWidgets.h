#pragma once
#include <JuceHeader.h>
#include "Theme.h"
#include "Lang.h"

// Kleine Bausteine fuer das NANO CONTROL CENTER im Apple-Stil
namespace NanoUi
{
    inline bool& noMotion() { return Motion::off(); }           // Standbilder: ohne Uebergaenge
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
            g.setColour (Glass::on() ? juce::Colours::black.withAlpha (0.22f) : juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (all, all.getHeight() * 0.5f);
            if (Glass::on()) Glass::rim (g, all, all.getHeight() * 0.5f, 0.45f);
            auto knob = segment (selected);
            glide.step (*this, selected, knob.getX(), knob.getRight());
            knob = knob.withLeft (glide.lo).withRight (glide.hi);
            if (Glass::on()) { Glass::fill (g, knob, knob.getHeight() * 0.5f, 2.6f); Glass::rim (g, knob, knob.getHeight() * 0.5f, 1.5f); }
            else { g.setColour (juce::Colours::white.withAlpha (0.19f)); g.fillRoundedRectangle (knob, knob.getHeight() * 0.5f); }
            for (int i = 0; i < items.size(); ++i)
            {
                auto sr = segment (i);
                g.setColour (i == selected ? juce::Colours::white : i == hover ? Theme::chrome.withAlpha (0.9f) : Theme::dim);
                g.setFont (juce::FontOptions (13.5f, i == selected ? juce::Font::bold : juce::Font::plain));
                g.drawFittedText (Lang::tr (items[i]), sr.toNearestInt().reduced (6, 0), juce::Justification::centred, 1, 0.85f);
            }
        }
        int at (juce::Point<float> p) const { for (int i = 0; i < items.size(); ++i) if (segment (i).contains (p)) return i; return -1; }
        void mouseDown (const juce::MouseEvent& e) override { if (int i = at (e.position); i >= 0) setSelected (i, true); }
        void mouseMove (const juce::MouseEvent& e) override { int h = at (e.position); if (h != hover) { hover = h; repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    private:
        juce::StringArray items;
        int selected = 0, hover = -1; Motion::Glide glide;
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
