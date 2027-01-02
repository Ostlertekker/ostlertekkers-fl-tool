// OstlerTekkers FL Tool - Launcher fuer FL Studio mit eigenem Startscreen, Startsound,
// Overlay, FL-Look und den Einstellungen der OstlerTekkers NanoKonfig. (c) 2026 OstlerTekker
#include "SetupShare.h"
#include <JuceHeader.h>
#include "AppSettings.h"
#include "Theme.h"
#include "SplashWindow.h"
#include "MiniMeter.h"
#include "Overlay.h"
#include "Pages.h"
#include "LocalServer.h"
#include "ScaledHost.h"
#include "WindowCharm.h"
#include "FLMidiSetup.h"
#include "Background.h"
#include "Haptics.h"

class FLToolApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void initialise (const juce::String& commandLine) override
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
        Motion::off() = Platform::reduceMotion();
        haptics = std::make_unique<Haptics::Watcher>();
        logger.reset (juce::FileLogger::createDefaultAppLogger ("OstlerTekkers FL Tool", "protokoll.txt",
                          "OstlerTekkers FL Tool " + getApplicationVersion(), 256 * 1024));
        juce::Logger::setCurrentLogger (logger.get());
        settings = std::make_unique<AppSettings>();
        FLMidiSetup::wantedDevices() = settings->nanoDevices;
        FLLocator::chosen() = settings->flPath;
        repairThemes ("Start");
        Theme::setTone (Theme::toneFor (settings->blackTone, settings->glassTone)); lnf.applyColours();
        Lang::english() = settings->wantsEnglish();       // Sprache vor dem Aufbau der Oberflaeche festlegen
        // Setup per Kommandozeile (z. B. Doppelklick auf .otfl): --import-setup <datei> / --export-setup <datei>
        {
            auto args = juce::StringArray::fromTokens (commandLine, true);
            for (int i = 0; i + 1 < args.size(); ++i)
            {
                auto f = juce::File::getCurrentWorkingDirectory().getChildFile (args[i + 1].unquoted());
                if (args[i] == "--export-setup") { auto r = SetupShare::exportTo (*settings, f); juce::Logger::writeToLog ("Export: " + juce::String (r.wasOk() ? "ok" : r.getErrorMessage())); quit(); return; }
            }
        }
        // NanoKonfig pruefen und selbst reparieren: veraltet/beschaedigt -> erneuern (immer, neue Einstellungen brauchen
        // das neue Skript), fehlt -> installieren (mit "automatisch aktualisieren"), Einstellungsdatei passend schreiben,
        // dann die nano in FLs MIDI-Einstellungen eintragen.
        ensureNano ("Start");
        // nano erst nach dem Start angesteckt (oder zweite nano): neu eintragen, solange FL nicht laeuft
        midiWatch.onChange = [this] { setupFLMidi ("MIDI-Geraete geaendert"); };
        midiWatch.onTick = [this] { keepNanoRight(); };
        midiWatch.startTimer (3000);
        LocalServer::get().start();                       // fuer YouTube & Co. im Startscreen / Overlay / FL
        const bool hidden = commandLine.contains (Background::argument);
        showSettings (! hidden);                          // immer zuerst die Einstellungen (ausser beim Start mit dem Rechner)
        // erst wenn die App ganz gestartet ist, vorher traegt macOS noch seine eigenen Handler ein
        juce::Timer::callAfterDelay (1000, [this] { Platform::onReopen ([this] { if (tray != nullptr) bringBack(); }); });
        if (hidden)
        {
            goToBackground();
            // Lizenz weg (z. B. gesperrt): dann gibt es im Hintergrund nichts zu tun. Kurz warten, die Pruefung laeuft gerade.
            juce::Timer::callAfterDelay (30000, [this] { if (tray != nullptr && content != nullptr && ! content->wantsBackground()) quit(); });
        }
        if (auto f = setupFileFrom (commandLine); f.existsAsFile() && content != nullptr)
            content->importSetupFile (f);
        if (commandLine.contains ("--splash-test"))
            showSplash (false);
        // Pruefmodus: eigenen MIDI-Port wirklich im System anlegen, eine Note hindurchschicken, Ergebnis in eine Datei
        {
            auto args = juce::StringArray::fromTokens (commandLine, true);
            if (int i = args.indexOf ("--midi-test"); i >= 0 && i + 1 < args.size())
            {
                auto r = MidiPorts::selfTest();
                juce::File::getCurrentWorkingDirectory().getChildFile (args[i + 1].unquoted()).replaceWithText (r + "\n");
                quit(); return;
            }
        }
        // Pruefmodus: Pinnadel an und wieder aus, das System selbst nach der Fensterebene fragen
        {
            auto args = juce::StringArray::fromTokens (commandLine, true);
            if (int i = args.indexOf ("--pin-test"); i >= 0 && i + 1 < args.size())
            {
                auto out = juce::File::getCurrentWorkingDirectory().getChildFile (args[i + 1].unquoted());
                juce::Timer::callAfterDelay (1500, [this, out]
                {
                    if (window == nullptr) return;
                    window->setPinned (true); const bool on = Platform::isOnTop (*window);
                    window->setPinned (false); const bool off = Platform::isOnTop (*window);
                    out.replaceWithText (on && ! off ? "PIN OK\n" : "PIN FEHLER an=" + juce::String ((int) on) + " aus=" + juce::String ((int) off) + "\n");
                    quit();
                });
            }
        }
        // Pruefmodus: alle Seiten als Bilder speichern und beenden (fuer die automatische Kontrolle)
        {
            auto args = juce::StringArray::fromTokens (commandLine, true);
            int i = args.indexOf ("--audit-shots");
            if (i >= 0 && i + 1 < args.size() && content != nullptr)
            {
                auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (args[i + 1].unquoted());
                dir.createDirectory();
                auditor.dir = dir; auditor.app = this;
                auditor.startTimer (1500);
            }
        }
    }

    void shutdown() override
    {
        haptics.reset();
        midiWatch.stopTimer();
        tray.reset();
        meter.reset();
        overlay.reset();
        bootSound.reset();
        splash.reset();
        charm.reset();                                    // Anhaenger vor dem Fenster, an dem er haengt
        window.reset();
        LocalServer::get().stop();
        if (settings) settings->save();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        juce::Logger::setCurrentLogger (nullptr);
        logger.reset();
    }

    void systemRequestedQuit() override { quit(); }

    void anotherInstanceStarted (const juce::String& commandLine) override
    {
        if (commandLine.contains (Background::argument)) return;                  // laeuft schon, Fenster in Ruhe lassen
        bringBack();
        if (auto f = setupFileFrom (commandLine); f.existsAsFile() && content != nullptr)
            content->importSetupFile (f);
    }

    // Setup-Datei aus der Kommandozeile: --import-setup <datei> oder direkt eine .otfl (Doppelklick)
    static juce::File setupFileFrom (const juce::String& commandLine)
    {
        auto args = juce::StringArray::fromTokens (commandLine, true);
        for (int i = 0; i < args.size(); ++i)
        {
            auto a = args[i].unquoted();
            if (a == "--import-setup" && i + 1 < args.size()) return juce::File::getCurrentWorkingDirectory().getChildFile (args[i + 1].unquoted());
            if (a.endsWithIgnoreCase (".otfl")) return juce::File::getCurrentWorkingDirectory().getChildFile (a);
        }
        return {};
    }

private:
    class MainWindow : public juce::DocumentWindow, private juce::Timer
    {
    public:
        MainWindow (juce::Component* content, bool show)
            : DocumentWindow ("OstlerTekkers FL Tool", Theme::bg, DocumentWindow::allButtons),
              main (content), host (*content)
        {
            setUsingNativeTitleBar (true);                  // Mac: gruener Knopf = Vollbild, Windows: Maximieren
            setContentNonOwned (&host, true);
            setResizable (true, false);
            setResizeLimits (900, 600, 8000, 5000);         // die Oberflaeche skaliert mit, siehe ScaledHost
            setBounds (ScaledHost::initialBounds());
            Platform::matchTitleBar (*this, Theme::bg);
            setVisible (show);
            startTimer (1000);                              // passt sich an Bildschirmwechsel / neue Aufloesung an
        }
        ~MainWindow() override { stopTimer(); clearContentComponent(); }

        // Fenster immer ganz auf dem Bildschirm, auf dem es gerade ist (kleiner Laptop, zweiter Monitor,
        // Aufloesung geaendert). Die Oberflaeche skaliert dabei mit (ScaledHost). Nicht waehrend der Nutzer zieht.
        void fitToScreen()
        {
            if (! isOnDesktop() || isFullScreen() || isMinimised() || juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) return;
            auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds());
            if (d == nullptr) return;
            juce::BorderSize<int> frame;
            if (auto* p = getPeer()) if (auto f = p->getFrameSizeIfPresent()) frame = *f;
            auto mins = ScaledHost::minimumFor (d->userArea, frame, pinned);
            if (mins != lastMin) { lastMin = mins; setResizeLimits (mins.x, mins.y, 8000, 5000); }
            auto nb = ScaledHost::fitInto (getBounds().withSize (juce::jmax (getWidth(), mins.x), juce::jmax (getHeight(), mins.y)), d->userArea, frame);
            if (nb != getBounds()) setBounds (nb);
        }
        void timerCallback() override { fitToScreen(); }
        // Pinnadel: Fenster bleibt ueber FL und darf klein werden. Vollbild und Anpinnen schliessen sich aus
        void setPinned (bool on)
        {
            if (on == pinned) return;
            if (on && isFullScreen())
            {
                setFullScreen (false);
                juce::Timer::callAfterDelay (1200, [safe = juce::Component::SafePointer<MainWindow> (this)] { if (safe != nullptr && ! safe->isFullScreen() && safe->wantsPin && safe->wantsPin()) safe->setPinned (true); });
                return;
            }
            pinned = on;
            setAlwaysOnTop (on);
            Platform::setPinned (*this, on);
            host.setPinned (on);
            fitToScreen();
        }
        std::function<bool()> wantsPin;
        std::function<void()> onFullscreenKey;
        std::function<void()> onClose;
        void closeButtonPressed() override { if (onClose) onClose(); else juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
        // Vollbild-Kuerzel auch, wenn gerade nichts im Fenster den Fokus hat
        bool keyPressed (const juce::KeyPress& k) override
        {
            bool macCombo = k.getKeyCode() == 'F' && k.getModifiers().isCommandDown() && k.getModifiers().isCtrlDown();
            if (k.getKeyCode() == juce::KeyPress::F11Key || macCombo) { if (onFullscreenKey) onFullscreenKey(); return true; }
            return DocumentWindow::keyPressed (k);
        }
    private:
        std::unique_ptr<juce::Component> main;              // MainComponent, gehoert dem Fenster
        ScaledHost host;
        juce::Point<int> lastMin;
        bool pinned = false;
    };

    // Fenster zu, Symbol in der Menueleiste / im Infobereich. Zurueck ueber das Symbol oder durch normales Oeffnen.
    void goToBackground()
    {
        if (window == nullptr || content == nullptr) return;
        content->goToBackground();
        if (window->isFullScreen())                       // Mac: Vollbild erst verlassen, sonst bleibt ein schwarzer Bildschirm stehen
        {
            window->setFullScreen (false);
           #if JUCE_MAC
            juce::Timer::callAfterDelay (1200, [this] { if (window != nullptr && tray == nullptr && ! window->isFullScreen()) goToBackground(); });
            return;
           #endif
        }
        window->setVisible (false);
        if (tray == nullptr)
            tray = std::make_unique<Background::Tray> (juce::ImageCache::getFromMemory (BinaryData::trayicon_png, BinaryData::trayicon_pngSize),
                                                       [this] { bringBack(); }, [this] { quit(); });
       #if JUCE_MAC
        juce::Process::setDockIconVisible (false);
       #endif
        juce::Logger::writeToLog ("Hintergrund: Fenster zu, laeuft weiter");
    }

    void showSettings (bool show)
    {
        settings->save();
        content = new MainComponent (*settings,
                                     [this] { launch(); },
                                     [this] { showSplash (false); },
                                     [this] { if (overlay) overlay->settingsChanged(); },
                                     [this] { previewOverlay(); });
        content->onBringBack = [this] { bringBack(); };
        window = std::make_unique<MainWindow> (content, show);
        window->onFullscreenKey = [this] { if (content != nullptr) content->toggleFullscreen(); };
        window->wantsPin = [this] { return content != nullptr && content->wantsPin(); };
        content->onPin = [this] (bool on) { if (window != nullptr) window->setPinned (on); };
        content->applyPin();
        if (meter == nullptr) { meter = std::make_unique<MiniMeter::Controller> (*settings); }
        meter->onChanged = [this] { if (content != nullptr) content->showMeterState(); };
        content->onMeter = [this] (bool on) { if (meter != nullptr) meter->setVisible (on); };
        meter->setVisible (settings->meterOn);
        window->onClose = [this]
        {
            if (content != nullptr && content->wantsBackground() && Background::enabled()) goToBackground();
            else systemRequestedQuit();
        };
        // Fenster-Anhaenger (Cartoon-Doublecup), Seite aus den Einstellungen - wird laufend gelesen
        charm = std::make_unique<Charm::Window> (*window, [this] { return settings != nullptr && content != nullptr && content->charmAllowed() ? settings->charmSide : 0; }    /* Kick Builder und NovaStage: dort verdeckt er Knoepfe */,
                                                 [this] { return settings != nullptr ? settings->charmImageFile() : juce::File(); });
    }

    void bringBack()
    {
        // FL wurde beendet: hat FL dabei eine neu angesteckte nano gespeichert, jetzt eintragen (FL schreibt
        // seine Einstellungen beim Beenden - darum kurz warten)
        juce::Timer::callAfterDelay (4000, [this] { if (settings != nullptr && window != nullptr) setupFLMidi ("FL beendet"); });
        if (window == nullptr) return;
        if (tray != nullptr)
        {
            tray.reset();
           #if JUCE_MAC
            juce::Process::setDockIconVisible (true);
           #endif
            juce::Process::makeForegroundProcess();
            juce::Logger::writeToLog ("Hintergrund: Fenster wieder da");
        }
        window->setMinimised (false);
        window->setVisible (true);
        window->toFront (true);
        if (content) content->refresh();
    }

    // NanoKonfig aktuell halten, Einstellungen schreiben, dann Startscreen + FL
    // Aeltere FL-Version: schon eingetragene bewegte Themes entschaerfen, damit FL wieder startet
    void repairThemes (const char* when)
    {
        if (Platform::findFL().running || ! FLLocator::simpleThemes()) return;
        if (const int n = FLTheme::repairInstalled (FLTheme::themeFolder()); n > 0)
            juce::Logger::writeToLog (juce::String ("FL-Themes (") + when + "): " + juce::String (n) + " fuer aeltere FL-Version entschaerft");
    }

    // Bootlogo auch in FLs eigenen Einstellungen eintragen, sonst zeigt FL es nicht (siehe FLBootLogo.h)
    void setupBootLogo (const char* when)
    {
        const bool before = settings->splashBoxByUs;
        const auto o = FLBootLogo::applyNow (settings->theme, settings->splashBoxByUs);
        if (before != settings->splashBoxByUs) settings->save();
        juce::Logger::writeToLog (juce::String ("FL-Bootlogo (") + when + "): " + (o == FLBootLogo::Outcome::done ? "in FL eingetragen" : o == FLBootLogo::Outcome::unchanged ? "nichts zu tun"
                                    : o == FLBootLogo::Outcome::flRunning ? "FL laeuft, spaeter" : "Theme noch nicht uebernommen"));
    }

    void ensureNano (const char* when)
    {
        auto st = Nano::installState();
        juce::Logger::writeToLog (juce::String ("NanoKonfig (") + when + "): Ordner " + Nano::scriptFolder().getFullPathName()
                                  + ", Zustand " + (st == Nano::InstallState::current ? "aktuell" : st == Nano::InstallState::outdated ? "veraltet" : "fehlt"));
        if (st == Nano::InstallState::outdated || (st == Nano::InstallState::missing && settings->keepScriptUpdated))
            juce::Logger::writeToLog (juce::String ("NanoKonfig installiert: ") + (Nano::install() ? "ja" : "NEIN"));
        setupFLMidi (when);
        if (Nano::installState() != Nano::InstallState::missing)
            Nano::writeCfg (settings->nano);
    }

    // Meldet, wenn sich die angeschlossenen MIDI-Geraete aendern
    struct MidiWatch : juce::Timer
    {
        std::function<void()> onChange, onTick;
        juce::String last; bool seen = false;
        void timerCallback() override
        {
            juce::String now;
            for (auto& d : juce::MidiInput::getAvailableDevices()) now << d.name << "|";
            for (auto& d : juce::MidiOutput::getAvailableDevices()) now << d.name << "|";
            if (seen && now != last && onChange) onChange();
            last = now; seen = true;
            if (onTick) onTick();
        }
    };
    MidiWatch midiWatch;

    // Laeuft alle 3 Sekunden: Nach einem Update bei offenem FL (oder wenn FL ohne das FL Tool gestartet wurde) wird
    // alles eingetragen, sobald FL zu ist. Weicht die Einstellungsdatei beim Skript ab, wird sie neu geschrieben.
    bool flWasRunning = false;
    void keepNanoRight()
    {
        if (settings == nullptr) return;
        const bool running = Platform::findFL().running;
        if (flWasRunning && ! running)      // FL schreibt seine Einstellungen beim Beenden, darum kurz warten
            juce::Timer::callAfterDelay (4000, [this] { if (settings != nullptr && window != nullptr) { ensureNano ("FL beendet"); repairThemes ("FL beendet"); setupBootLogo ("FL beendet"); } });
        flWasRunning = running;
        if (Nano::installState() == Nano::InstallState::current && ! Nano::cfgCurrent (settings->nano))
            Nano::writeCfg (settings->nano);
    }

    // FL-MIDI-Einstellungen fuer den nanoKONTROL2 setzen (nur Windows, nur wenn FL nicht laeuft)
    void setupFLMidi (const char* when)
    {
        if (Nano::installState() == Nano::InstallState::missing) return;
        auto r = FLMidiSetup::applyNow (Nano::scriptFolder().getFileName());
        if (r.versions > 0 || r.log.size() > 0)
            juce::Logger::writeToLog (juce::String ("FL-MIDI (") + when + "): " + (r.changed ? "gesetzt" : "schon richtig")
                                      + " | " + r.log.joinIntoString (" | "));
        if (r.changed && settings != nullptr) Nano::writeCfg (settings->nano);      // neue Ports an das Skript weitergeben (mehrere nanos)
    }

    void launch()
    {
        if (content != nullptr) content->releaseMidi();          // Windows: MIDI-Anschluss der nano fuer FL freigeben
        if (settings->keepScriptUpdated && Nano::installState() != Nano::InstallState::current)
            Nano::install();
        setupFLMidi ("FL-Start");
        if (Nano::installState() != Nano::InstallState::missing)
            Nano::writeCfg (settings->nano);
        if (settings->themeAutoInstall)
        {
            juce::Point<int> size { 1920, 1080 };
            if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
                size = { juce::roundToInt (d->totalArea.getWidth() * d->scale), juce::roundToInt (d->totalArea.getHeight() * d->scale) };
            settings->theme.install (size);
        }
        FLLocator::chosen() = settings->flPath;
        repairThemes ("FL-Start");
        setupBootLogo ("FL-Start");
        // Eigenes FL-Startbild aktiv: kein Startbildschirm vom FL Tool, FL zeigt sein (eigenes) Startbild selbst
        if (settings->theme.usesOwnFLSplash() && ! FLLocator::simpleThemes())
        {
            if (window != nullptr) window->setVisible (false);
            if (settings->soundOn)                        // Bootsound laeuft trotzdem, waehrend FL mit dem eigenen Bootlogo startet
            {
                bootSound = std::make_unique<StartSound>();
                bootSound->prepare (settings->sound, settings->volume, settings->builtInSound);
                bootSound->play();
            }
            FLLocator::launch (settings->flPath);
            afterFLStarted();
            return;
        }
        showSplash (true);
    }

    void showSplash (bool startFL)
    {
        if (splash != nullptr) return;
        if (window != nullptr) window->setVisible (false);
        splash = std::make_unique<SplashWindow> (*settings, startFL, [this, startFL]
        {
            juce::MessageManager::callAsync ([this, startFL]
            {
                splash.reset();
                if (startFL) afterFLStarted();
                else bringBack();
            });
        });
    }

    // Das FL Tool bleibt minimiert im Hintergrund: Es zeichnet das feste Wasserzeichen
    // (und mit "Overlay an" die Effekte) und kommt zurueck, wenn FL beendet wird.
    void afterFLStarted()
    {
        overlay = std::make_unique<OverlayController> (*settings, [this]
        {
            overlay.reset();
            bootSound.reset();
            bringBack();
        });
        if (window != nullptr) { window->setVisible (true); window->setMinimised (true); }
    }

    void previewOverlay()
    {
        if (overlay == nullptr)
            overlay = std::make_unique<OverlayController> (*settings, nullptr);
        overlay->preview (8.0);
    }

    Theme::LookAndFeel lnf;
    std::unique_ptr<juce::FileLogger> logger;
    std::unique_ptr<AppSettings> settings;
    std::unique_ptr<MainWindow> window;
    std::unique_ptr<Background::Tray> tray;               // nur solange das Fenster zu ist
    std::unique_ptr<Charm::Window> charm;                 // nach window: wird zuerst abgebaut
    struct Auditor : juce::Timer
    {
        juce::File dir; int page = 0; FLToolApplication* app = nullptr;
        void timerCallback() override;
    } auditor;
    MainComponent* content = nullptr;                  // gehoert dem Fenster
    std::unique_ptr<SplashWindow> splash;
    std::unique_ptr<StartSound> bootSound;
    std::unique_ptr<OverlayController> overlay;
    std::unique_ptr<Haptics::Watcher> haptics;
    std::unique_ptr<MiniMeter::Controller> meter;
};

inline void FLToolApplication::Auditor::timerCallback()
{
    stopTimer();
    if (app == nullptr || app->content == nullptr || page >= app->content->numPages())
    {
        // Bestaetigung fuer die automatische Startpruefung (CI auf echten Windows-/Mac-Rechnern)
        if (app != nullptr && app->content != nullptr)
            dir.getChildFile ("audit_ok.txt").replaceWithText ("version=" + app->getApplicationVersion()
                + "\npages=" + juce::String (page) + "\nos=" + juce::SystemStats::getOperatingSystemName()
                + "\ncpu=" + juce::SystemStats::getCpuModel() + "\nscale=" + juce::String (juce::Desktop::getInstance().getGlobalScaleFactor()) + "\n");
        if (app) app->quit();
        return;
    }
    app->content->auditShot (page++, dir);
    startTimer (700);
}

START_JUCE_APPLICATION (FLToolApplication)
