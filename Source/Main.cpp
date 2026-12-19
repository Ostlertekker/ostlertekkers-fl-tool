// OstlerTekkers FL Tool - Launcher fuer FL Studio mit eigenem Startscreen, Startsound,
// Overlay, FL-Look und den Einstellungen der OstlerTekkers NanoKonfig. (c) 2026 OstlerTekker
#include <JuceHeader.h>
#include "AppSettings.h"
#include "Theme.h"
#include "SplashWindow.h"
#include "Overlay.h"
#include "Pages.h"
#include "LocalServer.h"

class FLToolApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void initialise (const juce::String& commandLine) override
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
        logger.reset (juce::FileLogger::createDefaultAppLogger ("OstlerTekkers FL Tool", "protokoll.txt",
                          "OstlerTekkers FL Tool " + getApplicationVersion(), 256 * 1024));
        juce::Logger::setCurrentLogger (logger.get());
        settings = std::make_unique<AppSettings>();
        LocalServer::get().start();                       // fuer YouTube & Co. im Startscreen / Overlay / FL
        showSettings();                                   // immer zuerst die Einstellungen
        if (commandLine.contains ("--splash-test"))
            showSplash (false);
    }

    void shutdown() override
    {
        overlay.reset();
        splash.reset();
        window.reset();
        LocalServer::get().stop();
        if (settings) settings->save();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        juce::Logger::setCurrentLogger (nullptr);
        logger.reset();
    }

    void systemRequestedQuit() override { quit(); }

    void anotherInstanceStarted (const juce::String&) override { bringBack(); }

private:
    class MainWindow : public juce::DocumentWindow
    {
    public:
        MainWindow (juce::Component* content)
            : DocumentWindow ("OstlerTekkers FL Tool", Theme::bg, DocumentWindow::closeButton | DocumentWindow::minimiseButton)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (content, true);
            setResizable (true, false);
            setResizeLimits (980, 660, 4000, 3000);         // kleiner geht nicht, damit nichts ueberlappt
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

    void showSettings()
    {
        settings->save();
        content = new MainComponent (*settings,
                                     [this] { launch(); },
                                     [this] { showSplash (false); },
                                     [this] { if (overlay) overlay->settingsChanged(); },
                                     [this] { previewOverlay(); });
        window = std::make_unique<MainWindow> (content);
    }

    void bringBack()
    {
        if (window == nullptr) return;
        window->setMinimised (false);
        window->setVisible (true);
        window->toFront (true);
        if (content) content->refresh();
    }

    // NanoKonfig aktuell halten, Einstellungen schreiben, dann Startscreen + FL
    void launch()
    {
        if (settings->keepScriptUpdated && Nano::installState() != Nano::InstallState::current)
            Nano::install();
        if (Nano::installState() != Nano::InstallState::missing)
            Nano::writeCfg (settings->nano);
        if (settings->themeAutoInstall)
        {
            juce::Point<int> size { 1920, 1080 };
            if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
                size = { juce::roundToInt (d->totalArea.getWidth() * d->scale), juce::roundToInt (d->totalArea.getHeight() * d->scale) };
            settings->theme.install (size);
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
    MainComponent* content = nullptr;                  // gehoert dem Fenster
    std::unique_ptr<SplashWindow> splash;
    std::unique_ptr<OverlayController> overlay;
};

START_JUCE_APPLICATION (FLToolApplication)
