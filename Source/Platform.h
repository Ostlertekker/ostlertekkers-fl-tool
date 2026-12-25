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

    // ---- FL-Hauptfenster aufnehmen (nur Mac ab 12.3), fuer das Bild im Channel Rack
    struct FLMainWindow
    {
        bool found = false;
        juce::uint32 windowId = 0;
        juce::Rectangle<int> bounds;                       // Bildschirm-Koordinaten (Punkte)
        std::vector<juce::Rectangle<int>> covers;          // Fenster und Menues, die davor liegen
    };
    FLMainWindow findFLMainWindow();
    bool windowCaptureSupported();
    bool screenCaptureAllowed();
    void requestScreenCapture();                           // Mac-Abfrage "Bildschirmaufnahme"
    void openScreenCaptureSettings();
    // Solange das Objekt lebt, kommt bei jeder Aenderung im Fenster ein Bild (BGRA, eigener Thread). Der Destruktor wartet
    // auf einen laufenden Rueckruf, danach kommt keiner mehr.
    struct WindowCapture { virtual ~WindowCapture() = default; virtual bool alive() const = 0; };   // alive: false = macOS hat beendet
    using FrameCallback = std::function<void (const juce::uint8* bgra, int w, int h, int stride, float scale)>;
    std::unique_ptr<WindowCapture> captureWindow (juce::uint32 windowId, int width, int height, int fps, FrameCallback);

    // Zeichenflaeche direkt im Ebenen-Fenster (nur Mac, sonst nullptr). Pixel mit Alpha 0 und Farbe werden zum Bild darunter
    // dazugezaehlt; ueber das normale Zeichnen von JUCE ginge diese Farbe verloren.
    struct OverlayCanvas { virtual ~OverlayCanvas() = default; virtual void show (const juce::uint8* bgraPremultiplied, int w, int h, int stride) = 0; };
    std::unique_ptr<OverlayCanvas> createOverlayCanvas (juce::Component& overlay);
    // Meldet Mausrad/Trackpad in anderen Programmen mit der Mausposition (nur Mac, braucht keine Freigabe)
    struct ScrollWatch { virtual ~ScrollWatch() = default; };
    std::unique_ptr<ScrollWatch> watchScrollWheel (std::function<void (juce::Point<int>)>);

    // Registry des Benutzers (HKEY_CURRENT_USER), nur Windows; auf Mac/Linux leer bzw. false.
    // type: 1 = Text (REG_SZ), 4 = Zahl (REG_DWORD). Zahlen werden als Text uebergeben ("-3").
    juce::StringArray regSubKeys (const juce::String& path);
    bool regRead (const juce::String& path, const juce::String& name, juce::String& value, juce::uint32& type);
    bool regWrite (const juce::String& path, const juce::String& name, const juce::String& value, juce::uint32 type);
}
