#include "Platform.h"

// Nur zum Testen unter Linux (FL Studio gibt es dort nicht)
Platform::FLWindow Platform::findFL() { return {}; }
bool Platform::makeOverlayWindow (juce::Component&) { return true; }
void Platform::attachChildWindow (juce::Component&, juce::Component&) {}
