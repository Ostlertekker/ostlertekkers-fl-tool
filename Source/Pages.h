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
#include "AppActions.h"
#include "Dashboard.h"
#include "SettingsPage.h"

// Video/GIF-Datei oder Bild auswaehlen
inline void chooseFile (std::unique_ptr<juce::FileChooser>& chooser, const juce::String& title, const juce::String& pattern,
                        juce::File::SpecialLocationType where, std::function<void (juce::File)> done)
{
    chooser = std::make_unique<juce::FileChooser> (title, juce::File::getSpecialLocation (where), pattern);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [done] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) done (fc.getResult()); });
}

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
        volume.setTextValueSuffix (" %"); Motion::asVolume (volume);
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
        auto& mm = form.section ("Mini-Meter");
        mm.add ("Mini-Meter zeigen", de ("Kleines Fenster mit Pegel, Spektrum, Stereobild und Lautheit. Reagiert auf die Musik aus FL Studio."), &meterOn, 44);
        meterStyle.addItem ("Spektrum", 1); meterStyle.addItem ("Wellenform", 2);
        mm.add ("Ansicht", de ("Umschalten geht auch per Doppelklick auf das Fenster. Ziehen verschiebt es, die Ecke unten rechts ändert die Größe."), &meterStyle, 180);
        meterOn.onClick = [this] { if (onMeter) onMeter (meterOn.getToggleState()); };
        meterStyle.onChange = [this] { settings.meterWave = meterStyle.getSelectedId() == 2; settings.save(); };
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
        meterOn.setToggleState (settings.meterOn, juce::dontSendNotification);
        meterStyle.setSelectedId (settings.meterWave ? 2 : 1, juce::dontSendNotification);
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

public:
    std::function<void (bool)> onMeter;
private:
    juce::ToggleButton meterOn; juce::ComboBox meterStyle;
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
          start (s, updater, actions, launch, testSplash, [this] { updateNow(); }, [this] (StartPage::Target t)
          {
              using T = StartPage::Target;
              show (t == T::splash ? splashPage : t == T::look ? lookPage : t == T::controller ? nanoPage : t == T::kick ? kickPage : t == T::nova ? novaPage : updatesPage);
          }), splash (s, testSplash),
          overlay (s, std::move (overlayChanged), std::move (overlayPreview)),
          look (s), nano (s), nova (s, midiPorts, licenses), updates (s, updater, [this] { updateNow(); }),
          options (s, updater, actions, [this] (SettingsPage::Target t) { show (t == SettingsPage::Target::look ? lookPage : t == SettingsPage::Target::overlay ? overlayPage : updatesPage); })
    {
        const char* names[] = { "Übersicht", "Startbildschirm", "FL-Design", "nanoKONTROL2", "APC Mini MK2", "Über FL", "KORG Custom Lab", "NovaStage", "Kick Builder", "Updates", "Einstellungen" };
        pages = { &start, &splash, &look, &nano, &nova.apcPage, &overlay, &korgLab, &nova, &kickHost, &updates, &options };
        const Theme::Symbol symbols[] = { Theme::Symbol::home, Theme::Symbol::display, Theme::Symbol::palette,
                                          Theme::Symbol::sliders, Theme::Symbol::pads, Theme::Symbol::layers, Theme::Symbol::chip, Theme::Symbol::bars, Theme::Symbol::kick, Theme::Symbol::update, Theme::Symbol::gear };
        const juce::uint32 tiles[] = { 0xff0a84ff, 0xffbf5af2, 0xffff9f0a, 0xff30d158, 0xff5e5ce6, 0xff32ade6, 0xffff6b00, 0xff00c7e6, 0xffff375f, 0xff7c7c84, 0xff7c7c84 };
        for (int i = 0; i < (int) pages.size(); ++i)
        {
            auto* b = nav.add (new NavButton (de (names[i]), symbols[i], juce::Colour (tiles[i])));
            b->onClick = [this, i] { show (i); };
            addAndMakeVisible (b);
            addChildComponent (pages[(size_t) i]);
        }
        actions.parent = this;
        actions.onSetupImported = [this] { splash.refresh(); overlay.refresh(); look.reload(); nano.reload(); };
        actions.onChanged = [this] { start.refresh(); options.refresh(); };
        options.onPin = [this] (bool on) { setPinned (on); };
        options.onCompact = [this] (bool on) { setCompact (on); };
       #if OTFL_KICKPRO
        KickPro::Col::setTone (Theme::bg, Glass::on());
       #endif
        options.onTone = [this]
        {
            Theme::setTone (Theme::toneFor (settings.blackTone, settings.glassTone));
           #if OTFL_KICKPRO
            KickPro::Col::setTone (Theme::bg, Glass::on());
           #endif
            if (auto* l = dynamic_cast<Theme::LookAndFeel*> (&juce::LookAndFeel::getDefaultLookAndFeel())) l->applyColours();
            if (auto* top = getTopLevelComponent()) { top->sendLookAndFeelChange(); if (auto* w = dynamic_cast<juce::ResizableWindow*> (top)) w->setBackgroundColour (Theme::bg); Platform::matchTitleBar (*top, Theme::bg); }
            repaint();
        };
        addAndMakeVisible (meterBtn);
        meterBtn.onClick = [this] { if (onMeter) onMeter (! settings.meterOn); };
        overlay.onMeter = [this] (bool on) { if (onMeter) onMeter (on); };
        addAndMakeVisible (compactBtn);
        compactBtn.onClick = [this] { setCompact (! settings.compactSidebar); };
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
            const bool kickOn = licenses.unlocked (License::kickBuilder), novaOn = licenses.unlocked (License::novaStage);   // zwei getrennte Lizenzen
            for (int p : { kickPage, novaPage, apcPage }) nav[p]->setTag ((p == kickPage ? kickOn : novaOn) ? juce::String() : juce::String ("PAID"));
        };
        kick.onStateChanged();
        kickHost.onLayoutChanged = [this] { if (currentPage == kickPage) { resized(); repaint(); } };
        nav[korgPage]->setTag ("BETA");
        nova.onLayoutChanged = [this] { if (currentPage == novaPage) show (novaPage); };
        nova.onWantVisible = [this] { if (onBringBack) onBringBack(); show (novaPage); };
        setSize (1180, 780);
        show (0);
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
                { e->setJustification (juce::Justification::centredLeft); e->setIndents (8, 0); }       // Text mittig wie bei macOS-Feldern
            disableWheel (*child);
        }
    }

    std::function<void()> onBringBack;                     // Fenster wieder zeigen (auch aus dem Hintergrund)
    void refresh() { start.refresh(); if (options.isVisible()) options.refresh(); }
    void releaseMidi() { nano.releaseMidi(); nova.releaseMidi(); }
    // Fenster zu, Programm laeuft weiter: alles anhalten, was nur mit Fenster Sinn ergibt
    void goToBackground() { nova.goHome(); show (0); nano.releaseMidi(); }
    bool wantsBackground() const { return nova.unlocked() || settings.meterOn; }
    std::function<void (bool)> onMeter;
    void showMeterState() { meterBtn.setToggleState (settings.meterOn, juce::dontSendNotification); overlay.refresh(); }
    // Pruefmodus (--audit-shots <ordner>): jede Seite als Bild, dazu der ganze Inhalt jeder Seite (gescrollt)
    int numPages() const { return (int) pages.size(); }
    bool auditing = false;
    void auditShot (int index, const juce::File& dir)
    {
        auditing = NanoUi::noMotion() = true;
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
        if (index == settingsPage)                                           // alle Reiter der Einstellungen
        {
            for (int t = 1; t < options.numTabs(); ++t) { options.showTab (t); save (createComponentSnapshot (getLocalBounds()), num + "_reiter" + juce::String (t) + ".png"); }
            options.showTab (0);
        }
        if (index == lookPage)
        {
            for (int t = 1; t < look.numTabs(); ++t) { look.showTab (t); save (createComponentSnapshot (getLocalBounds()), num + "_reiter" + juce::String (t) + ".png"); }
            look.showTab (0);
        }
        if (auto* v = findViewport (*pages[(size_t) index]))
        {
            auto* inner = v->getViewedComponent();
            if (inner->getHeight() > v->getHeight() && inner->getHeight() < 20000)
                save (inner->createComponentSnapshot (inner->getLocalBounds()), num + "_inhalt.png");
        }
    }
    void importSetupFile (const juce::File& f) { show (0); actions.importFile (f); }

    void show (int index)
    {
        const bool changed = index != currentPage;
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
        if (index == settingsPage) options.refresh();
        if (index == kickPage) kickHost.refresh();
        currentPage = index;
        // Kick Builder (freigeschaltet): linke Leiste weg, Fenster bleibt so gross wie es ist – zurueck ueber den Menue-Knopf
        sidebarCollapsed = (index == kickPage && licenses.unlocked ("kickbuilder")) || (index == novaPage && nova.fullPage());
        applyPin();
        resized(); repaint();
        // Seitenwechsel: neue Seite blendet kurz ein (nicht bei den grossen Arbeitsflaechen, nicht im Pruefmodus)
        if (changed && ! auditing && isShowing() && index != kickPage && index != novaPage)
            Motion::fadeIn (*pages[(size_t) index]);
    }

    // Seitenleiste nur mit Symbolen
    void setCompact (bool on)
    {
        settings.compactSidebar = on; settings.save(); options.refresh(); resized(); repaint();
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
    void setPinned (bool on) { settings.pinned = on; settings.save(); applyPin(); options.refresh(); }
    void toggleFullscreen()
    {
        if (settings.pinned && ! FullscreenButton::isOn (*this)) setPinned (false);          // Vollbild geht nur ohne Pinnadel
        FullscreenButton::toggle (*this);
    }
    // linke Leiste ausgeblendet? (Kick Builder)
    bool charmAllowed() const { return ! sidebarHidden() && currentPage != lookPage && currentPage != korgPage; }     // dort hinge er vor der Vorschau bzw. vor den Knoepfen
    ThemePage& lookForTests() { return look; }
    bool sidebarHidden() const { return sidebarCollapsed && (currentPage == kickPage || currentPage == novaPage); }
    // im Kick Builder ersetzt die Bibliothek das Menue in der linken Leiste
    juce::Component* browserForSidebar() { return sidebarHidden() && currentPage == kickPage ? kickHost.sideBrowser() : nullptr; }
    int sideW() { return sidebarHidden() ? (currentPage == kickPage && kickHost.sideBrowser() != nullptr ? browserWidth : railWidth) : barWidth(); }
    int barWidth() const { return settings.compactSidebar ? compactWidth : sidebarWidth; }

    void paint (juce::Graphics& g) override
    {
        Glass::page (g, *this, Theme::bg);
        if (sidebarHidden())
        {
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.fillRect (sideW() - 1, 0, 1, getHeight());
            return;
        }
        auto side = getLocalBounds().removeFromLeft (barWidth());
        {   // schwebende Leiste mit runden Ecken wie im aktuellen macOS
            auto bar = side.toFloat().reduced ((float) barGap).withTrimmedRight (-(float) barGap * 0.5f);
            if (Glass::on()) Glass::sheet (g, bar, Theme::barRadius, 1.15f);
            else { g.setColour (Theme::sidebar); g.fillRoundedRectangle (bar, Theme::barRadius); }
            if (! Glass::on()) { g.setColour (juce::Colours::white.withAlpha (0.05f)); g.drawRoundedRectangle (bar.reduced (0.5f), Theme::barRadius - 0.5f, 1.0f); }
        }
        if (juce::isPositiveAndBelow (currentPage, nav.size()))             // Auswahl gleitet von Eintrag zu Eintrag
        {
            auto b = nav[currentPage]->getBounds().toFloat();
            navGlide.step (*this, currentPage, b.getY(), b.getBottom(), side);
            const auto pill = b.withTop (navGlide.lo).withBottom (navGlide.hi);
            g.setColour (Theme::red.withAlpha (Glass::on() ? 0.80f : 1.0f)); g.fillRoundedRectangle (pill, 9.0f); if (Glass::on()) Glass::rim (g, pill, 9.0f, 1.5f);
        }
        const bool small = settings.compactSidebar;
        for (auto& [title, y] : groupTitles)
        {
            if (small) { g.setColour (juce::Colours::white.withAlpha (0.08f)); if (y > 60) g.fillRect (side.getX() + 18, y + 4, side.getWidth() - 36, 1); continue; }
            g.setColour (Theme::dim.withAlpha (0.8f)); g.setFont (juce::FontOptions (12.0f, juce::Font::bold)); g.drawText (Lang::tr (title), side.getX() + 24, y, side.getWidth() - 40, 16, juce::Justification::centredLeft);
        }
        if (small) return;
        g.setColour (Theme::dim); g.setFont (juce::FontOptions (11.0f));
        g.drawText (Lang::tr ("Version ") + UpdateConfig::installedVersion(), side.getX() + 24, getHeight() - 42, 90, 20, juce::Justification::centredLeft);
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
        for (juce::Component* c : { (juce::Component*) &discord, (juce::Component*) &glitchLogo, (juce::Component*) &fullscreen, (juce::Component*) &compactBtn, (juce::Component*) &meterBtn }) c->setVisible (! hidden);
        if (settings.compactSidebar) glitchLogo.setVisible (false);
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
        const bool small = settings.compactSidebar; const int bar = barWidth();
        auto side = r.removeFromLeft (bar);
        for (auto* p : pages) p->setBounds (r);
        // Gruppen: Reihenfolge im Menue, unabhaengig von der Nummer der Seite
        struct Group { const char* title; std::vector<int> items; };
        static const std::vector<Group> groups { { "Start", { startPage, splashPage } }, { "Controller", { nanoPage, apcPage } }, { "Design & Stage", { lookPage, novaPage, overlayPage } },
                                                 { "Tools", { kickPage, korgPage } }, { "System", { updatesPage, settingsPage } } };
        groupTitles.clear(); int y = small ? 50 : 92;
        for (auto& gr : groups)
        {
            groupTitles.push_back ({ gr.title, y }); y += small ? 10 : 21;
            for (int i : gr.items) { nav[i]->compact = small; nav[i]->setTooltip (small ? Lang::tr (nav[i]->getButtonText()) : juce::String()); nav[i]->setBounds (side.getX() + (small ? 14 : 16), y, bar - (small ? 24 : 28), small ? 34 : 31); y += small ? 36 : 32; }
            y += small ? 4 : 12;
        }
        glitchLogo.setBounds (28 - GlitchLogo::padX, 26, bar - 52 + 2 * GlitchLogo::padX, 64);
        pinBtn.setBounds (small ? (bar - 26) / 2 + 2 : bar - 34, small ? 16 : 12, 26, 26); pinBtn.toFront (false);
        const int by = getHeight() - 46;
        if (small) { const int mx = (bar - 28) / 2 + 2; compactBtn.setBounds (mx, by, 28, 28); fullscreen.setBounds (mx, by - 34, 28, 28); meterBtn.setBounds (mx, by - 68, 28, 28); discord.setBounds (14, by - 106, bar - 24, 32); }
        else { compactBtn.setBounds (bar - 44, by, 28, 28); fullscreen.setBounds (bar - 74, by, 28, 28); meterBtn.setBounds (bar - 104, by, 28, 28); discord.setBounds (16, by - 40, bar - 28, 32); }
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
            const auto blurple = juce::Colour (0xff5865f2); const bool small = r.getWidth() < 80.0f;
            const auto fill = juce::Colours::white.withAlpha (down ? 0.20f : over ? 0.14f : 0.08f);
            g.setColour (fill); g.fillRoundedRectangle (r, small ? 9.0f : r.getHeight() * 0.5f);
            if (small) r = r.withSizeKeepingCentre (r.getHeight(), r.getHeight());
            auto ic = r.removeFromLeft (r.getHeight()).reduced (r.getHeight() * 0.26f);
            juce::Path face;
            face.addRoundedRectangle (ic.getX(), ic.getY() + ic.getHeight() * 0.12f, ic.getWidth(), ic.getHeight() * 0.76f, ic.getHeight() * 0.32f);
            const auto ink = blurple.interpolatedWith (juce::Colours::white, 0.25f);
            g.setColour (ink);
            g.fillPath (face);
            g.setColour (Theme::solid (Theme::sidebar).overlaidWith (fill));
            float e = ic.getWidth() * 0.16f;
            g.fillEllipse (ic.getX() + ic.getWidth() * 0.24f, ic.getCentreY() - e * 0.6f, e, e * 1.2f);
            g.fillEllipse (ic.getRight() - ic.getWidth() * 0.24f - e, ic.getCentreY() - e * 0.6f, e, e * 1.2f);
            if (small) return;
            g.setColour (Theme::chrome);
            g.setFont (juce::FontOptions (14.0f));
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
            if (over || down) { g.setColour (juce::Colours::white.withAlpha (down ? 0.2f : 0.1f)); g.fillRoundedRectangle (r, 7.0f); }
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
    // Seitenleiste schmal / breit
    struct CompactButton : juce::Button
    {
        CompactButton() : juce::Button ("Seitenleiste") { setTooltip (Lang::tr ("Seitenleiste schmal/breit")); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            auto r = getLocalBounds().toFloat().reduced (1.0f);
            if (over || down) { g.setColour (juce::Colours::white.withAlpha (down ? 0.2f : 0.1f)); g.fillRoundedRectangle (r, 7.0f); }
            auto c = r.withSizeKeepingCentre (16.0f, 13.0f); g.setColour (Theme::chrome.withAlpha (over ? 0.95f : 0.65f));
            g.drawRoundedRectangle (c, 3.0f, 1.4f); g.fillRect (c.getX() + 5.2f, c.getY(), 1.3f, c.getHeight());
        }
    };
    CompactButton compactBtn;
    // Mini-Meter ein/aus: vier kleine Pegel, farbig = an
    struct MeterButton : juce::Button
    {
        MeterButton() : juce::Button ("Mini-Meter") { setTooltip (Lang::tr ("Mini-Meter ein/aus")); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const bool on = getToggleState(); auto r = getLocalBounds().toFloat().reduced (1.0f);
            if (on || over || down) { g.setColour (on ? Theme::red.withAlpha (down ? 1.0f : 0.9f) : juce::Colours::white.withAlpha (down ? 0.2f : 0.1f)); g.fillRoundedRectangle (r, 7.0f); }
            auto c = r.withSizeKeepingCentre (15.0f, 14.0f); g.setColour (on ? juce::Colours::white : Theme::chrome.withAlpha (over ? 0.95f : 0.65f));
            const float hs[] = { 0.45f, 0.8f, 1.0f, 0.6f }; for (int i = 0; i < 4; ++i) { const float h = c.getHeight() * hs[i]; g.fillRoundedRectangle (c.getX() + (float) i * 4.0f, c.getBottom() - h, 2.6f, h, 1.2f); }
        }
    };
    MeterButton meterBtn;
    std::vector<std::pair<juce::String, int>> groupTitles;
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
    struct NavButton : juce::Button
    {
        NavButton (const juce::String& t, Theme::Symbol s, juce::Colour c) : juce::Button (t), symbol (s), tile (c) {}
        void setTag (const juce::String& t) { tag = t; repaint(); }              // z. B. "PAID" oder "BETA"
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            auto r = getLocalBounds().toFloat();
            const auto move = Motion::touch (*this, over, down);
            if (! selected && move.glow > 0.0f) { g.setColour (juce::Colours::white.withAlpha (0.06f * move.glow + 0.04f * move.press)); g.fillRoundedRectangle (r, 9.0f); }     // die Auswahl selbst malt die Leiste (gleitet)
            if (compact)
            {
                Theme::drawSymbol (g, symbol, r.withSizeKeepingCentre (24.0f, 24.0f), tile);
                if (badge) { g.setColour (Theme::red); g.fillEllipse (r.getRight() - 9.0f, r.getY() + 3.0f, 7.0f, 7.0f); }
                return;
            }
            Theme::drawSymbol (g, symbol, r.withTrimmedLeft (8.0f).removeFromLeft (21.0f).withSizeKeepingCentre (21.0f, 21.0f), tile);
            g.setColour (selected ? juce::Colours::white : Theme::chrome.withAlpha (over || down ? 1.0f : 0.9f));
            juce::Font font (juce::FontOptions (14.0f));
            g.setFont (font);
            auto text = Lang::tr (getButtonText());
            g.drawText (text, r.withTrimmedLeft (37), juce::Justification::centredLeft);
            if (tag.isNotEmpty())                               // z. B. "PAID" oder "BETA"
            {
                // dezentes Abzeichen rechts am Rand: nur Kontur und Schrift
                juce::Font bf (juce::FontOptions (8.5f, juce::Font::bold)); bf.setExtraKerningFactor (0.06f);
                const float h = 14.0f, w = juce::GlyphArrangement::getStringWidth (bf, tag) + 11.0f;
                auto badgeR = juce::Rectangle<float> (r.getRight() - 9.0f - w, r.getCentreY() - h * 0.5f, w, h);
                g.setColour (juce::Colours::white.withAlpha (selected ? 0.24f : 0.10f)); g.fillRoundedRectangle (badgeR, h * 0.5f);
                g.setColour (Theme::chrome.withAlpha (selected ? 1.0f : 0.72f)); g.setFont (bf); g.drawText (tag, badgeR, juce::Justification::centred);
            }
            if (badge)
            {
                auto dot = juce::Rectangle<float> (r.getRight() - 18, r.getCentreY() - 4, 8, 8);
                g.setColour (selected ? juce::Colours::white : Theme::red);
                g.fillEllipse (dot);
            }
        }
        Theme::Symbol symbol;
        juce::Colour tile;
        bool selected = false, badge = false, compact = false;
        juce::String tag;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        settings.updateLastCheck = updater.getLastCheck().toMilliseconds();
        settings.save();
        nav[updatesPage]->badge = updater.updateAvailable();
        nav[updatesPage]->repaint();
        if (start.isVisible()) start.refresh();
        if (options.isVisible()) options.refresh();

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

    static constexpr int barGap = 8, sidebarWidth = 220, compactWidth = 66, railWidth = 44, browserWidth = 250;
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
    static constexpr int startPage = 0, splashPage = 1, lookPage = 2, nanoPage = 3, settingsPage = 10;
    static constexpr int apcPage = 4, overlayPage = 5, korgPage = 6, novaPage = 7, kickPage = 8, updatesPage = 9;
    AppSettings& settings;
    Updater updater;
    bool installWhenReady = false;
    AppActions actions { settings };
    StartPage start;
    SplashPage splash;
    OverlayPage overlay;
    ThemePage look;
    NanoPage nano;
    MidiPorts::Manager midiPorts;                          // laufen, solange das FL Tool offen ist
    License::Manager licenses;
    NovaStage::Host nova;
    UpdatesPage updates;
    SettingsPage options;
    KickBuilderPage kick { licenses };
    KickHost kickHost { licenses, kick };
    KorgLabPage korgLab;
    std::vector<juce::Component*> pages;
    juce::OwnedArray<NavButton> nav; Motion::Glide navGlide;
    juce::TooltipWindow tips { this, 500 };
};
