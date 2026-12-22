#pragma once
#include <JuceHeader.h>
#include "Theme.h"
#include "Text.h"
#include "Lang.h"
#include "License.h"

// Supporter-Liste: Discord-Namen aller, die den Kick Builder gekauft haben und genannt werden moechten.
// Kommt live vom Server (/api/supporters) - neue Kaeufer erscheinen, sobald sie sich eingetragen haben.
namespace Supporters
{
    // Namen als Kapseln im Fluss, darunter "+ N weitere"
    class Chips : public juce::Component
    {
    public:
        void set (const License::Supporters& s) { data = s; layoutFor (getWidth()); repaint(); }
        int heightFor (int w) { layoutFor (w); return totalH; }
        void resized() override { layoutFor (getWidth()); }
        void paint (juce::Graphics& g) override
        {
            g.setFont (font());
            for (size_t i = 0; i < rects.size(); ++i)
            {
                auto r = rects[i];
                g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
                g.setColour (juce::Colours::white.withAlpha (0.10f)); g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
                g.setColour (Theme::chrome);
                g.drawText (data.names[(int) i], r, juce::Justification::centred, true);
            }
            if (data.others > 0)
            {
                g.setColour (Theme::dim); g.setFont (juce::FontOptions (12.5f));
                g.drawText (de ("+ ") + juce::String (data.others) + (data.others == 1 ? de (" weiterer Supporter, der nicht genannt werden möchte")
                                                                                        : de (" weitere Supporter, die nicht genannt werden möchten")),
                            0, othersY, getWidth(), 20, juce::Justification::centredLeft, true);
            }
        }
    private:
        static juce::Font font() { return juce::Font (juce::FontOptions (13.0f, juce::Font::bold)); }
        void layoutFor (int w)
        {
            rects.clear();
            float x = 0, y = 0, h = 28, gap = 8;
            auto f = font();
            for (auto& n : data.names)
            {
                float cw = juce::jmin ((float) juce::jmax (60, w), juce::GlyphArrangement::getStringWidth (f, n) + 28.0f);
                if (x > 0 && x + cw > (float) w) { x = 0; y += h + gap; }
                rects.push_back ({ x, y, cw, h });
                x += cw + gap;
            }
            int bottom = rects.empty() ? 0 : (int) (y + h);
            othersY = bottom + (rects.empty() ? 0 : 10);
            totalH = othersY + (data.others > 0 ? 22 : 0);
        }
        License::Supporters data;
        std::vector<juce::Rectangle<float>> rects;
        int othersY = 0, totalH = 0;
    };

    // Fenster-Inhalt: laedt beim Oeffnen und danach jede Minute neu
    class View : public juce::Component, private juce::Timer
    {
    public:
        View()
        {
            addAndMakeVisible (viewport);
            viewport.setViewedComponent (&chips, false);
            viewport.setScrollBarsShown (true, false);
            closeBtn.setButtonText (de ("Schließen"));
            closeBtn.onClick = [this] { if (auto* w = findParentComponentOfClass<juce::DialogWindow>()) w->exitModalState (0); };
            addAndMakeVisible (closeBtn);
            setSize (560, 460);
            load();
            startTimer (60 * 1000);
        }
        ~View() override { stopTimer(); }
        void load()
        {
            loading = true; repaint();
            juce::Component::SafePointer<View> safe (this);
            License::fetchSupporters ([safe] (License::Supporters s)
            {
                if (safe == nullptr) return;
                safe->loading = false;
                safe->loaded = true;
                if (s.ok || ! safe->data.ok) safe->data = s;        // bei kurzem Ausfall die alte Liste behalten
                safe->offline = ! s.ok;
                safe->stamp = juce::Time::getCurrentTime();
                safe->chips.set (safe->data);
                safe->resized(); safe->repaint();
            });
        }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (Theme::bg);
            auto r = getLocalBounds().reduced (24, 20);
            g.setColour (Theme::chrome); g.setFont (juce::FontOptions (22.0f).withStyle ("Heavy"));
            g.drawText (juce::String::fromUTF8 ("Supporter  ♥"), r.removeFromTop (30), juce::Justification::centredLeft);
            g.setColour (Theme::dim); g.setFont (juce::FontOptions (12.5f));
            g.drawText (de ("Danke an alle, die den Kick Builder gekauft haben und das FL Tool damit unterstützen."), r.removeFromTop (20), juce::Justification::centredLeft, true);
            auto body = viewport.getBounds();
            juce::String msg;
            if (! loaded) msg = de ("Lade Liste …");
            else if (! data.ok) msg = de ("Die Liste ist gerade nicht erreichbar. Bitte später nochmal öffnen.");
            else if (data.names.isEmpty() && data.others == 0) msg = de ("Noch niemand eingetragen – sei der Erste!");
            if (msg.isNotEmpty() && data.names.isEmpty())
            {
                g.setColour (Theme::dim); g.setFont (juce::FontOptions (13.5f));
                g.drawText (msg, body, juce::Justification::centred, true);
            }
            auto foot = getLocalBounds().reduced (24, 18).removeFromBottom (32);
            g.setColour (Theme::dim.withAlpha (0.8f)); g.setFont (juce::FontOptions (11.0f));
            juce::String st = ! loaded ? juce::String() : (data.ok ? juce::String (data.names.size() + data.others) + de (" Supporter  ·  ") : juce::String())
                                                         + (offline ? de ("offline  ·  ") : juce::String())
                                                         + de ("Stand ") + stamp.formatted ("%H:%M") + de (" Uhr  ·  aktualisiert sich automatisch");
            g.drawText (st, foot.withTrimmedRight (130), juce::Justification::centredLeft, true);
            g.setColour (Theme::dim.withAlpha (0.65f));
            g.drawText (de ("Eintragen: Kick Builder → Konto → Supporter-Liste"), foot.withTrimmedRight (130).translated (0, -16), juce::Justification::centredLeft, true);
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (24, 18);
            r.removeFromTop (60);
            auto foot = r.removeFromBottom (32);
            closeBtn.setBounds (foot.removeFromRight (120));
            r.removeFromBottom (24);
            viewport.setBounds (r);
            int w = r.getWidth() - 12;
            chips.setSize (w, juce::jmax (r.getHeight(), chips.heightFor (w)));
        }
        const License::Supporters& current() const { return data; }
        void showForTests (const License::Supporters& s) { stopTimer(); loaded = true; loading = false; offline = ! s.ok; data = s; stamp = juce::Time::getCurrentTime(); chips.set (data); resized(); repaint(); }
    private:
        void timerCallback() override { load(); }
        juce::Viewport viewport;
        Chips chips;
        juce::TextButton closeBtn;
        License::Supporters data;
        bool loading = false, loaded = false, offline = false;
        juce::Time stamp;
    };

    inline void show (juce::Component* parent)
    {
        juce::DialogWindow::LaunchOptions o;
        o.content.setOwned (new View());
        o.dialogTitle = "Supporter";
        o.dialogBackgroundColour = Theme::bg;
        o.componentToCentreAround = parent;
        o.escapeKeyTriggersCloseButton = true;
        o.useNativeTitleBar = true;
        o.resizable = true;
        o.launchAsync();
    }
}
