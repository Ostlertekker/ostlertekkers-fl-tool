#include <cstdlib>
#include "Platform.h"

// Nur zum Testen unter Linux (FL Studio gibt es dort nicht)
Platform::FLWindow Platform::findFL() { return {}; }
bool Platform::makeOverlayWindow (juce::Component&) { return true; }
void Platform::attachChildWindow (juce::Component&, juce::Component&) {}

namespace Platform
{
    juce::StringArray regSubKeys (const juce::String&) { return {}; }
    bool regRead (const juce::String&, const juce::String&, juce::String&, juce::uint32&) { return false; }
    bool regWrite (const juce::String&, const juce::String&, const juce::String&, juce::uint32) { return false; }
}

namespace Platform
{
    FLMainWindow findFLMainWindow() { return {}; }
    std::unique_ptr<OverlayCanvas> createOverlayCanvas (juce::Component&) { return {}; }
    std::unique_ptr<ScrollWatch> watchScrollWheel (std::function<void (juce::Point<int>)>) { return {}; }
    bool windowCaptureSupported() { return std::getenv ("OTFL_RACK_SHOW") != nullptr; }      // nur fuer Vorschaubilder auf dem Entwicklungsrechner
    bool screenCaptureAllowed() { return false; }
    void requestScreenCapture() {}
    void openScreenCaptureSettings() {}
    std::unique_ptr<WindowCapture> captureWindow (juce::uint32, int, int, int, FrameCallback) { return {}; }
}
