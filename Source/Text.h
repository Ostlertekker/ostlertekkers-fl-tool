#pragma once
#include <JuceHeader.h>
#include "Lang.h"

// Texte mit Umlauten: Quelltext ist UTF-8, so kommen sie richtig an. Bei Englisch wird gleich uebersetzt.
inline juce::String de (const char* utf8) { return Lang::tr (juce::String::fromUTF8 (utf8)); }
inline juce::String de (const juce::String& s) { return Lang::tr (s); }
