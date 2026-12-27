#pragma once
#include <JuceHeader.h>
#include "AppSettings.h"
#include "FLLocator.h"
#include "NanoConfig.h"
#include "SetupShare.h"
#include "Theme.h"
#include "Text.h"
#include "Updater.h"

inline juce::Point<int> mainScreenSize()
{
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        return { juce::roundToInt (d->totalArea.getWidth() * d->scale), juce::roundToInt (d->totalArea.getHeight() * d->scale) };
    return { 1920, 1080 };
}

// Was Uebersicht und Einstellungen gemeinsam koennen: FL Studio, Skript, FL-Design, Setup-Datei.
// Beide Seiten zeigen denselben Stand (status) und rufen dieselben Funktionen auf.
class AppActions
{
public:
    explicit AppActions (AppSettings& s) : settings (s) {}
    std::function<void()> onChanged, onSetupImported;
    juce::Component* parent = nullptr;

    struct Status { bool ok = false, missing = false; juce::String text, detail, action; };

    Status fl() const
    {
        const bool ok = FLLocator::isValid (settings.flPath);
        return { ok, ! ok, ok ? de ("Gefunden") : de ("Nicht gefunden – bitte auswählen."), ok ? settings.flPath.getFullPathName() : juce::String(), ok ? de ("Ändern …") : de ("Auswählen …") };
    }
    Status nano() const
    {
        const auto st = Nano::installState();
        if (st == Nano::InstallState::current)  return { true, false, de ("Installiert und aktuell."), stamp (scriptFile()), de ("Neu installieren") };
        if (st == Nano::InstallState::outdated) return { false, false, de ("Neue Version verfügbar."), {}, de ("Aktualisieren") };
        return { false, true, de ("Noch nicht installiert."), {}, de ("Installieren") };
    }
    juce::File themeFile() const { return FLTheme::themeFolder().getChildFile (settings.theme.fileStem() + ".flstheme"); }
    Status theme() const
    {
        const bool there = themeFile().existsAsFile(); const auto name = de ("„") + settings.theme.name + de ("“");
        return { there, ! there, name + (there ? de (" ist in FL verfügbar.") : de (" ist noch nicht in FL.")), there ? de ("In FL: Options → Theme settings") : juce::String(), de ("Übernehmen") };
    }
    static juce::File scriptFile() { return Nano::scriptFolder().getChildFile ("device_OstlerTekkers_NanoKonfig.py"); }
    static juce::String stamp (const juce::File& f) { return f.existsAsFile() ? date (f.getLastModificationTime()) : juce::String(); }
    static juce::String date (juce::Time t) { return t.toMilliseconds() <= 0 ? de ("–") : t.formatted (Lang::english() ? "%Y-%m-%d, %H:%M" : "%d.%m.%Y, %H:%M"); }

    void installNano()
    {
        if (! Nano::install() || ! Nano::writeCfg (settings.nano))
            message ("NanoKonfig", de ("Konnte nicht in ") + Nano::scriptFolder().getFullPathName() + de (" schreiben."));
        changed();
    }
    void installTheme()
    {
        auto r = settings.theme.install (mainScreenSize());
        if (r.failed()) message ("FL-Design", r.getErrorMessage());
        else { FLBootLogo::applyNow (settings.theme, settings.splashBoxByUs); settings.save(); }
        changed();
    }
    void chooseFL()
    {
        auto startDir = FLLocator::isValid (settings.flPath) ? settings.flPath.getParentDirectory()
                                                             : juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory);
        chooser = std::make_unique<juce::FileChooser> (de ("FL Studio auswählen"), startDir, FLLocator::wildcard());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectDirectories,
                              [this] (const juce::FileChooser& fc)
                              {
                                  const auto f = fc.getResult();
                                  if (FLLocator::looksLikeFL (f)) { settings.flPath = f; FLLocator::chosen() = f; settings.save(); }
                                  else if (f != juce::File()) message ("FL Studio", de ("Das ist nicht FL Studio. Bitte das Programm selbst auswählen."));
                                  changed();
                              });
    }
    void exportSetup()
    {
        auto suggested = juce::File::getSpecialLocation (juce::File::userDesktopDirectory)
                             .getChildFile (juce::File::createLegalFileName (settings.theme.name.isNotEmpty() ? settings.theme.name : juce::String ("Mein Setup")) + SetupShare::extension);
        chooser = std::make_unique<juce::FileChooser> (de ("Setup speichern"), suggested, "*.otfl");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == juce::File()) return;
            auto r = SetupShare::exportTo (settings, f);
            message (de ("Setup teilen"), r.wasOk() ? de ("Gespeichert: ") + f.withFileExtension (SetupShare::extension).getFileName()
                                                      + de ("\nDie Datei kannst du z. B. im BWK-Discord teilen.")
                                                    : r.getErrorMessage());
            if (r.wasOk()) f.withFileExtension (SetupShare::extension).revealToUser();
        });
    }
    void importSetup()
    {
        chooser = std::make_unique<juce::FileChooser> (de ("Setup laden"), juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads"), "*.otfl");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) { importFile (fc.getResult()); });
    }
    void importFile (const juce::File& f)
    {
        if (! f.existsAsFile()) return;
        auto r = SetupShare::importFrom (settings, f);
        if (r.wasOk())
        {
            // gleich anwenden: NanoKonfig-Datei und Theme in FL schreiben
            if (Nano::installState() != Nano::InstallState::missing) Nano::writeCfg (settings.nano);
            settings.theme.install (mainScreenSize());
            if (onSetupImported) onSetupImported();
        }
        message (de ("Setup laden"), r.wasOk() ? de ("„") + f.getFileNameWithoutExtension() + de ("“ ist geladen.\nIn FL: Options → Theme settings → Theme anklicken → Accept.")
                                               : r.getErrorMessage());
        changed();
    }
    // Windows. Als eine Zeile: mit einer Liste wuerde JUCE die Anfuehrungszeichen mit \ schuetzen, das versteht cmd nicht
    static juce::String restartCommand (const juce::String& app) { return "cmd.exe /c \"ping -n 2 127.0.0.1 >nul & start \"\" \"" + app + "\"\""; }
    // FL Tool neu starten (fuer den Sprachwechsel)
    static void restartApp()
    {
        auto app = juce::File::getSpecialLocation (juce::File::currentApplicationFile).getFullPathName();
       #if JUCE_MAC
        juce::StringArray cmd { "/bin/sh", "-c", "sleep 1; exec open \"$0\"", app };
       #elif JUCE_WINDOWS
        const auto cmd = restartCommand (app);
       #else
        juce::StringArray cmd { "/bin/sh", "-c", "sleep 1; exec \"$0\"", app };
       #endif
        static juce::ChildProcess launcher;
        launcher.start (cmd, 0);
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }
    void changed() { if (onChanged) onChanged(); }

    AppSettings& settings;
private:
    void message (const juce::String& title, const juce::String& text) { juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon, title, text, {}, parent, juce::ModalCallbackFunction::create ([] (int) {})); }
    std::unique_ptr<juce::FileChooser> chooser;
};
