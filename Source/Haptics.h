#pragma once
#include <JuceHeader.h>
#include "Platform.h"

// Spuerbares Tippen des Trackpads (Mac mit Force-Touch-Trackpad), wenn ein Regler beim Ziehen am Anschlag ankommt oder ueber
// seinen Standardwert geht. Mit Maus, aelterem Trackpad oder unter Windows passiert nichts.
namespace Haptics
{
    struct Stops { double low = 0, high = 1, home = 0; bool hasHome = false; };
    inline bool reached (double before, double now, const Stops& s)
    {
        if (before == now) return false;
        if (now <= s.low || now >= s.high) return true;
        return s.hasHome && before != s.home && (before - s.home) * (now - s.home) <= 0.0;
    }

    class Watcher : private juce::MouseListener
    {
    public:
        explicit Watcher (std::function<void()> tap = [] { Platform::hapticTap(); }) : onTap (std::move (tap)) { juce::Desktop::getInstance().addGlobalMouseListener (this); }
        ~Watcher() override { juce::Desktop::getInstance().removeGlobalMouseListener (this); }
        void begin (juce::Slider* s) { slider = s; if (s != nullptr) value = s->getValue(); }
        void moved()
        {
            if (slider == nullptr) return;
            const double now = slider->getValue(), before = std::exchange (value, now), t = juce::Time::getMillisecondCounterHiRes();
            if (! reached (before, now, { slider->getMinimum(), slider->getMaximum(), slider->getDoubleClickReturnValue(), slider->isDoubleClickReturnEnabled() })) return;
            if (t - last < 60.0) return;                                   // nicht rattern
            last = t; if (onTap) onTap();
        }
    private:
        static juce::Slider* sliderOf (const juce::MouseEvent& e)
        {
            auto* s = dynamic_cast<juce::Slider*> (e.eventComponent); if (s == nullptr && e.eventComponent != nullptr) s = e.eventComponent->findParentComponentOfClass<juce::Slider>();
            return s != nullptr && ! s->isTwoValue() && ! s->isThreeValue() ? s : nullptr;
        }
        void mouseDown (const juce::MouseEvent& e) override { begin (sliderOf (e)); }
        void mouseDrag (const juce::MouseEvent&) override { moved(); }
        void mouseUp (const juce::MouseEvent&) override { begin (nullptr); }
        std::function<void()> onTap; juce::Component::SafePointer<juce::Slider> slider; double value = 0, last = 0;
    };
}
