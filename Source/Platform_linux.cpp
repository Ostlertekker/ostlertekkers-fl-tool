#include "Platform.h"

// Nur zum Testen unter Linux (FL Studio gibt es dort nicht)
Platform::FLWindow Platform::findFL() { return {}; }
void Platform::makeOverlayWindow (juce::Component&) {}
