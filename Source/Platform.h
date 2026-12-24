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
    // Fenster durchsichtig + klick-durchlaessig machen. Rueckgabe: true, wenn alle Web-Ansichten darin
    // nachweislich ohne eigenen (weissen) Hintergrund zeichnen - erst dann duerfen sie sichtbar werden.
    bool makeOverlayWindow (juce::Component& overlay);

    // Fenster "child" haengt am Fenster "parent": bewegt sich mit, liegt immer direkt darueber und verschwindet
    // mit ihm hinter anderen Programmen (Mac: Kind-Fenster, Windows: Besitzer-Fenster). Mehrfach aufrufbar.
    void attachChildWindow (juce::Component& child, juce::Component& parent);
}
