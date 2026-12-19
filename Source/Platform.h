#pragma once
#include <JuceHeader.h>

// Betriebssystem-Teil: FL-Fenster finden und das Overlay-Fenster einrichten.
// Umsetzung in Platform_mac.mm, Platform_win.cpp, Platform_linux.cpp
namespace Platform
{
    struct FLWindow
    {
        bool running = false;             // FL laeuft (auch minimiert)
        bool found = false;               // Hauptfenster sichtbar
        bool frontmost = false;           // FL ist das aktive Programm
        juce::Rectangle<int> bounds;      // Hauptfenster in Bildschirm-Koordinaten (logisch)
    };

    FLWindow findFL();

    // Klick-durchlaessig, auf allen Desktops / auch ueber FL im Vollbild
    void makeOverlayWindow (juce::Component& overlay);
}
