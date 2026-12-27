#pragma once
#include <JuceHeader.h>
#include <functional>
#include <memory>

// Hoert NUR den Ton von FL Studio mit (fuer den Mini-Meter). Es wird nichts gespeichert und am Ton nichts veraendert.
//   Mac:     Core-Audio-Prozess-Tap (ab macOS 14.2, macOS fragt einmal um Erlaubnis)
//   Windows: WASAPI-Prozess-Loopback (ab Windows 10 Version 2004), sonst die Standard-Ausgabe des Rechners.
//            Ein ASIO-Treiber der Soundkarte laeuft an Windows vorbei - dort ist nichts zu hoeren (FL Studio ASIO geht).
// Umsetzung in FLAudio_mac.h und FLAudio_win.h (eingebunden von Platform_mac.mm bzw. Platform_win.cpp).
namespace FLAudio
{
    enum class State { waitingForFL, starting, running, unsupported, failed };

    struct Listener
    {
        virtual ~Listener() = default;
        virtual State state() const = 0;
    };
    // cb kommt vom Audio-Thread: links, rechts, Anzahl, Schrittweite, Abtastrate
    using Callback = std::function<void (const float*, const float*, int, int, double)>;
    std::unique_ptr<Listener> listen (Callback cb, int testPid = 0);        // testPid: nur fuer Tests, sonst wird FL gesucht
}
