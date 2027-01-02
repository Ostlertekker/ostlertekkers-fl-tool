#include "Platform.h"

// Nur zum Testen unter Linux (FL Studio gibt es dort nicht)
Platform::FLWindow Platform::findFL() { return {}; }
bool Platform::makeOverlayWindow (juce::Component&) { return true; }
void Platform::attachChildWindow (juce::Component&, juce::Component&) {}
void Platform::setPinned (juce::Component&, bool) {}
void Platform::matchTitleBar (juce::Component&, juce::Colour) {}
bool Platform::isOnTop (juce::Component& w) { return w.isAlwaysOnTop(); }

namespace Platform
{
    juce::StringArray regSubKeys (const juce::String&) { return {}; }
    bool regRead (const juce::String&, const juce::String&, juce::String&, juce::uint32&) { return false; }
    bool regWrite (const juce::String&, const juce::String&, const juce::String&, juce::uint32) { return false; }
    bool regDelete (const juce::String&, const juce::String&) { return false; }
    void onReopen (std::function<void()>) {}
    void hapticTap() {}
    bool reduceMotion() { return false; }
}

#include "FLAudio.h"
namespace FLAudio
{
    struct NoListener final : Listener { State state() const override { return State::waitingForFL; } };
    std::unique_ptr<Listener> listen (Callback, int) { return std::make_unique<NoListener>(); }
}
