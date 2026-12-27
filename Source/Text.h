#pragma once
#include <JuceHeader.h>
#include "Lang.h"

// Schalter fuer automatische Tests (OTFL_... als Umgebungsvariable). Im veroeffentlichten Programm sind sie abgeschaltet:
// Sonst koennte man damit z. B. den Lizenz-Schluessel oder den Update-Server austauschen.
#ifndef OTFL_TEST_HOOKS
 #define OTFL_TEST_HOOKS 0
#endif
inline juce::String testSwitch ([[maybe_unused]] const char* name)
{
   #if OTFL_TEST_HOOKS
    return juce::SystemStats::getEnvironmentVariable (name, {});
   #else
    return {};
   #endif
}

// Texte mit Umlauten: Quelltext ist UTF-8, so kommen sie richtig an. Bei Englisch wird gleich uebersetzt.
inline juce::String de (const char* utf8) { return Lang::tr (juce::String::fromUTF8 (utf8)); }
inline juce::String de (const juce::String& s) { return Lang::tr (s); }
