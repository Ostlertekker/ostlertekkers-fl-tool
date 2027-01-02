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

    // Pinnadel: das Fenster liegt ueber anderen Programmen (Mac: auch ueber einem FL im Vollbild und auf jedem Schreibtisch).
    // "Immer oben" selbst setzt JUCE, hier kommt nur dazu, was das System extra braucht. isOnTop fragt das System.
    void setPinned (juce::Component& window, bool on);
    bool isOnTop (juce::Component& window);

    // Titelleiste dunkel und in der Farbe des Fensters, auch wenn das System hell eingestellt ist (Windows: Farbe ab Windows 11)
    void matchTitleBar (juce::Component& window, juce::Colour background);

    // Fenster "child" haengt am Fenster "parent": bewegt sich mit, liegt immer direkt darueber und verschwindet
    // mit ihm hinter anderen Programmen (Mac: Kind-Fenster, Windows: Besitzer-Fenster). Mehrfach aufrufbar.
    void attachChildWindow (juce::Component& child, juce::Component& parent);

    // Registry des Benutzers (HKEY_CURRENT_USER), nur Windows; auf Mac/Linux leer bzw. false.
    // type: 1 = Text (REG_SZ), 4 = Zahl (REG_DWORD). Zahlen werden als Text uebergeben ("-3").
    juce::StringArray regSubKeys (const juce::String& path);
    bool regRead (const juce::String& path, const juce::String& name, juce::String& value, juce::uint32& type);
    bool regWrite (const juce::String& path, const juce::String& name, const juce::String& value, juce::uint32 type);
    bool regDelete (const juce::String& path, const juce::String& name);

    // Mac: die laufende App wurde im Finder/Dock noch einmal geoeffnet (Fenster war zu). Windows/Linux: nichts, dort meldet
    // sich der zweite Start selbst.
    void onReopen (std::function<void()> callback);

    // "Bewegung reduzieren" (Mac) bzw. "Animationseffekte" aus (Windows)
    bool reduceMotion();

    // kurzes Tippen des Trackpads (nur Mac mit Force-Touch-Trackpad, sonst nichts)
    void hapticTap();
}
