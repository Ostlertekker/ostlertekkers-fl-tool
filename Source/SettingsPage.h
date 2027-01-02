#pragma once
#include "AppActions.h"
#include "CharmImage.h"
#include "NanoWidgets.h"
#include "Ui.h"
#include "WindowCharm.h"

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

// ================================================================ EINSTELLUNGEN
class SettingsPage : public Ui::Page
{
public:
    enum class Target { look, overlay, updates };
    enum Tab { general, appearance, flStudio, backup, system };

    SettingsPage (AppSettings& s, Updater& u, AppActions& a, std::function<void (Target)> open)
        : Ui::Page (de ("Einstellungen"), de ("Alles rund um das FL Tool selbst.")), settings (s), updater (u), actions (a)
    {
        tabs.onChange = [this] (int) { showTab (tabs.getSelected()); };
        addAndMakeVisible (tabs);

        // ---------- Allgemein
        auto& gen = section (general, "Allgemein");
        langBox.addItem (de ("Automatisch"), 1); langBox.addItem ("Deutsch", 2); langBox.addItem ("English", 3);
        langBox.setSelectedId (settings.language == "de" ? 2 : settings.language == "en" ? 3 : 1, juce::dontSendNotification);
        gen.add ("Sprache / Language", {}, &langBox, 240);
        langBox.onChange = [this] { changeLanguage(); };
        gen.add ("Beim Start automatisch aktualisieren", de ("NanoKonfig und FL-Design werden vor jedem FL-Start auf den neuesten Stand gebracht."), &autoUpdate, 44);
        autoUpdate.onClick = [this] { settings.keepScriptUpdated = settings.themeAutoInstall = autoUpdate.getToggleState(); settings.save(); };
        gen.add (de ("Fenster über FL halten"), de ("Dasselbe wie die Pinnadel oben links. Im Kick Builder ruht sie."), &pin, 44);
        pin.onClick = [this] { if (onPin) onPin (pin.getToggleState()); };
        charmBox.addItem (de ("Rechts"), 3); charmBox.addItem (de ("Links"), 2); charmBox.addItem (de ("Aus"), 1);
        charmBox.setSelectedId (settings.charmSide + 1, juce::dontSendNotification);
        gen.add (de ("Fenster-Anhänger"), de ("Hängt oben im Programm und schwingt mit, wenn du das Fenster verschiebst."), &charmBox, 240);
        charmBox.onChange = [this] { settings.charmSide = juce::jlimit (0, 2, charmBox.getSelectedId() - 1); settings.save(); };

        // ---------- Erscheinungsbild
        auto& ap = section (appearance, "FL Tool");
        toneBox.addItem (de ("Anthrazit"), 1); toneBox.addItem (de ("Tiefes Schwarz"), 2); toneBox.addItem ("Liquid Glass", 3); toneBox.setSelectedId (settings.glassTone ? 3 : settings.blackTone ? 2 : 1, juce::dontSendNotification);
        ap.add (de ("Hintergrund"), {}, &toneBox, 240);
        toneBox.onChange = [this] { settings.blackTone = toneBox.getSelectedId() == 2; settings.glassTone = toneBox.getSelectedId() == 3; settings.save(); if (onTone) onTone(); };
        ap.add (de ("Schmale Seitenleiste"), de ("Nur Symbole, mehr Platz für den Inhalt."), &compact, 44);
        compact.onClick = [this] { if (onCompact) onCompact (compact.getToggleState()); };

        auto& ch = section (appearance, de ("Fenster-Anhänger"));
        motifBox.addItem (de ("Becher (Original)"), 1); motifBox.addItem (de ("Eigenes Bild"), 2);
        motifBox.setSelectedId (settings.charmMotif + 1, juce::dontSendNotification);
        pickImage.setButtonText (de ("Bild wählen …"));
        motifButtons.addAndMakeVisible (motifBox); motifButtons.addAndMakeVisible (pickImage); motifButtons.setSize (300, 28);
        motifButtons.onResize = [this] { auto r = motifButtons.getLocalBounds(); motifBox.setBounds (r.removeFromLeft (r.getWidth() / 2 - 4)); r.removeFromLeft (8); pickImage.setBounds (r); };
        ch.add (de ("Anhänger-Motiv"), de ("Eigenes JPG oder PNG, hängt an derselben Kette."), &motifButtons, 300);
        motifBox.onChange = [this]
        {
            const int m = juce::jlimit (0, 1, motifBox.getSelectedId() - 1);
            if (m == 1 && ! juce::File (settings.charmImage).existsAsFile()) { chooseCharmImage(); return; }   // noch kein Bild: gleich auswaehlen
            settings.charmMotif = m; settings.save(); showCharmRows(); charmPreview.refresh();
        };
        pickImage.onClick = [this] { chooseCharmImage(); };
        charmBgRow = ch.add (de ("Bildhintergrund entfernen"), de ("An: Nur das Motiv hängt an der Kette. Aus: Das ganze Bild mit Hintergrund."), &charmBg, 44);
        charmBg.setToggleState (settings.charmRemoveBg, juce::dontSendNotification);
        charmBg.onClick = [this]
        {
            settings.charmRemoveBg = charmBg.getToggleState(); settings.save();
            if (CharmImage::originalFile().existsAsFile()) useCharmImage (CharmImage::originalFile());
            else chooseCharmImage();                                        // Bild aus einer aelteren Version: Original fehlt
        };
        ch.addCustom (&charmPreview, 128);

        auto& inFl = section (appearance, "In FL Studio");
        openLook.setButtonText (de ("Öffnen")); openLook.onClick = [open] { open (Target::look); };
        lookRow = inFl.add ("FL-Design", {}, &openLook, 140);
        openOverlay.setButtonText (de ("Öffnen")); openOverlay.onClick = [open] { open (Target::overlay); };
        inFl.add (de ("Effekte und Transparenz über FL"), de ("★-Effekt, Deckkraft und Retro-Filter stehen unter „Über FL“."), &openOverlay, 140);

        // ---------- FL Studio
        auto& fl = section (flStudio, "Installation");
        flButton.onClick = [this] { actions.chooseFL(); }; flRow = fl.add ("FL Studio", {}, &flButton, 150);
        userButton.setButtonText (de ("Ordner öffnen")); userButton.onClick = [] { FLMidiSetup::flUserDataFolder().getChildFile ("FL Studio").revealToUser(); };
        fl.add (de ("Benutzerordner von FL"), FLMidiSetup::flUserDataFolder().getChildFile ("FL Studio").getFullPathName(), &userButton, 150);
        auto& in = section (flStudio, "Integration");
        nanoButton.onClick = [this] { actions.installNano(); }; nanoRow = in.add ("NanoKonfig", {}, &nanoButton, 150);
        themeButton.onClick = [this] { actions.installTheme(); }; themeRow = in.add ("FL-Design", {}, &themeButton, 150);

        // ---------- Setup & Backup
        auto& bk = section (backup, "Setup als Datei", de ("Theme, Startbildschirm, Effekte und nano-Belegung in einer .otfl-Datei – z. B. für den BWK-Discord."));
        exportBtn.setButtonText (de ("Exportieren …")); exportBtn.onClick = [this] { actions.exportSetup(); };
        importBtn.setButtonText (de ("Importieren …")); importBtn.onClick = [this] { actions.importSetup(); };
        bk.add ("Setup exportieren", de ("Speichert deinen jetzigen Stand."), &exportBtn, 150);
        bk.add ("Setup importieren", de ("Übernimmt eine Datei und ersetzt damit deine jetzigen Einstellungen."), &importBtn, 150);
        auto& cf = section (backup, "Konfiguration");
        configBtn.setButtonText (de ("Ordner öffnen")); configBtn.onClick = [this] { settings.file->saveIfNeeded(); settings.file->getFile().revealToUser(); };
        cf.add (de ("Einstellungen und Sicherungen"), settings.file->getFile().getParentDirectory().getFullPathName(), &configBtn, 150);

        // ---------- Systeminformationen
        auto& sy = section (system, de ("Dieses Gerät"));
        for (auto* l : { &version, &os }) { Ui::caption (*l, 13.0f, Theme::chrome); l->setJustificationType (juce::Justification::centredRight); }
        sy.add ("Version", {}, &version, 320); sy.add ("System", {}, &os, 320);
        auto& up = section (system, "Updates");
        updBtn.setButtonText (de ("Öffnen")); updBtn.onClick = [open] { open (Target::updates); }; updRow = up.add ("Updates", {}, &updBtn, 150);
        auto& ab = section (system, de ("Über FL Tool"));
        discordBtn.setButtonText (de ("Öffnen")); discordBtn.onClick = [] { juce::URL ("https://discord.gg/CfkVCVs7S5").launchInDefaultBrowser(); };
        ab.add ("OstlerTekkers FL Tool", de ("© OSTLERTEKKER. Hilfe, neue Setups und Ankündigungen gibt es im BWK Discord."), &discordBtn, 150);
        showTab (general);
    }

    std::function<void (bool)> onPin, onCompact; std::function<void()> onTone;

    void refresh()
    {
        autoUpdate.setToggleState (settings.keepScriptUpdated && settings.themeAutoInstall, juce::dontSendNotification);
        pin.setToggleState (settings.pinned, juce::dontSendNotification); compact.setToggleState (settings.compactSidebar, juce::dontSendNotification);
        auto show = [] (Ui::Row* row, juce::TextButton& b, const AppActions::Status& s)
        {
            row->setDescription (s.missing || s.detail.isEmpty() ? s.text : s.text.trimCharactersAtEnd (".") + de ("  ·  ") + s.detail); row->descLabel.setColour (juce::Label::textColourId, s.ok ? Theme::dim : Theme::warn); b.setButtonText (s.action);
        };
        show (flRow, flButton, actions.fl()); show (nanoRow, nanoButton, actions.nano()); show (themeRow, themeButton, actions.theme());
        lookRow->setDescription (de ("Gewählt: ") + settings.theme.name);
        version.setText (UpdateConfig::installedVersion(), juce::dontSendNotification); os.setText (juce::SystemStats::getOperatingSystemName(), juce::dontSendNotification);
        updRow->setDescription (updater.getState() == Updater::State::idle ? de ("Noch nicht geprüft") : updater.getMessage());
        showCharmRows(); charmPreview.visibilityChanged();                  // Bewegung laeuft nur, solange der Reiter offen ist
    }
    void showTab (int t)
    {
        tabs.setSelected (t, false);
        for (auto& [card, tab] : cards) card->setVisible (tab == t);
        viewport.setViewPosition (0, 0); refresh();
    }
    int numTabs() const { return tabs.getNumItems(); }
    void resized() override { tabs.setBounds (36, 88, juce::jmin (640, getWidth() - 58), 32); Ui::Page::resized(); }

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
        settings.charmImage = stored.getFullPathName(); settings.charmMotif = 1; settings.save();
        motifBox.setSelectedId (2, juce::dontSendNotification); showCharmRows(); charmPreview.refresh();
        return true;
    }
    CharmPreview& getCharmPreview() { return charmPreview; }
    juce::ToggleButton& getCharmBackgroundSwitch() { return charmBg; }

private:
    Ui::Card& section (int tab, const juce::String& title, const juce::String& hint = {}) { auto& c = form.section (title, hint); cards[&c] = tab; return c; }
    void showCharmRows() { if (charmBgRow != nullptr) charmBgRow->setVisible (settings.charmMotif == 1); relayout(); }

    juce::Rectangle<int> contentArea() const override
    {
        auto r = getLocalBounds().withTrimmedTop (134).withTrimmedLeft (36).withTrimmedRight (22).withTrimmedBottom (30);
        return r.withWidth (juce::jmin (r.getWidth(), 820));
    }
    void changeLanguage()
    {
        const char* codes[] = { "auto", "de", "en" };
        settings.language = codes[juce::jlimit (0, 2, langBox.getSelectedId() - 1)]; settings.save();
        const bool en = settings.wantsEnglish();
        auto* w = new juce::AlertWindow (en ? "Language" : "Sprache", en ? juce::String ("Applies after restarting the FL Tool.") : juce::String::fromUTF8 ("Wird nach einem Neustart des FL Tools übernommen."), juce::MessageBoxIconType::NoIcon, this);
        w->addButton (en ? "Restart now" : juce::String::fromUTF8 ("Jetzt neu starten"), 1); w->addButton (en ? juce::String ("Later") : juce::String::fromUTF8 ("Später"), 0);
        Motion::MenuGrow::pop (*w); w->enterModalState (true, juce::ModalCallbackFunction::create ([] (int r) { if (r == 1) AppActions::restartApp(); }), true);
    }
    void chooseCharmImage()
    {
        charmChooser = std::make_unique<juce::FileChooser> (de ("Bild für den Anhänger"), juce::File::getSpecialLocation (juce::File::userPicturesDirectory), "*.png;*.jpg;*.jpeg");
        juce::Component::SafePointer<SettingsPage> safe (this);
        charmChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
        {
            if (safe == nullptr) return;
            auto f = fc.getResult();
            if (f != juce::File()) { safe->useCharmImage (f); return; }
            safe->motifBox.setSelectedId (safe->settings.charmMotif + 1, juce::dontSendNotification);
            if (! CharmImage::originalFile().existsAsFile())                // ohne Original bleibt es beim freigestellten Bild
            {
                safe->settings.charmRemoveBg = true; safe->settings.save(); safe->charmBg.setToggleState (true, juce::dontSendNotification);
            }
        });
    }

    AppSettings& settings; Updater& updater; AppActions& actions;
    NanoUi::SegmentBar tabs { { "Allgemein", "Erscheinungsbild", "FL Studio", "Setup & Backup", "System" } };
    std::map<Ui::Card*, int> cards;
    juce::ComboBox langBox, charmBox, motifBox, toneBox;
    juce::ToggleButton autoUpdate, pin, compact, charmBg;
    juce::TextButton pickImage, openLook, openOverlay, flButton, userButton, nanoButton, themeButton, exportBtn, importBtn, configBtn, updBtn, discordBtn;
    juce::Label version, os;
    Ui::Row *charmBgRow = nullptr, *lookRow = nullptr, *flRow = nullptr, *nanoRow = nullptr, *themeRow = nullptr, *updRow = nullptr;
    NanoUi::Holder motifButtons;
    CharmPreview charmPreview { settings };
    std::unique_ptr<juce::FileChooser> charmChooser;
};
