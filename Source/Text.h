#pragma once
#include <JuceHeader.h>

// Texte mit Umlauten: Quelltext ist UTF-8, so kommen sie richtig an
inline juce::String de (const char* utf8) { return juce::String::fromUTF8 (utf8); }
