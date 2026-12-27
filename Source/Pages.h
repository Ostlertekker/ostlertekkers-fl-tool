#pragma once
#include "SetupShare.h"
#include "Report.h"
#include "GlitchLogo.h"
#include <JuceHeader.h>
#include "AppSettings.h"
#include "Theme.h"
#include "Text.h"
#include "Ui.h"
#include "Media.h"
#include "Overlay.h"
#include "WindowCharm.h"
#include "StartSound.h"
#include "NanoPage.h"
#include "ThemePage.h"
#include "Updater.h"
#include "Supporters.h"
#include "KickHost.h"
#include "KorgLabPage.h"
#include "NovaStagePage.h"

inline juce::Point<int> mainScreenSize()
{
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        return { juce::roundToInt (d->totalArea.getWidth() * d->scale), juce::roundToInt (d->totalArea.getHeight() * d->scale) };
    return { 1920, 1080 };
}

// Video/GIF-Datei oder Bild auswaehlen
inline void chooseFile (std::unique_ptr<juce::FileChooser>& chooser, const juce::String& title, const juce::String& pattern,
                        juce::File::SpecialLocationType where, std::function<void (juce::File)> done)
{
    chooser = std::make_unique<juce::FileChooser> (title, juce::File::getSpecialLocation (where), pattern);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [done] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) done (fc.getResult()); });
}

// ================================================================ UEBERSICHT
// Vorschau des Fenster-Anhaengers (Original-Becher oder eigenes Motiv), schwingt sanft
class CharmPreview : public juce::Component, private juce::Timer
{
public:
    explicit CharmPreview (AppSettings& s) : settings (s) { setInterceptsMouseClicks (false, false); }
    void refresh()
    {
        auto f = settings.charmImageFile();
        pendant = f.existsAsFile() ? CharmImage::loadPendant (f) : CharmImage::Pendant {};
        status = pendant.isValid() ? CharmImage::describe (CharmImage::storedMode (f), settings.wantsEnglish()) : de ("Original-Becher");
        repaint();
    }
    void setTime (double t) { time = t; repaint(); }                     // fuer Tests / Standbilder
    const CharmImage::Pendant& currentPendant() const { return pendant; }
    juce::String getStatus() const { return status; }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (16.0f, 6.0f);
        juce::Path clip; clip.addRoundedRectangle (r, 14.0f);
        g.setGradientFill ({ juce::Colour (0xff1b1b20), r.getX(), r.getY(), juce::Colour (0xff101013), r.getX(), r.getBottom(), false });
        g.fillPath (clip);
        const auto at = juce::Point<float> (r.getRight() - 74.0f, r.getY());
        {
            juce::Graphics::ScopedSaveState keep (g);
            g.reduceClipRegion (clip);
            juce::ColourGradient glow (juce::Colours::white.withAlpha (0.07f), at.x, r.getCentreY() + 8.0f, juce::Colours::transparentWhite, at.x + 90.0f, r.getCentreY() + 8.0f, true);
            g.setGradientFill (glow); g.fillRect (r);
            const float s = (r.getHeight() - 10.0f) / 158.0f;              // Kette + Anhaenger passen immer ganz hinein
            const float theta = 0.16f * (float) std::sin (time * 2.1), phi = 0.22f * (float) std::sin (time * 2.1 - 0.5);
            Charm::draw (g, { at.x, at.y }, theta, phi, s, pendant.isValid() ? &pendant : nullptr);
        }
        g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawRoundedRectangle (r.reduced (0.5f), 14.0f, 1.0f);
        auto text = r.reduced (18.0f, 0).withTrimmedRight (140.0f).withSizeKeepingCentre (r.getWidth() - 176.0f, 40.0f);
        text.setX (r.getX() + 18.0f);
        g.setColour (Theme::chrome); g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (de ("Vorschau"), text.removeFromTop (20.0f), juce::Justification::centredLeft);
        g.setColour (Theme::dim); g.setFont (juce::FontOptions (12.5f));
        g.drawText (status, text, juce::Justification::centredLeft);
    }
    void visibilityChanged() override { if (isShowing()) { refresh(); startTimerHz (30); } else stopTimer(); }
    void parentHierarchyChanged() override { visibilityChanged(); }
private:
    void timerCallback() override { if (! isShowing()) { stopTimer(); return; } time += 1.0 / 30.0; repaint(); }
    AppSettings& settings;
    CharmImage::Pendant pendant;
    juce::String status;
    double time = 0.4;
};

class StartPage : public Ui::Page
{
public:
    StartPage (AppSettings& s, Updater& u, std::function<void()> launch, std::function<void()> testSplash,
               std::function<void()> updateNow)
        : Ui::Page (de ("Übersicht"), de ("Alles bereit? Dann FL Studio starten.")), settings (s), updater (u)
    {
        // Dezenter Update-Hinweis (nur wenn es eins gibt)
        auto& upd = form.section ("Update");
        updateCard = &upd;
        updateRow = upd.add (de ("Ein neues Update ist verfügbar"), {}, &updateButtons, 320);
        later.setButtonText (de ("Später erinnern"));
        now.setButtonText ("Jetzt aktualisieren");
        now.getProperties().set ("hot", true);
        updateButtons.addAndMakeVisible (later);
        updateButtons.addAndMakeVisible (now);
        updateButtons.setSize (320, 34);
        updateButtons.onResize = [this]
        {
            auto r = updateButtons.getLocalBounds();
            now.setBounds (r.removeFromRight (170));
            r.removeFromRight (8);
            later.setBounds (r);
        };
        later.onClick = [this]
        {
            settings.updateSnoozeUntil = juce::Time::currentTimeMillis() + 24LL * 3600 * 1000;    // morgen wieder
            settings.save();
            refresh();
        };
        now.onClick = std::move (updateNow);

        auto& status = form.section ("Status");
        flRow = status.add ("FL Studio", {}, &flButton, 130);
        nanoRow = status.add ("NanoKonfig", {}, &nanoButton, 130);
        themeRow = status.add ("FL-Design", {}, &themeButton, 130);

        auto& share = form.section ("Setup teilen");
        share.add ("Dein Setup als Datei", de ("Theme, Startbildschirm, Effekte und nano-Belegung in einer .otfl-Datei – z. B. für den BWK-Discord."),
                   &shareButtons, 300);
        exportBtn.setButtonText (de ("Exportieren …"));
        importBtn.setButtonText (de ("Importieren …"));
        shareButtons.addAndMakeVisible (exportBtn);
        shareButtons.addAndMakeVisible (importBtn);
        shareButtons.setSize (300, 34);
        shareButtons.onResize = [this]
        {
            auto r = shareButtons.getLocalBounds();
            exportBtn.setBounds (r.removeFromLeft (r.getWidth() / 2 - 4));
            r.removeFromLeft (8);
            importBtn.setBounds (r);
        };
        exportBtn.onClick = [this] { exportSetup(); };
        importBtn.onClick = [this] { importSetup(); };

        auto& lang = form.section ("Allgemein");
        langBox.addItem (de ("Automatisch"), 1);
        langBox.addItem ("Deutsch", 2);
        langBox.addItem ("English", 3);
        langBox.setSelectedId (settings.language == "de" ? 2 : settings.language == "en" ? 3 : 1, juce::dontSendNotification);
        lang.add ("Sprache / Language", {}, &langBox, 240);
        langBox.onChange = [this]
        {
            const char* codes[] = { "auto", "de", "en" };
            settings.language = codes[juce::jlimit (0, 2, langBox.getSelectedId() - 1)];
            settings.save();
            bool en = settings.wantsEnglish();
            auto* w = new juce::AlertWindow (en ? "Language" : "Sprache",
                                             en ? juce::String ("Applies after restarting the FL Tool.") : juce::String::fromUTF8 ("Wird nach einem Neustart des FL Tools übernommen."),
                                             juce::MessageBoxIconType::NoIcon, this);
            w->addButton (en ? "Restart now" : juce::String::fromUTF8 ("Jetzt neu starten"), 1);
            w->addButton (en ? juce::String ("Later") : juce::String::fromUTF8 ("Später"), 0);
            w->enterModalState (true, juce::ModalCallbackFunction::create ([] (int r) { if (r == 1) restartApp(); }), true);
        };

        charmBox.addItem (de ("Rechts"), 3);
        charmBox.addItem (de ("Links"), 2);
        charmBox.addItem (de ("Aus"), 1);
        charmBox.setSelectedId (settings.charmSide + 1, juce::dontSendNotification);
        lang.add (de ("Fenster-Anhänger"), de ("Cartoon-Becher, der oben im Programm hängt und beim Verschieben des Fensters mitschwingt."), &charmBox, 240);
        charmBox.onChange = [this]
        {
            settings.charmSide = juce::jlimit (0, 2, charmBox.getSelectedId() - 1);
            settings.save();
        };

        // Motiv: Original-Becher oder eigenes Bild (wird lokal freigestellt und an dieselbe Kette gehaengt)
        motifBox.addItem (de ("Becher (Original)"), 1);
        motifBox.addItem (de ("Eigenes Bild"), 2);
        motifBox.setSelectedId (settings.charmMotif + 1, juce::dontSendNotification);
        pickImage.setButtonText (de ("Bild wählen …"));
        motifButtons.addAndMakeVisible (motifBox);
        motifButtons.addAndMakeVisible (pickImage);
        motifButtons.setSize (300, 34);
        motifButtons.onResize = [this]
        {
            auto r = motifButtons.getLocalBounds();
            motifBox.setBounds (r.removeFromLeft (r.getWidth() / 2 - 4));
            r.removeFromLeft (8);
            pickImage.setBounds (r);
        };
        lang.add (de ("Anhänger-Motiv"), de ("Eigenes JPG oder PNG, hängt an derselben Kette."),
                  &motifButtons, 300);
        motifBox.onChange = [this]
        {
            const int m = juce::jlimit (0, 1, motifBox.getSelectedId() - 1);
            if (m == 1 && ! juce::File (settings.charmImage).existsAsFile()) { chooseCharmImage(); return; }   // noch kein Bild: gleich auswaehlen
            settings.charmMotif = m;
            settings.save();
            showCharmRows();
            charmPreview.refresh();
        };
        pickImage.onClick = [this] { chooseCharmImage(); };
        charmBgRow = lang.add (de ("Bildhintergrund entfernen"), de ("An: Nur das Motiv hängt an der Kette. Aus: Das ganze Bild mit Hintergrund."), &charmBg, 44);
        charmBg.setToggleState (settings.charmRemoveBg, juce::dontSendNotification);
        charmBg.onClick = [this]
        {
            settings.charmRemoveBg = charmBg.getToggleState();
            settings.save();
            if (CharmImage::originalFile().existsAsFile()) useCharmImage (CharmImage::originalFile());
            else chooseCharmImage();                                        // Bild aus einer aelteren Version: Original fehlt
        };
        lang.addCustom (&charmPreview, 128);
        showCharmRows();

        lang.add ("Beim Start automatisch aktualisieren", de ("NanoKonfig und FL-Design werden vor jedem FL-Start auf den neuesten Stand gebracht."),
                  &autoUpdate, 44);

        flButton.setButtonText (de ("Ändern …"));
        flButton.onClick = [this] { chooseFL(); };
        nanoButton.onClick = [this]
        {
            if (! Nano::install() || ! Nano::writeCfg (settings.nano))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon, "NanoKonfig",
                    de ("Konnte nicht in ") + Nano::scriptFolder().getFullPathName() + de (" schreiben."));
            refresh();
        };
        themeButton.setButtonText (de ("Übernehmen"));
        themeButton.setButtonText (de ("Übernehmen"));
        themeButton.onClick = [this]
        {
            auto r = settings.theme.install (mainScreenSize());
            themeInstalled = r.wasOk();
            refresh();
        };
        autoUpdate.onClick = [this]
        {
            settings.keepScriptUpdated = settings.themeAutoInstall = autoUpdate.getToggleState();
            settings.save();
        };

        go.setButtonText ("FL Studio starten");
        go.getProperties().set ("hot", true);
        go.onClick = std::move (launch);
        test.setButtonText ("Startbildschirm testen");
        test.onClick = std::move (testSplash);
        Ui::caption (note, 12.5f);
        note.setText (de ("Nach dem Start bleibt das FL Tool unsichtbar im Hintergrund (für das Wasserzeichen in FL) "
                          "und kommt automatisch zurück, sobald du FL beendest."), juce::dontSendNotification);
        footer.addAndMakeVisible (go);
        footer.addAndMakeVisible (test);
        footer.addAndMakeVisible (note);
        footer.onResize = [this]
        {
            auto r = footer.getLocalBounds();
            auto buttons = r.removeFromTop (40);
            go.setBounds (buttons.removeFromRight (220));
            buttons.removeFromRight (10);
            test.setBounds (buttons.removeFromRight (190).reduced (0, 4));
            r.removeFromTop (8);
            note.setBounds (r);
        };
        form.addFooter (&footer, 84);
        refresh();
    }

    void refresh()
    {
        bool showUpdate = updater.getState() == Updater::State::available
                       && juce::Time::currentTimeMillis() > settings.updateSnoozeUntil;
        updateCard->setVisible (showUpdate);
        if (showUpdate)
        {
            auto& r = updater.getRelease();
            auto firstLine = r.notes.upToFirstOccurrenceOf ("\n", false, false).trimCharactersAtStart ("#*- ").trim();
            updateRow->setDescription (de ("Installiert: ") + UpdateConfig::installedVersion() + de ("  ·  Neu: ") + r.version
                                       + (firstLine.isNotEmpty() ? de ("  ·  ") + firstLine : juce::String()));
        }

        bool flOk = FLLocator::isValid (settings.flPath);
        flRow->setDescription (flOk ? settings.flPath.getFullPathName() : de ("Nicht gefunden – bitte auswählen."));
        flRow->descLabel.setColour (juce::Label::textColourId, flOk ? Theme::dim : Theme::warn);
        go.setEnabled (flOk);

        auto st = Nano::installState();
        nanoRow->setDescription (st == Nano::InstallState::current ? de ("Installiert und aktuell.")
                                 : st == Nano::InstallState::outdated ? de ("Neue Version verfügbar.")
                                                                       : "Noch nicht installiert.");
        nanoButton.setButtonText (st == Nano::InstallState::current ? "Neu installieren"
                                  : st == Nano::InstallState::outdated ? "Aktualisieren" : "Installieren");

        bool themeExists = FLTheme::themeFolder().getChildFile (settings.theme.fileStem() + ".flstheme").existsAsFile();
        themeRow->setDescription (themeExists ? de ("„") + settings.theme.name + de ("“ ist in FL verfügbar (Options → Theme settings).")
                                              : de ("„") + settings.theme.name + de ("“ ist noch nicht in FL."));
        autoUpdate.setToggleState (settings.keepScriptUpdated && settings.themeAutoInstall, juce::dontSendNotification);
        relayout();
    }

    std::function<void()> onSetupImported;

    void chooseCharmImage()
    {
        charmChooser = std::make_unique<juce::FileChooser> (de ("Bild für den Anhänger"), juce::File::getSpecialLocation (juce::File::userPicturesDirectory), "*.png;*.jpg;*.jpeg");
        juce::Component::SafePointer<StartPage> safe (this);
        charmChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
        {
            if (safe == nullptr) return;
            auto f = fc.getResult();
            if (f == juce::File())
            {
                safe->motifBox.setSelectedId (safe->settings.charmMotif + 1, juce::dontSendNotification);
                if (! CharmImage::originalFile().existsAsFile())            // ohne Original bleibt es beim freigestellten Bild
                {
                    safe->settings.charmRemoveBg = true; safe->settings.save();
                    safe->charmBg.setToggleState (true, juce::dontSendNotification);
                }
                return;
            }
            safe->useCharmImage (f);
        });
    }
public:
    // Bild freistellen, ablegen und als Motiv setzen (auch fuer Tests)
    bool useCharmImage (const juce::File& f)
    {
        CharmImage::Mode mode; juce::String err;
        auto stored = CharmImage::importImage (f, mode, err, settings.charmRemoveBg);
        if (stored == juce::File())
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon, de ("Fenster-Anhänger"), err);
            motifBox.setSelectedId (settings.charmMotif + 1, juce::dontSendNotification);
            return false;
        }
        settings.charmImage = stored.getFullPathName();
        settings.charmMotif = 1;
        settings.save();
        motifBox.setSelectedId (2, juce::dontSendNotification);
        showCharmRows();
        charmPreview.refresh();
        return true;
    }
    CharmPreview& getCharmPreview() { return charmPreview; }
    juce::ToggleButton& getCharmBackgroundSwitch() { return charmBg; }
    void showCharmRows() { if (charmBgRow != nullptr) { charmBgRow->setVisible (settings.charmMotif == 1); relayout(); } }
    void exportSetup()
    {
        auto suggested = juce::File::getSpecialLocation (juce::File::userDesktopDirectory)
                             .getChildFile (juce::File::createLegalFileName (settings.theme.name.isNotEmpty() ? settings.theme.name : juce::String ("Mein Setup")) + SetupShare::extension);
        shareChooser = std::make_unique<juce::FileChooser> (de ("Setup speichern"), suggested, "*.otfl");
        shareChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
            [this] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (f == juce::File()) return;
                auto r = SetupShare::exportTo (settings, f);
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon, de ("Setup teilen"),
                    r.wasOk() ? de ("Gespeichert: ") + f.withFileExtension (SetupShare::extension).getFileName()
                                + de ("\nDie Datei kannst du z. B. im BWK-Discord teilen.")
                              : r.getErrorMessage());
                if (r.wasOk()) f.withFileExtension (SetupShare::extension).revealToUser();
            });
    }

    void importSetup()
    {
        shareChooser = std::make_unique<juce::FileChooser> (de ("Setup laden"), juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads"), "*.otfl");
        shareChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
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
                    themeInstalled = settings.theme.install (mainScreenSize()).wasOk();
                    if (onSetupImported) onSetupImported();
                }
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon, de ("Setup laden"),
                    r.wasOk() ? de ("„") + f.getFileNameWithoutExtension() + de ("“ ist geladen.\nIn FL: Options → Theme settings → Theme anklicken → Accept.")
                              : r.getErrorMessage());
    }

    // FL Tool neu starten (fuer den Sprachwechsel)
    static void restartApp()
    {
        auto app = juce::File::getSpecialLocation (juce::File::currentApplicationFile).getFullPathName();
       #if JUCE_MAC
        juce::StringArray cmd { "/bin/sh", "-c", "sleep 1; open \"" + app + "\"" };
       #elif JUCE_WINDOWS
        juce::StringArray cmd { "cmd.exe", "/c", "ping -n 2 127.0.0.1 >nul & start \"\" \"" + app + "\"" };
       #else
        juce::StringArray cmd { "/bin/sh", "-c", "sleep 1; \"" + app + "\" &" };
       #endif
        static juce::ChildProcess launcher;
        launcher.start (cmd, 0);
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    void chooseFL()
    {
        auto startDir = FLLocator::isValid (settings.flPath) ? settings.flPath.getParentDirectory()
                                                             : juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory);
        chooser = std::make_unique<juce::FileChooser> (de ("FL Studio auswählen"), startDir, FLLocator::wildcard());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::canSelectDirectories,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (FLLocator::isValid (fc.getResult())) { settings.flPath = fc.getResult(); FLLocator::chosen() = settings.flPath; settings.save(); }
                                  refresh();
                              });
    }

    struct Footer : juce::Component
    {
        std::function<void()> onResize;
        void resized() override { if (onResize) onResize(); }
    };

    AppSettings& settings;
    Updater& updater;
    Ui::Card* updateCard = nullptr;
    Ui::Row* updateRow = nullptr;
    juce::TextButton later, now;
    Ui::Row *flRow = nullptr, *nanoRow = nullptr, *themeRow = nullptr, *charmBgRow = nullptr;
    juce::TextButton flButton, nanoButton, themeButton, go, test;
    juce::ToggleButton autoUpdate, charmBg;
    juce::Label note;
    Footer footer, updateButtons, shareButtons;
    juce::TextButton exportBtn, importBtn;
    juce::ComboBox langBox, charmBox, motifBox;
    Footer motifButtons;
    juce::TextButton pickImage;
    CharmPreview charmPreview { settings };
    std::unique_ptr<juce::FileChooser> charmChooser;
    bool themeInstalled = false;
    std::unique_ptr<juce::FileChooser> chooser, shareChooser;
};

// ================================================================ STARTBILDSCHIRM
class SplashPage : public Ui::Page
{
public:
    SplashPage (AppSettings& s, std::function<void()> testSplash)
        : Ui::Page ("Startbildschirm", de ("Was beim Öffnen von FL Studio zu sehen und zu hören ist.")), settings (s)
    {
        auto& bg = form.section ("Hintergrund");
        bgKind.addItemList ({ "Standard", "Bild", "Video oder GIF", "Link" }, 1);
        bgKind.addItem (de ("★ Multichrome (animiert)"), 5);
        bgKind.addItem (de ("★ Holo Galaxy (animiert)"), 6);
        bgKind.addItem (de ("★ Liquid Glass (animiert)"), 7);
        bg.add ("Art", {}, &bgKind, 240);
        fileRow = bg.add ("Datei", {}, &file, 360);
        imageMode.addItem ("Automatisch", 1);
        imageMode.addItem ("Als Logo in der Mitte", 2);
        imageMode.addItem ("Ganzer Hintergrund", 3);
        modeRow = bg.add ("Darstellung", de ("Logos (z. B. PNG mit durchsichtigem Rand) erscheinen in normaler Größe in der Mitte."), &imageMode, 240);
        imageMode.onChange = [this] { settings.splashImageMode = juce::jlimit (0, 2, imageMode.getSelectedId() - 1); settings.save(); };
        linkRow = bg.add ("Link", Media::supportedLinksText(), &link, 0);

        auto& snd = form.section ("Ton");
        soundKind.addItemList (StartSound::builtInNames(), 1);
        soundKind.addItem ("Eigene Datei", AppSettings::soundChoiceFile + 1);
        soundKind.addItem ("Aus", AppSettings::soundChoiceOff + 1);
        snd.add ("Startton", {}, &soundKind, 240);
        soundFileRow = snd.add ("Datei", "WAV, AIFF, FLAC, OGG oder MP3", &soundFile, 360);
        volumeRow = snd.add (de ("Lautstärke"), {}, &volume, 260);

        auto& view = form.section ("Anzeige");
        view.add ("Dauer", "Sekunden, bis der Startbildschirm ausgeblendet wird.", &seconds, 260);
        view.add ("Vollbild", {}, &fullscreen, 44);

        test.setButtonText ("Startbildschirm testen");
        test.onClick = std::move (testSplash);
        testHolder.addAndMakeVisible (test);
        testHolder.onResize = [this] { test.setBounds (testHolder.getLocalBounds().removeFromRight (220)); };
        form.addFooter (&testHolder, 40);

        bgKind.onChange = [this]
        {
            settings.splashBackground = bgKind.getSelectedId() - 1;
            settings.save();
            bool needsFile = (settings.splashBackground == 1 && ! settings.splashImage.existsAsFile())
                          || (settings.splashBackground == 2 && ! juce::File (settings.splashMediaFile).existsAsFile());
            if (needsFile) pickBackground();
            refresh();
        };
        file.button.onClick = [this] { pickBackground(); };
        link.setTextToShowWhenEmpty ("https://", Theme::dim);
        link.onTextChange = [this] { settings.splashLink = link.getText().trim(); Media::markLink (link); settings.save(); };

        soundKind.onChange = [this]
        {
            int k = soundKind.getSelectedId() - 1;
            settings.setSoundChoice (k);
            settings.save();
            if (k == AppSettings::soundChoiceFile && ! settings.sound.existsAsFile()) pickSound();
            refresh();
        };
        soundFile.button.onClick = [this] { pickSound(); };

        for (auto* sl : { &volume, &seconds })
        {
            sl->setSliderStyle (juce::Slider::LinearHorizontal);
            sl->setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
        }
        volume.setRange (0.0, 100.0, 1.0);
        volume.setTextValueSuffix (" %");
        volume.onValueChange = [this] { settings.volume = (float) volume.getValue() / 100.0f; settings.save(); };
        seconds.setRange (3.0, 30.0, 1.0);
        seconds.setTextValueSuffix (" s");
        seconds.onValueChange = [this] { settings.seconds = seconds.getValue(); settings.save(); };
        fullscreen.onClick = [this] { settings.fullscreen = fullscreen.getToggleState(); settings.save(); };
        refresh();
    }

    void refresh()
    {
        int bgK = settings.splashBackground;
        bgKind.setSelectedId (bgK + 1, juce::dontSendNotification);
        fileRow->setVisible (bgK == 1 || bgK == 2);
        modeRow->setVisible (bgK == 1 || bgK == 2);
        imageMode.setSelectedId (settings.splashImageMode + 1, juce::dontSendNotification);
        linkRow->setVisible (bgK == 3);
        if (bgK == 1) file.name.setText (settings.splashImage.existsAsFile() ? settings.splashImage.getFileName() : "Kein Bild", juce::dontSendNotification);
        if (bgK == 2) file.name.setText (juce::File (settings.splashMediaFile).existsAsFile() ? juce::File (settings.splashMediaFile).getFileName()
                                                                                               : "Keine Datei", juce::dontSendNotification);
        link.setText (settings.splashLink, false);
        Media::markLink (link);

        int sk = settings.soundChoice();
        soundKind.setSelectedId (sk + 1, juce::dontSendNotification);
        soundFileRow->setVisible (sk == AppSettings::soundChoiceFile);
        volumeRow->setVisible (sk != AppSettings::soundChoiceOff);
        soundFile.name.setText (settings.sound.existsAsFile() ? settings.sound.getFileName() : "Keine Datei", juce::dontSendNotification);
        volume.setValue (settings.volume * 100.0, juce::dontSendNotification);
        seconds.setValue (settings.seconds, juce::dontSendNotification);
        fullscreen.setToggleState (settings.fullscreen, juce::dontSendNotification);
        relayout();
    }

private:
    void pickBackground()
    {
        if (settings.splashBackground == 2)
            chooseFile (chooser, de ("Video oder GIF wählen"), "*.mp4;*.mov;*.m4v;*.webm;*.gif", juce::File::userMoviesDirectory,
                        [this] (juce::File f) { settings.splashMediaFile = f.getFullPathName(); settings.save(); refresh(); });
        else
            chooseFile (chooser, de ("Bild wählen"), "*.png;*.jpg;*.jpeg", juce::File::userPicturesDirectory,
                        [this] (juce::File f) { settings.splashImage = f; settings.splashBackground = 1; settings.save(); refresh(); });
    }

    void pickSound()
    {
        chooseFile (chooser, de ("Startton wählen"), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3", juce::File::userMusicDirectory,
                    [this] (juce::File f) { settings.sound = f; settings.soundOn = true; settings.save(); refresh(); });
    }

    struct Holder : juce::Component
    {
        std::function<void()> onResize;
        void resized() override { if (onResize) onResize(); }
    };

    AppSettings& settings;
    juce::ComboBox bgKind, soundKind, imageMode;
    Ui::FilePickRow file, soundFile;
    juce::TextEditor link;
    juce::Slider volume, seconds;
    juce::ToggleButton fullscreen;
    juce::TextButton test;
    Holder testHolder;
    Ui::Row *fileRow = nullptr, *linkRow = nullptr, *modeRow = nullptr, *soundFileRow = nullptr, *volumeRow = nullptr;
    std::unique_ptr<juce::FileChooser> chooser;
};

// ================================================================ UEBER FL
class OverlayPage : public Ui::Page
{
public:
    OverlayPage (AppSettings& s, std::function<void()> changed, std::function<void()> preview)
        : Ui::Page (de ("Über FL"), de ("Was das FL Tool über dem FL-Fenster einblendet. Klicks gehen durch, FL bleibt normal bedienbar.")),
          settings (s), onChanged (std::move (changed))
    {
        auto& wm = form.section ("Wasserzeichen");
        Ui::caption (alwaysOn, 13.0f);
        alwaysOn.setText ("Immer an", juce::dontSendNotification);
        alwaysOn.setJustificationType (juce::Justification::centredRight);
        wm.add ("OstlerTekker-Logo unten rechts", "Dezent eingeblendet, solange FL im Vordergrund ist.", &alwaysOn, 120);

        auto& video = form.section ("Effekte");
        if (OverlayWindow::mediaSupported())
        {
            video.add ("Effekt einblenden", de ("Legt einen ★-Effekt hauchdünn über FL (FL für Mac kann keinen bewegten Hintergrund)."), &mediaOn, 44);
            mediaSrc.addItem ("Wie im FL-Design", 1);
            mediaSrc.addItem (de ("★ Multichrome"), 10);
            mediaSrc.addItem (de ("★ Holo Galaxy"), 11);
            mediaSrc.addItem (de ("★ Liquid Glass"), 12);
            srcRow = video.add ("Effekt", {}, &mediaSrc, 240);
            opacityRow = video.add ("Deckkraft", "Wenig nehmen (10-25 %), sonst wird FL schlechter lesbar.", &opacity, 260);
        }
        else
        {
            Ui::caption (winNote, 13.0f);
            winNote.setText ("Unter Windows zeigt FL Videos, GIFs und YouTube selbst als Hintergrund.", juce::dontSendNotification);
            video.add ("Video-Hintergrund", de ("Einstellen unter FL-Design → Hintergrund in FL."), nullptr, 0);
        }

        auto& retro = video;                                         // eine Gruppe statt zwei
        retro.add ("Retro-Filter", "Feine Bildschirm-Streifen und dunklere Ecken.", &retroOn, 44);
        strengthRow = retro.add (de ("Stärke"), {}, &strength, 260);

        test.setButtonText ("8 Sekunden testen");
        test.onClick = std::move (preview);
        holder.addAndMakeVisible (test);
        holder.onResize = [this] { test.setBounds (holder.getLocalBounds().removeFromRight (200)); };
        form.addFooter (&holder, 40);

        mediaOn.onClick = [this] { store(); };
        mediaSrc.onChange = [this] { store(); };
        for (auto* sl : { &opacity, &strength })
        {
            sl->setSliderStyle (juce::Slider::LinearHorizontal);
            sl->setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
            sl->setRange (5.0, 100.0, 1.0);
            sl->setTextValueSuffix (" %");
            sl->onValueChange = [this] { store(); };
        }
        retroOn.onClick = [this] { store(); };
        refresh();
    }

    void refresh()
    {
        loading = true;
        auto& o = settings.overlay;
        mediaOn.setToggleState (o.mediaOn, juce::dontSendNotification);
        mediaSrc.setSelectedId (o.mediaSource == 2 ? 1 : o.mediaSource, juce::dontSendNotification);
        opacity.setValue (o.mediaOpacity * 100.0, juce::dontSendNotification);
        retroOn.setToggleState (o.enabled, juce::dontSendNotification);
        strength.setValue (juce::jlimit (5.0, 100.0, (double) o.vignette * 100.0), juce::dontSendNotification);
        if (srcRow != nullptr)
        {
            srcRow->setVisible (o.mediaOn);
            opacityRow->setVisible (o.mediaOn);
            srcRow->setDescription (o.mediaSource == 2 ? (settings.theme.effect() != HoloFx::Effect::none
                                                              ? "Aus dem FL-Design: " + HoloFx::nameOf (settings.theme.effect())
                                                              : de ("Im FL-Design ist kein ★-Effekt gewählt – bitte hier einen aussuchen."))
                                                       : juce::String());
        }
        strengthRow->setVisible (o.enabled);
        loading = false;
        relayout();
    }

private:
    void store()
    {
        if (loading) return;
        auto& o = settings.overlay;
        o.mediaOn = mediaOn.getToggleState();
        int id = mediaSrc.getSelectedId();
        o.mediaSource = id == 1 ? 2 : id;
        o.mediaOpacity = (float) opacity.getValue() / 100.0f;
        o.enabled = retroOn.getToggleState();
        float st = (float) strength.getValue() / 100.0f;
        o.vignette = st;
        o.scanlines = st * 0.6f;
        settings.save();
        if (onChanged) onChanged();
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<OverlayPage> (this)] { if (safe) safe->refresh(); });
    }

    struct Holder : juce::Component
    {
        std::function<void()> onResize;
        void resized() override { if (onResize) onResize(); }
    };

    AppSettings& settings;
    std::function<void()> onChanged;
    juce::Label alwaysOn, winNote;
    juce::ToggleButton mediaOn, retroOn;
    juce::ComboBox mediaSrc;
    juce::Slider opacity, strength;
    juce::TextButton test;
    Holder holder;
    Ui::Row *srcRow = nullptr, *opacityRow = nullptr, *strengthRow = nullptr;
    bool loading = false;
};

// ================================================================ UPDATES
class UpdatesPage : public Ui::Page, private juce::ChangeListener
{
public:
    UpdatesPage (AppSettings& s, Updater& u, std::function<void()> installNow)
        : Ui::Page ("Updates", de ("Das FL Tool prüft bei jedem Start, ob es eine neue Version gibt.")),
          settings (s), updater (u), onInstall (std::move (installNow))
    {
        auto& ver = form.section ("Version");
        for (auto* l : { &installed, &latest, &state, &checked })
        {
            Ui::caption (*l, 13.5f, Theme::chrome);
            l->setJustificationType (juce::Justification::centredRight);
        }
        ver.add ("Installiert", {}, &installed, 360);
        ver.add ("Neueste Version", {}, &latest, 360);
        ver.add ("Status", {}, &state, 420);
        ver.add (de ("Zuletzt geprüft"), {}, &checked, 360);
        progressRow = ver.add ("Fortschritt", {}, &bar, 360);

        auto& act = form.section ("Aktionen");
        check.setButtonText ("Nach Updates suchen");
        install.setButtonText ("Update installieren");
        install.getProperties().set ("hot", true);
        act.add ("Nach Updates suchen", {}, &check, 200);
        installRow = act.add ("Update installieren", de ("Lädt das Update herunter, prüft es und installiert es. "
                                                         "Das FL Tool wird dafür kurz geschlossen und startet danach neu."), &install, 200);

        notesCard = &form.section (de ("Änderungen"));
        Ui::caption (notes, 13.0f, Theme::chrome);
        notesCard->addCustom (&notes, 60);
        notesRow = dynamic_cast<Ui::Row*> (notes.getParentComponent());

        auto& sup = form.section ("Supporter");
        supporterBtn.setButtonText (de ("Anzeigen"));
        supporterRow = sup.add (de ("Supporter-Liste"), de ("Alle, die den Kick Builder gekauft haben und genannt werden möchten."), &supporterBtn, 140);
        supporterBtn.onClick = [this] { Supporters::show (this); };

        auto& log = form.section ("Hilfe");
        reportBtn.setButtonText (de ("Melden …"));
        log.add ("Problem melden", de ("Schickt deine Beschreibung und das Protokoll direkt an OSTLERTEKKER."), &reportBtn, 140);
        logBtn.setButtonText (de ("Öffnen"));
        log.add ("Technische Details", de ("Protokoll-Datei mit Fehlermeldungen, für die Fehlersuche."), &logBtn, 140);
        reportBtn.onClick = [this] { Report::showDialog (this); };

        bar.setColour (juce::ProgressBar::foregroundColourId, Theme::red);
        bar.setColour (juce::ProgressBar::backgroundColourId, Theme::control);
        bar.setSize (360, 10);

        check.onClick = [this] { updater.checkNow(); };
        install.onClick = [this] { if (onInstall) onInstall(); };
        logBtn.onClick = []
        {
            if (auto* l = dynamic_cast<juce::FileLogger*> (juce::Logger::getCurrentLogger()))
                l->getLogFile().startAsProcess();
        };
        updater.addChangeListener (this);
        refresh();
    }

    ~UpdatesPage() override { updater.removeChangeListener (this); }

    // Anzahl der Supporter fuer die Zeile holen (hoechstens jede Minute)
    void refreshSupporters()
    {
        auto t = juce::Time::getMillisecondCounter();
        if (lastSupporterFetch != 0 && t - lastSupporterFetch < 60000) return;
        lastSupporterFetch = t;
        juce::Component::SafePointer<UpdatesPage> safe (this);
        License::fetchSupporters ([safe] (License::Supporters s)
        {
            if (safe == nullptr || ! s.ok) return;
            int n = s.names.size() + s.others;
            safe->supporterRow->setDescription (n == 0 ? de ("Noch niemand eingetragen – sei der Erste!")
                                                : juce::String (n) + de (" Supporter – danke! Klick auf „Anzeigen“ für alle Namen."));
            safe->relayout();
        });
    }

    void refresh()
    {
        refreshSupporters();
        using S = Updater::State;
        auto st = updater.getState();
        auto& r = updater.getRelease();
        installed.setText (UpdateConfig::installedVersion(), juce::dontSendNotification);
        latest.setText (r.version.isNotEmpty() ? r.version : juce::String (de ("–")), juce::dontSendNotification);
        state.setText (st == S::idle ? juce::String (de ("Noch nicht geprüft")) : updater.getMessage(), juce::dontSendNotification);
        state.setColour (juce::Label::textColourId, st == S::upToDate || st == S::ready ? Theme::ok
                                                    : st == S::error || st == S::offline ? Theme::warn : Theme::chrome);
        auto last = updater.getLastCheck();
        if (last.toMilliseconds() == 0 && settings.updateLastCheck > 0) last = juce::Time (settings.updateLastCheck);
        checked.setText (last.toMilliseconds() > 0 ? last.formatted (Lang::english() ? "%Y-%m-%d, %H:%M" : "%d.%m.%Y, %H:%M Uhr") : juce::String (de ("–")), juce::dontSendNotification);

        bool busy = st == S::checking || st == S::downloading || st == S::verifying;
        progressRow->setVisible (st == S::downloading || st == S::verifying);
        check.setEnabled (! busy);
        installRow->setVisible (updater.updateAvailable());
        install.setEnabled (st == S::available || st == S::ready || st == S::error);
        install.setButtonText (st == S::ready ? "Jetzt installieren" : st == S::downloading ? de ("Wird geladen …") : "Update installieren");

        bool hasNotes = updater.updateAvailable() && r.notes.isNotEmpty();
        notesCard->setVisible (hasNotes);
        if (hasNotes)
        {
            auto text = plainNotes (r.notes);
            notes.setText (text, juce::dontSendNotification);
            int lines = juce::StringArray::fromLines (text).size();
            notesRow->height = juce::jlimit (60, 400, lines * 19 + 24);
        }
        relayout();
    }

private:
    // Markdown der Release-Beschreibung lesbar machen
    static juce::String plainNotes (const juce::String& md)
    {
        juce::StringArray out;
        for (auto line : juce::StringArray::fromLines (md))
        {
            line = line.trimEnd();
            if (line.startsWith ("#")) line = line.trimCharactersAtStart ("# ");
            if (line.startsWith ("- ") || line.startsWith ("* ")) line = de ("•  ") + line.substring (2);
            out.add (line.replace ("**", "").replace ("`", ""));
        }
        return out.joinIntoString ("\n").trim();
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        settings.updateLastCheck = updater.getLastCheck().toMilliseconds();
        refresh();
    }

    AppSettings& settings;
    Updater& updater;
    std::function<void()> onInstall;
    juce::Label installed, latest, state, checked, notes;
    juce::ProgressBar bar { updater.progressRef() };
    juce::TextButton check, install, logBtn, reportBtn, supporterBtn;
    Ui::Row *progressRow = nullptr, *installRow = nullptr, *notesRow = nullptr, *supporterRow = nullptr;
    juce::uint32 lastSupporterFetch = 0;
    Ui::Card* notesCard = nullptr;
};

// ================================================================ Hauptfenster mit Seitenleiste
class MainComponent : public juce::Component, private juce::ChangeListener
{
public:
    MainComponent (AppSettings& s, std::function<void()> launch, std::function<void()> testSplash,
                   std::function<void()> overlayChanged, std::function<void()> overlayPreview)
        : settings (s),
          start (s, updater, launch, testSplash, [this] { updateNow(); }), splash (s, testSplash),
          overlay (s, std::move (overlayChanged), std::move (overlayPreview)),
          look (s), nano (s), nova (s, midiPorts, licenses), updates (s, updater, [this] { updateNow(); })
    {
        const char* names[] = { "Übersicht", "Startbildschirm", "FL-Design", "nanoKONTROL2", "APC Mini MK2", "Über FL", "KORG Custom Lab", "NovaStage", "Kick Builder", "Updates" };
        pages = { &start, &splash, &look, &nano, &nova.apcPage, &overlay, &korgLab, &nova, &kickHost, &updates };
        const Theme::Symbol symbols[] = { Theme::Symbol::home, Theme::Symbol::display, Theme::Symbol::palette,
                                          Theme::Symbol::sliders, Theme::Symbol::pads, Theme::Symbol::layers, Theme::Symbol::chip, Theme::Symbol::sliders, Theme::Symbol::kick, Theme::Symbol::update };
        const juce::uint32 tiles[] = { 0xff0a84ff, 0xffbf5af2, 0xffff9f0a, 0xff30d158, 0xff5e5ce6, 0xff32ade6, 0xffff6b00, 0xff00d8ff, 0xffff375f, 0xff8e8e93 };
        for (int i = 0; i < (int) pages.size(); ++i)
        {
            auto* b = nav.add (new NavButton (de (names[i]), symbols[i], juce::Colour (tiles[i])));
            b->onClick = [this, i] { show (i); };
            addAndMakeVisible (b);
            addChildComponent (pages[(size_t) i]);
        }
        start.onSetupImported = [this] { splash.refresh(); overlay.refresh(); look.reload(); nano.reload(); start.refresh(); };
        addAndMakeVisible (discord);
        addAndMakeVisible (fullscreen);
        fullscreen.onClick = [this] { toggleFullscreen(); };
        addAndMakeVisible (pinBtn);
        pinBtn.onClick = [this] { setPinned (! settings.pinned); };
        addChildComponent (menuBtn);
        menuBtn.onClick = [this] { sidebarCollapsed = false; resized(); repaint(); };
        addAndMakeVisible (glitchLogo);
        kick.onStateChanged = [this]
        {
            const bool bought = licenses.unlocked ("kickbuilder");          // ein Schluessel fuer beide Bereiche
            for (int p : { kickPage, novaPage, apcPage }) nav[p]->setTag (bought ? juce::String() : juce::String ("PAID"));
        };
        kick.onStateChanged();
        kickHost.onLayoutChanged = [this] { if (currentPage == kickPage) { resized(); repaint(); } };
        nav[korgPage]->setTag ("BETA", true);              // KORG Custom Lab: Beta, leuchtet sanft auf und ab
        nova.onLayoutChanged = [this] { if (currentPage == novaPage) show (novaPage); };
        nova.onWantVisible = [this] { if (onBringBack) onBringBack(); show (novaPage); };
        show (0);
        setSize (1180, 780);
        disableWheel (*this);

        // Beim Start leise nach Updates suchen
        updater.setLastCheck (juce::Time (settings.updateLastCheck));
        updater.addChangeListener (this);
        juce::Timer::callAfterDelay (1500, [safe = juce::Component::SafePointer<MainComponent> (this)]
        {
            if (safe != nullptr) safe->updater.checkNow();
        });
    }

    ~MainComponent() override { updater.removeChangeListener (this); }

    // "Jetzt aktualisieren": herunterladen, pruefen, nachfragen, installieren
    void updateNow()
    {
        show (updatesPage);
        installWhenReady = true;
        if (updater.getState() == Updater::State::ready) changeListenerCallback (&updater);
        else updater.download();
    }

    // Mausrad scrollt die Seite, statt Regler oder Auswahlfelder zu verstellen
    static void disableWheel (juce::Component& c)
    {
        for (auto* child : c.getChildren())
        {
            if (auto* s = dynamic_cast<juce::Slider*> (child)) s->setScrollWheelEnabled (false);
            if (auto* b = dynamic_cast<juce::ComboBox*> (child)) b->setScrollWheelEnabled (false);
            if (auto* e = dynamic_cast<juce::TextEditor*> (child); e != nullptr && ! e->isMultiLine())
                e->setJustification (juce::Justification::centredLeft);       // Text mittig wie bei macOS-Feldern
            disableWheel (*child);
        }
    }

    std::function<void()> onBringBack;                     // Fenster wieder zeigen (auch aus dem Hintergrund)
    void refresh() { start.refresh(); }
    void releaseMidi() { nano.releaseMidi(); nova.releaseMidi(); }
    // Fenster zu, Programm laeuft weiter: alles anhalten, was nur mit Fenster Sinn ergibt
    void goToBackground() { nova.goHome(); show (0); nano.releaseMidi(); }
    bool wantsBackground() const { return nova.unlocked(); }
    // Pruefmodus (--audit-shots <ordner>): jede Seite als Bild, dazu der ganze Inhalt jeder Seite (gescrollt)
    int numPages() const { return (int) pages.size(); }
    void auditShot (int index, const juce::File& dir)
    {
        show (index);
        auto save = [&dir] (const juce::Image& img, const juce::String& name)
        {
            auto f = dir.getChildFile (name); f.deleteFile();
            juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (img, o);
        };
        auto num = juce::String (index).paddedLeft ('0', 2);
        save (createComponentSnapshot (getLocalBounds()), num + "_seite.png");
        std::function<juce::Viewport* (juce::Component&)> findViewport = [&] (juce::Component& c) -> juce::Viewport*
        {
            for (auto* ch : c.getChildren())
            {
                if (! ch->isVisible()) continue;
                if (auto* v = dynamic_cast<juce::Viewport*> (ch); v != nullptr && v->getViewedComponent() != nullptr && v->getWidth() > 300) return v;
                if (auto* r = findViewport (*ch)) return r;
            }
            return nullptr;
        };
        if (auto* v = findViewport (*pages[(size_t) index]))
        {
            auto* inner = v->getViewedComponent();
            if (inner->getHeight() > v->getHeight() && inner->getHeight() < 20000)
                save (inner->createComponentSnapshot (inner->getLocalBounds()), num + "_inhalt.png");
        }
    }
    void importSetupFile (const juce::File& f) { show (0); start.importFile (f); }

    void show (int index)
    {
        for (int i = 0; i < (int) pages.size(); ++i)
        {
            pages[(size_t) i]->setVisible (i == index);
            nav[i]->selected = i == index;
            nav[i]->repaint();
        }
        if (index == 0) start.refresh();
        if (index == overlayPage) overlay.refresh();
        if (index == novaPage || index == apcPage) nova.refresh();
        if (index == updatesPage) updates.refresh();
        if (index == kickPage) kickHost.refresh();
        currentPage = index;
        // Kick Builder (freigeschaltet): linke Leiste weg, Fenster bleibt so gross wie es ist – zurueck ueber den Menue-Knopf
        sidebarCollapsed = (index == kickPage && licenses.unlocked ("kickbuilder")) || (index == novaPage && nova.fullPage());
        applyPin();
        resized(); repaint();
    }

    // Pinnadel oben in der Ecke: Fenster bleibt ueber FL
    std::function<void (bool)> onPin;
    bool wantsPin() const { return settings.pinned && currentPage != kickPage; }
    void applyPin()
    {
        pinBtn.setToggleState (settings.pinned, juce::dontSendNotification);
        pinBtn.setTooltip (settings.pinned ? Lang::tr ("Fenster ist angepinnt: Klick löst es") : Lang::tr ("Fenster über FL halten"));
        if (onPin) onPin (wantsPin());
    }
    void setPinned (bool on) { settings.pinned = on; settings.save(); applyPin(); }
    void toggleFullscreen()
    {
        if (settings.pinned && ! FullscreenButton::isOn (*this)) setPinned (false);          // Vollbild geht nur ohne Pinnadel
        FullscreenButton::toggle (*this);
    }
    // linke Leiste ausgeblendet? (Kick Builder)
    bool sidebarHidden() const { return sidebarCollapsed && (currentPage == kickPage || currentPage == novaPage); }
    // im Kick Builder ersetzt die Bibliothek das Menue in der linken Leiste
    juce::Component* browserForSidebar() { return sidebarHidden() && currentPage == kickPage ? kickHost.sideBrowser() : nullptr; }
    int sideW() { return sidebarHidden() ? (currentPage == kickPage && kickHost.sideBrowser() != nullptr ? browserWidth : railWidth) : sidebarWidth; }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::bg);
        if (sidebarHidden())
        {
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.fillRect (sideW() - 1, 0, 1, getHeight());
            return;
        }
        auto side = getLocalBounds().removeFromLeft (sidebarWidth);
        juce::ColourGradient grad (Theme::sidebar.brighter (0.03f), 0.0f, 0.0f, Theme::sidebar.darker (0.06f), 0.0f, (float) getHeight(), false);
        g.setGradientFill (grad);
        g.fillRect (side);
        g.setColour (juce::Colours::white.withAlpha (0.08f));          // feine Trennlinie auf Schwarz
        g.fillRect (side.getRight() - 1, 0, 1, getHeight());
        g.setColour (Theme::dim);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText ("FL TOOL", side.getX() + 24, 86, side.getWidth() - 40, 16, juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (11.5f));
        g.drawText (Lang::tr ("Version ") + juce::JUCEApplication::getInstance()->getApplicationVersion(),
                    side.getX() + 24, getHeight() - 34, side.getWidth() - 40, 16, juce::Justification::centredLeft);
    }

    // festes Wasserzeichen auch im Launcher
    void paintOverChildren (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().removeFromBottom (26.0f).removeFromRight (140.0f);
        g.setOpacity (0.2f);
        g.drawImage (Theme::logo(), r.reduced (12.0f, 6.0f), juce::RectanglePlacement::xRight | juce::RectanglePlacement::yBottom);
        g.setOpacity (1.0f);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        const bool hidden = sidebarHidden();
        for (auto* b : nav) b->setVisible (! hidden);
        for (juce::Component* c : { (juce::Component*) &discord, (juce::Component*) &glitchLogo, (juce::Component*) &fullscreen }) c->setVisible (! hidden);
        menuBtn.setVisible (hidden);
        pinBtn.setVisible (currentPage != kickPage || ! hidden);          // Kick Builder oeffnet eigene Fenster (Synths), die sonst dahinter laegen
        auto* browser = kickHost.sideBrowser();
        if (browser != nullptr && browser->getParentComponent() != this) addChildComponent (browser);
        if (browser != nullptr) browser->setVisible (hidden && currentPage == kickPage);
        if (currentPage != kickPage) browser = nullptr;
        if (hidden)
        {
            r.removeFromLeft (sideW());
            if (browser != nullptr)
            {
                browser->setBounds (0, 0, browserWidth, getHeight());
               #if OTFL_KICKPRO
                if (auto* sb = dynamic_cast<KickPro::SideBrowser*> (browser)) sb->setLeftReserve (railWidth - 6);
               #endif
            }
            menuBtn.setBounds (6, 6, railWidth - 12, railWidth - 12);
            menuBtn.toFront (false);
            pinBtn.setBounds (6, railWidth + 2, railWidth - 12, railWidth - 12); pinBtn.toFront (false);
            for (auto* p : pages) p->setBounds (r);
            return;
        }
        auto side = r.removeFromLeft (sidebarWidth);
        side.removeFromTop (120);
        for (int i = 0; i < nav.size(); ++i)
        {
            if (i == kickPage) side.removeFromTop (12);          // bezahlter Bereich etwas abgesetzt
            if (i == updatesPage) side.removeFromTop (4);
            nav[i]->setBounds (side.removeFromTop (34).reduced (10, 2));
        }
        for (auto* p : pages) p->setBounds (r);
        auto sideAll = getLocalBounds().removeFromLeft (sidebarWidth);
        glitchLogo.setBounds (sideAll.reduced (22, 0).withHeight (60).withY (24));
        pinBtn.setBounds (sideAll.getRight() - 32, 4, 26, 26); pinBtn.toFront (false);
        fullscreen.setBounds (sideAll.getRight() - 46, getHeight() - 40, 28, 28);
        discord.setBounds (sideAll.removeFromBottom (92).removeFromTop (44).reduced (14, 4));
    }

    // F11 (alle Systeme) bzw. Ctrl+Cmd+F (Mac) schaltet Vollbild um
    bool keyPressed (const juce::KeyPress& k) override
    {
        bool macCombo = k.getKeyCode() == 'F' && k.getModifiers().isCommandDown() && k.getModifiers().isCtrlDown();
        if (k.getKeyCode() == juce::KeyPress::F11Key || macCombo)
        {
            toggleFullscreen();
            return true;
        }
        return false;
    }
    void parentSizeChanged() override { fullscreen.repaint(); resized(); repaint(); }

private:
    // Knopf zum BWK-Discord (oeffnet die Einladung im Browser / in der Discord-App)
    struct DiscordButton : juce::Button
    {
        DiscordButton() : juce::Button ("BWK Discord")
        {
            setTooltip ("https://discord.gg/CfkVCVs7S5");
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            onClick = [] { juce::URL ("https://discord.gg/CfkVCVs7S5").launchInDefaultBrowser(); };
        }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            auto r = getLocalBounds().toFloat();
            auto blurple = juce::Colour (0xff5865f2);
            auto fill = down ? blurple.darker (0.2f) : over ? blurple.brighter (0.12f) : blurple;
            g.setColour (fill);
            g.fillRoundedRectangle (r, 10.0f);
            auto ic = r.removeFromLeft (r.getHeight()).reduced (r.getHeight() * 0.26f);
            juce::Path face;
            face.addRoundedRectangle (ic.getX(), ic.getY() + ic.getHeight() * 0.12f, ic.getWidth(), ic.getHeight() * 0.76f, ic.getHeight() * 0.32f);
            g.setColour (juce::Colours::white);
            g.fillPath (face);
            g.setColour (fill);
            float e = ic.getWidth() * 0.16f;
            g.fillEllipse (ic.getX() + ic.getWidth() * 0.24f, ic.getCentreY() - e * 0.6f, e, e * 1.2f);
            g.fillEllipse (ic.getRight() - ic.getWidth() * 0.24f - e, ic.getCentreY() - e * 0.6f, e, e * 1.2f);
            g.setColour (juce::Colours::white);
            g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
            g.drawText ("BWK Discord", r.withTrimmedRight (10), juce::Justification::centredLeft, false);
        }
    };
    DiscordButton discord;
    // Vollbild an/aus (Mac: echtes macOS-Vollbild, Windows: ganzer Bildschirm). Kuerzel: F11, Mac auch Ctrl+Cmd+F
    struct FullscreenButton : juce::Button
    {
        FullscreenButton() : juce::Button ("Vollbild")
        {
            setTooltip (Lang::tr ("Vollbild an/aus (F11)"));
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            onClick = [this] { toggle (*this); };
        }
        static juce::ResizableWindow* windowOf (juce::Component& c)
        {
            if (auto* w = c.findParentComponentOfClass<juce::ResizableWindow>()) return w;
            return dynamic_cast<juce::ResizableWindow*> (c.getTopLevelComponent());
        }
        static bool isOn (juce::Component& c) { auto* w = windowOf (c); return w != nullptr && w->isFullScreen(); }
        static void toggle (juce::Component& c)
        {
            if (auto* w = windowOf (c)) w->setFullScreen (! w->isFullScreen());
        }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            auto r = getLocalBounds().toFloat().reduced (1.0f);
            g.setColour (juce::Colours::white.withAlpha (down ? 0.5f : over ? 0.38f : 0.22f));
            g.drawRoundedRectangle (r, 6.0f, 1.0f);
            // Pfeile nach aussen (Vollbild an) bzw. nach innen (Vollbild aus)
            bool on = isOn (*this);
            auto ic = r.reduced (r.getWidth() * 0.28f);
            float k = ic.getWidth() * 0.36f;
            juce::Path p;
            auto corner = [&] (juce::Point<float> c, float dx, float dy)
            {
                if (on) { c = c + juce::Point<float> (dx * k, dy * k); dx = -dx; dy = -dy; }
                p.startNewSubPath (c.x + dx * k, c.y); p.lineTo (c); p.lineTo (c.x, c.y + dy * k);
            };
            corner (ic.getTopLeft(), 1, 1);
            corner (ic.getTopRight(), -1, 1);
            corner (ic.getBottomLeft(), 1, -1);
            corner (ic.getBottomRight(), -1, -1);
            g.setColour (Theme::chrome.withAlpha (over || down ? 0.95f : 0.7f));
            g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    };
    FullscreenButton fullscreen;
    // Pinnadel: schraeg und grau = lose, gerade und farbig = Fenster bleibt ueber FL
    struct PinButton : juce::Button
    {
        PinButton() : juce::Button ("Pinnadel") { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const bool on = getToggleState(); auto r = getLocalBounds().toFloat().reduced (1.0f);
            if (on || over || down) { g.setColour (on ? Theme::red.withAlpha (down ? 1.0f : 0.9f) : juce::Colours::white.withAlpha (down ? 0.2f : 0.1f)); g.fillRoundedRectangle (r, 7.0f); }
            juce::Path p;                                                    // 20 x 20: Kopf, Hals, Teller, Nadel
            p.addRoundedRectangle (5.5f, 1.0f, 9.0f, 2.6f, 1.2f);
            p.addQuadrilateral (7.2f, 3.4f, 12.8f, 3.4f, 13.4f, 9.4f, 6.6f, 9.4f);
            p.addRoundedRectangle (3.8f, 9.2f, 12.4f, 2.6f, 1.2f);
            p.addTriangle (9.1f, 11.6f, 10.9f, 11.6f, 10.0f, 19.0f);
            const float s = r.getHeight() * 0.68f / 20.0f;
            g.setColour (on ? juce::Colours::white : Theme::chrome.withAlpha (over ? 0.95f : 0.65f));
            g.fillPath (p, juce::AffineTransform::translation (-10.0f, -10.0f).rotated (on ? 0.0f : 0.7f).scaled (s).translated (r.getCentre()));
        }
    };
    PinButton pinBtn;
    GlitchLogo glitchLogo;



    // Eintrag der Seitenleiste wie in den macOS-Systemeinstellungen: farbiges Symbol + Text,
    // Auswahl als gefuellte, abgerundete Zeile in der Akzentfarbe
    struct NavButton : juce::Button, private juce::Timer
    {
        NavButton (const juce::String& t, Theme::Symbol s, juce::Colour c) : juce::Button (t), symbol (s), tile (c) {}
        ~NavButton() override { stopTimer(); }
        // Abzeichen wie das PRO-Logo von KICK PRO (kleines hochgestelltes Schild, Verlauf Lila -> Weiss).
        // pulse = sanft auf- und ableuchten (z. B. BETA)
        void setTag (const juce::String& t, bool pulse = false)
        {
            tag = t; pulsing = pulse && t.isNotEmpty();
            if (pulsing) startTimerHz (30); else stopTimer();
            repaint();
        }
        float glow() const { return pulsing ? 0.5f + 0.5f * std::sin (phase) : 0.0f; }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            auto r = getLocalBounds().toFloat();
            if (selected)                                           // kein Balken: nur kleine pinke Markierung links
            {
                g.setColour (Theme::red);
                g.fillRoundedRectangle (r.getX(), r.getCentreY() - 8.0f, 3.0f, 16.0f, 1.5f);
            }
            auto icon = r.withTrimmedLeft (8.0f).removeFromLeft (20.0f).withSizeKeepingCentre (20.0f, 20.0f);
            Theme::drawSymbol (g, symbol, icon, tile);
            g.setColour (selected ? juce::Colours::white : Theme::chrome.withAlpha (over || down ? 0.9f : 0.62f));
            juce::Font font (juce::FontOptions (13.5f, selected ? juce::Font::bold : juce::Font::plain));
            g.setFont (font);
            auto text = Lang::tr (getButtonText());
            g.drawText (text, r.withTrimmedLeft (37), juce::Justification::centredLeft);
            if (tag.isNotEmpty())                               // z. B. "PAID" oder "BETA"
            {
                float x = r.getX() + 37.0f + juce::GlyphArrangement::getStringWidth (font, text) + 7.0f;
                // runde Kapsel neben dem Text, gut lesbar (wie die iPhone-Abzeichen)
                juce::Font bf (juce::FontOptions (9.0f, juce::Font::bold).withStyle ("Black"));
                bf.setExtraKerningFactor (0.08f);
                float h = 14.0f, w = juce::GlyphArrangement::getStringWidth (bf, tag) + 11.0f;
                auto badgeR = juce::Rectangle<float> (x, r.getCentreY() - h * 0.5f + 0.5f, w, h);
                if (badgeR.getRight() > r.getRight() - 4.0f) badgeR.setX (r.getRight() - 4.0f - w);
                const juce::Colour glowCol = juce::Colours::white;      // weiss wie bei Apple
                if (pulsing)                                    // weicher Schein, der auf- und abschwillt
                {
                    float a = glow();
                    for (int i = 4; i >= 1; --i)
                    {
                        g.setColour (glowCol.withAlpha (0.09f * a * (5 - i) / 4.0f + 0.02f * a));
                        g.fillRoundedRectangle (badgeR.expanded ((float) i * 1.3f), h * 0.5f + (float) i);
                    }
                }
                g.setColour (juce::Colours::white.withAlpha (pulsing ? 0.82f + 0.18f * glow() : 0.95f));
                g.fillRoundedRectangle (badgeR, h * 0.5f);
                g.setColour (juce::Colour (0xff0b0d10));
                g.setFont (bf);
                g.drawText (tag, badgeR.translated (0.0f, 0.5f), juce::Justification::centred);
            }
            if (badge)
            {
                auto dot = juce::Rectangle<float> (r.getRight() - 22, r.getCentreY() - 5, 10, 10);
                g.setColour (Theme::red);
                g.fillEllipse (dot);
            }
        }
        void timerCallback() override { phase += 0.11f; if (phase > juce::MathConstants<float>::twoPi) phase -= juce::MathConstants<float>::twoPi; repaint(); }
        Theme::Symbol symbol;
        juce::Colour tile;
        bool selected = false, badge = false, pulsing = false;
        float phase = 0.0f;
        juce::String tag;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        settings.updateLastCheck = updater.getLastCheck().toMilliseconds();
        settings.save();
        nav[updatesPage]->badge = updater.updateAvailable();
        nav[updatesPage]->repaint();
        if (start.isVisible()) start.refresh();

        if (installWhenReady && updater.getState() == Updater::State::ready)
        {
            installWhenReady = false;
            auto options = juce::MessageBoxOptions::makeOptionsOkCancel (juce::MessageBoxIconType::NoIcon,
                               de ("Update installieren?"),
                               de ("Version ") + updater.getRelease().version + de (" ist bereit. Das FL Tool wird dafür kurz geschlossen und startet danach neu."),
                               "Installieren", "Abbrechen", this);
            juce::AlertWindow::showAsync (options, [this] (int result)
            {
                if (result != 1) return;
                auto r = updater.install();
                if (r.wasOk()) juce::JUCEApplication::getInstance()->systemRequestedQuit();
                else juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon, "Update", r.getErrorMessage());
            });
        }
        if (installWhenReady && (updater.getState() == Updater::State::error || updater.getState() == Updater::State::offline))
            installWhenReady = false;
    }

    static constexpr int sidebarWidth = 210, railWidth = 44, browserWidth = 250;
    int currentPage = 0;
    bool sidebarCollapsed = false;
    // Menue-Knopf in der schmalen Leiste (Kick Builder im Vollbild): Vollbild aus, linke Leiste wieder da
    struct MenuButton : juce::Button
    {
        MenuButton() : juce::Button ("Menü") { setTooltip (Lang::tr (juce::String::fromUTF8 ("Hauptmenü zeigen"))); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            auto r = getLocalBounds().toFloat().reduced (1.0f);
            g.setColour (juce::Colours::white.withAlpha (down ? 0.5f : over ? 0.38f : 0.22f));
            g.drawRoundedRectangle (r, 7.0f, 1.0f);
            g.setColour (Theme::chrome.withAlpha (over || down ? 0.95f : 0.75f));
            auto c = r.reduced (r.getWidth() * 0.3f, r.getHeight() * 0.32f);
            for (int i = 0; i < 3; ++i) { float y = c.getY() + c.getHeight() * (float) i / 2.0f; g.fillRoundedRectangle (c.getX(), y - 1.0f, c.getWidth(), 2.0f, 1.0f); }
        }
    };
    MenuButton menuBtn;
    static constexpr int apcPage = 4, overlayPage = 5, korgPage = 6, novaPage = 7, kickPage = 8, updatesPage = 9;
    AppSettings& settings;
    Updater updater;
    bool installWhenReady = false;
    StartPage start;
    SplashPage splash;
    OverlayPage overlay;
    ThemePage look;
    NanoPage nano;
    MidiPorts::Manager midiPorts;                          // laufen, solange das FL Tool offen ist
    License::Manager licenses;
    NovaStage::Host nova;
    UpdatesPage updates;
    KickBuilderPage kick { licenses };
    KickHost kickHost { licenses, kick };
    KorgLabPage korgLab;
    std::vector<juce::Component*> pages;
    juce::OwnedArray<NavButton> nav;
    juce::TooltipWindow tips { this, 500 };
};
