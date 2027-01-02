#pragma once
#include <JuceHeader.h>
#include "AppSettings.h"
#include "Theme.h"
#include "Text.h"
#include "Ui.h"
#include "NanoDevice.h"
#include "NanoLive.h"
#include "NanoPresets.h"
#include "NanoWidgets.h"
#include "NanoSeqGrid.h"
#include "NanoMidi.h"
#include "NanoSamplesView.h"
#include "NanoOwn.h"

// nanoKONTROL2: Taste am Geraet anklicken, rechts daneben einstellen. Alles andere sind wenige,
// klar benannte Optionen. Feinheiten liegen unter "Erweitert".
class NanoPage : public Ui::Page, private juce::ListBoxModel
{
public:
    explicit NanoPage (AppSettings& s)
        : Ui::Page ("nanoKONTROL2", de ("Anstecken, FL starten, fertig. Änderungen gelten sofort, auch wenn FL offen ist.")),
          settings (s), device (s.nano)
    {
        addAndMakeVisible (device);
        device.onSelect = [this] (int) { if (currentTab() != tabKeys) showTab (tabKeys); refreshButton(); };

        // --- echtes Geraet
        buildOverview();                       // Start ganz oben
        buildDiagnose();
        liveTitle.setText (de ("Live auf der nano"), juce::dontSendNotification); liveTitle.setFont (juce::FontOptions (13.5f)); liveTitle.setColour (juce::Label::textColourId, Theme::chrome);
        Ui::caption (liveInfo, 11.5f);
        for (auto* l : { &liveTitle, &liveInfo }) { l->setJustificationType (juce::Justification::centredRight); l->setInterceptsMouseClicks (false, false); l->setBorderSize ({}); addAndMakeVisible (*l); }
        addAndMakeVisible (liveSwitch); liveSwitch.setTooltip (de ("Zeigt auf der echten nano, was du hier auswählst oder malst"));
        liveSwitch.onClick = [this] { settings.nanoLive = liveSwitch.getToggleState(); settings.save(); updateLive(); };
        live.getLevels = [this] () -> const float*
        {
            // LED-Test (Diagnose): 4 Sekunden Lauflicht ueber alle 30 LEDs, dann wieder die normale Vorschau
            double now = juce::Time::getMillisecondCounterHiRes();
            if (now < ledTestUntil)
            {
                int step = (int) ((now - ledTestStart) / 90.0);
                for (int i = 0; i < 30; ++i) ledTest[i] = (step < 30 ? i <= step : ((step / 3) % 2 == 0)) ? 1.0f : 0.0f;
                return ledTest;
            }
            return device.hardwareLevels();
        };
        live.onStatusChange = [this] { showLiveState(); previewOwn(); };

        // --- Taste
        auto& key = form.section ("Taste", de ("Tippe oben auf eine Taste, um sie einzustellen."));
        keyCard = &key;
        fnRow = key.add (de ("Was soll die Taste machen?"), {}, &fnBox, 280);
        numRow = key.add ("Nummer", {}, &fnNumber, 200);
        modeRow = key.add ("Licht", de ("Wann die LED der Taste leuchtet."), &mode, 280);
        divRow = key.add ("Takt", {}, &division, 280);
        applyRow = key.add (de ("Auch verwenden für"), {}, &applyHolder, 280);
        applyRow_ = applyRow;
        rowBtn.setButtonText ("Ganze Reihe");
        allBtn.setButtonText ("Alle Tasten");
        applyHolder.addAndMakeVisible (rowBtn);
        applyHolder.addAndMakeVisible (allBtn);
        applyHolder.setSize (280, 30);
        applyHolder.onResize = [this]
        {
            auto r = applyHolder.getLocalBounds();
            rowBtn.setBounds (r.removeFromLeft (r.getWidth() / 2 - 4));
            r.removeFromLeft (8);
            allBtn.setBounds (r);
        };

        // Reihenfolge im Reiter "Tasten": Taste, Samples, Pattern
        sampleKeyRow = key.add ("Sample", {}, &sampleKeyBtn, 280);
        sampleKeyBtn.onClick = [this] { chooseSample (Nano::Samples::ledIds()[device.getSelected()], sampleKeyBtn.getScreenBounds()); };
        buildSamples();

        // --- Pattern-Modus
        auto& pat = form.section ("Pattern");
        pat.add (de ("Pattern + / – mit TRACK"), de ("Zum Live-Spielen: TRACK ◀ = vorheriges, TRACK ▶ = nächstes Pattern. Leere Patterns werden übersprungen."),
                 &patternMode, 44);
        patternMode.onClick = [this] { settings.nano.patternMode = patternMode.getToggleState(); saveAll(); refreshButton(); };
        auto& sync = form.section ("Beat-Sync", de ("LEDs blinken mit den Instrumenten, sobald FL spielt"));
        autoChannelsRow = sync.add (de ("Kanäle automatisch"), de ("Tasten ohne „Link to controller“ blinken mit dem Kanal derselben Nummer im Channel Rack (Spalte 1 = Kanal 1) – Kick, Snare, Hats einzeln im Takt."), &autoChannels, 44);
        autoChannels.onClick = [this] { settings.nano.autoChannels = autoChannels.getToggleState(); saveAll(); };

        // --- Lichtshow
        auto& show = form.section ("Lichtshow");
        loadOwn(); fillChase();
        chaseHolder.addAndMakeVisible (chase); chaseHolder.addAndMakeVisible (chasePrev); chaseHolder.addAndMakeVisible (chaseNext);
        chasePrev.setButtonText (juce::String::fromUTF8 ("‹")); chaseNext.setButtonText (juce::String::fromUTF8 ("›"));
        chasePrev.onClick = [this] { stepChase (-1); }; chaseNext.onClick = [this] { stepChase (1); };
        chaseHolder.setSize (360, 30);
        chaseHolder.onResize = [this] { auto r = chaseHolder.getLocalBounds(); chasePrev.setBounds (r.removeFromLeft (34)); chaseNext.setBounds (r.removeFromRight (34)); chase.setBounds (r.reduced (6, 0)); };
        chaseRow = show.add ("Effekt", {}, &chaseHolder, 360);
        fxSpeed.setSliderStyle (juce::Slider::LinearHorizontal); fxSpeed.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20); fxSpeed.setRange (0.25, 4.0, 0.05); fxSpeed.setSkewFactorFromMidPoint (1.0);
        fxSpeed.setNumDecimalPlacesToDisplay (2); fxSpeed.setTextValueSuffix (juce::String::fromUTF8 (" ×")); fxSpeed.setDoubleClickReturnValue (true, 1.0); fxSpeed.onValueChange = [this] { store(); };
        fxSpeedRow = show.add ("Tempo", {}, &fxSpeed, 280);
        kickBox.onChange = [this] { if (loading) return; settings.nano.kickName = kickBox.getSelectedId() > 1 ? kickBox.getText() : juce::String(); saveAll(); };
        kickRow = show.add ("Kick", de ("Sind alle stumm, stirbt das Licht. Kommt eine zurück, knallt der Drop."), &kickBox, 280);
        fxSwap.onClick = [this] { store(); };
        fxSwapRow = show.add (de ("Geräte andersherum"), de ("Wandert das Licht falsch von einer nano zur anderen? Dann einschalten."), &fxSwap, 44);
        textRow = show.add ("Laufschrift", "Buchstaben, Zahlen, Leerzeichen . - ! ?", &text, 280);
        ownShowRow = show.add (de ("Anderer Effekt auf einem Gerät"), {}, &ownShowHolder, 300);
        buildOwnShow();
        show.add (de ("Lichtshow läuft immer"), de ("Auch beim Spielen. Klingt ein Sample, leuchtet seine Taste darüber."), &sampleShow, 44);
        sampleShow.onClick = [this] { settings.nano.sampleShow = sampleShow.getToggleState(); saveAll(); };
        show.add ("Licht beim FL-Start", {}, &intro, 44);
        introModeRow = show.add ("Art beim Start", {}, &introMode, 280);
        introSecRow = show.add ("Dauer beim Start", {}, &introSec, 280);
        introTextRow = show.add ("Intro-Text", {}, &introText, 280);
        introPreviewRow = show.add ("Vorschau Start", de ("Zeigt den Effekt oben am Gerät."), &introPreview, 140);
        show.add (de ("Licht beim Schließen von FL"), {}, &outro, 44);
        outroModeRow = show.add (de ("Art beim Schließen"), {}, &outroMode, 280);
        outroSecRow = show.add (de ("Dauer beim Schließen"), de ("So lange wartet FL beim Beenden, bis das Licht aus ist."), &outroSec, 280);
        outroPreview.setButtonText ("Ansehen");
        outroPreviewRow = show.add (de ("Vorschau Schließen"), de ("Zeigt den Effekt oben am Gerät."), &outroPreview, 140);
        introPreview.setButtonText ("Ansehen");
        introMode.addItemList ({ de ("Von der Mitte nach außen an"), "Welle von links nach rechts", de ("Einzeln zufällig an"), "Laufschrift (Intro-Text)" }, 1);
        outroMode.addItemList ({ de ("Von außen zur Mitte aus"), "Welle von links nach rechts", de ("Einzeln zufällig aus"), "Alter Fernseher" }, 1);
        for (auto* sl : { &introSec, &outroSec })
        {
            sl->setSliderStyle (juce::Slider::LinearHorizontal);
            sl->setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);
            sl->setRange (1.0, 30.0, 0.5);
            sl->setTextValueSuffix (" s");
        }
        introMode.onChange = [this] { store(); device.showIntro(); previewOnDevice ("INTRO"); };
        outroMode.onChange = [this] { store(); device.showOutro(); previewOnDevice ("OUTRO"); };
        introSec.onValueChange = [this] { store(); };
        outroSec.onValueChange = [this] { store(); };
        introSec.onDragEnd = [this] { device.showIntro(); previewOnDevice ("INTRO"); };
        outroSec.onDragEnd = [this] { device.showOutro(); previewOnDevice ("OUTRO"); };
        introPreview.onClick = [this] { device.showIntro(); previewOnDevice ("INTRO"); };

        // --- Erweitert
        auto& adv = form.section ("Einstellungen");
        const char* toggleNames[] = { "Lauflicht auch bei Stop", "Lauflicht auch beim Spielen", "Aktive Tasten leuchten bei Stop",
                                      "Gleichmäßige Bewegung", "nano beim FL-Start automatisch einstellen" };
        for (auto* n : toggleNames)
            advancedRows.add (adv.add (de (n), {}, toggles.add (new juce::ToggleButton()), 44));
        struct Spec { const char* name; const char* desc; double lo, hi, step; };
        Spec specs[] = { { "LEDs kommen zu spät?", "Regler erhöhen, bis Licht und Ton zusammenpassen (Millisekunden).", 0, 200, 1 },
                         { "Fade-Länge", "Schläge für einmal auf und ab", 1, 64, 1 },
                         { "Gaming-Effekt", "Schläge pro Effekt", 1, 64, 1 },
                         { "Auge", "Sekunden", 2, 60, 1 },
                         { "Lauflicht-Tempo", "Schläge pro Spalte", 0.1, 4, 0.05 } };
        for (auto& sp : specs)
        {
            auto* sl = sliders.add (new juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight));
            sl->setRange (sp.lo, sp.hi, sp.step);
            sl->setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
            sl->onValueChange = [this] { store(); };
            advancedRows.add (adv.add (de (sp.name), de (sp.desc), sl, 260));
        }
        reset.setButtonText (de ("Zurücksetzen"));
        advancedRows.add (adv.add ("Alles auf Standard", {}, &reset, 140));

        Ui::caption (status, 12.5f);
        form.addFooter (&status, 24); floatMessages (status);

        // --- Verhalten
        const char* divs[] = { "Ganze Note (1/1)", "Halbe Note (1/2)", "Viertel (1/4)", "Achtel (1/8)", "Sechzehntel (1/16)", "Jede zweite Viertel" };
        for (int i = 0; i < 6; ++i) division.addItem (divs[i], i + 1);
        mode.onChange = division.onChange = [this] { storeButton(); };
        // Funktionen in einfachen Gruppen (IDs bleiben = Position in fnItems + 1)
        struct Group { const char* title; std::initializer_list<const char*> codes; };
        const Group groups[] = { { "Standard",             { "LINK" } },
                                 { "Abspielen",            { "PLAY", "STOP", "REC", "TOSTART", "LOOPMODE", "METRO" } },
                                 { "Kanal (Channel Rack)", { "CHMUTE", "CHSOLO" } },
                                 { "Mixer",                { "MXMUTE", "MXSOLO" } },
                                 { "Pattern",              { "PAT+", "PAT-" } },
                                 { "Sonstiges",            { "UNDO", "NONE" } } };
        for (auto& gr : groups)
        {
            fnBox.addSectionHeading (Lang::tr (gr.title));
            for (auto* code : gr.codes)
                for (int k = 0; k < (int) std::size (fnItems); ++k)
                    if (juce::String (fnItems[k].code) == code) fnBox.addItem (de (fnItems[k].label), k + 1);
        }
        device.functionText = [this] (int i) { return functionText (i); };

        fnBox.onChange = [this]
        {
            if (loading) return;
            auto& f = fnItems[juce::jlimit (0, (int) std::size (fnItems) - 1, fnBox.getSelectedId() - 1)];
            int i = device.getSelected();
            int def = f.numbered == 1 ? (i < 24 ? i % 8 + 1 : 1) : (i < 24 ? i % 8 + 1 : 1);   // S/M/R: Spalte = Kanal
            *settings.nano.function (i) = f.numbered ? juce::String (f.code) + ":" + juce::String (def) : juce::String (f.code);
            saveAll();
            refreshButton();
        };
        fnNumber.onChange = [this]
        {
            if (loading) return;
            auto& v = *settings.nano.function (device.getSelected());
            v = v.upToFirstOccurrenceOf (":", false, false) + ":" + juce::String (fnNumber.getValue());
            saveAll();
        };
        rowBtn.onClick = [this] { applyTo (true); };
        allBtn.onClick = [this] { applyTo (false); };

        chase.onChange = [this]
        {
            int connected = 0; for (auto& d : juce::MidiOutput::getAvailableDevices()) connected += FLMidiSetup::isNano (d.name) ? 1 : 0;
            if (! loading && Nano::dropHidingShows (Nano::Samples::store().shows, samplePortList, connected)) refreshOwnShow();
            store(); device.showChase();
        };
        for (auto* e : { &text, &introText })
        {
            e->setInputRestrictions (40);
            e->onFocusLost = [e] { e->setText (Nano::cleanText (e->getText()), false); };
        }
        text.onTextChange = [this] { store(); device.showText(); };
        introText.onTextChange = [this] { store(); device.showIntro(); };
        intro.onClick = [this] { store(); device.showIntro(); };
        outro.onClick = [this] { store(); if (outro.getToggleState()) device.showOutro(); };
        outroPreview.onClick = [this] { device.showOutro(); previewOnDevice ("OUTRO"); };
        for (auto* t : toggles) t->onClick = [this] { store(); };
        showAll.onClick = [this] { refresh(); };
        reset.onClick = [this]
        {
            juce::Component::SafePointer<NanoPage> safe (this);
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, de ("Alles auf Standard"), de ("Tasten, Samples und Licht der nano zurücksetzen? Deine FL-Projekte bleiben unverändert."),
                de ("Zurücksetzen"), de ("Abbrechen"), nullptr, juce::ModalCallbackFunction::create ([safe] (int ok) { if (ok != 0 && safe != nullptr) safe->resetAll(); }));
        };

        buildOwn();
        buildSequencer();
        buildPresets();
        buildAudio();
        buildMidi();
        // Bereiche den Reitern zuordnen
        cardTab[&key] = tabKeys; cardTab[&pat] = tabKeys; cardTab[&sync] = tabNone;
        cardTab[&show] = tabShow; cardTab[&adv] = tabMidi;
        addAndMakeVisible (tabs);
        tabs.onChange = [this] (int i) { showTab (menuTabs[i]); };

        refresh();
        showTab (tabOverview);
    }

    ~NanoPage() override { live.onStatusChange = nullptr; /* meldet sich sonst beim Abbau noch bei schon geloeschten Feldern */ if (ownPreview) previewOnDevice ("END"); }

    void resetAll()
    {
        settings.nano = Nano::Settings(); Nano::Samples::store() = {};
        settings.save(); writeCfg(); refresh(); refreshSamples (true);
    }

    // ================================================================== Reiter
    // Im Menue stehen fuenf Reiter: Start, Tasten, Licht, Eigene Effekte (tabStudio), Hilfe. Sequencer, Presets, Audio, Profile und
    // MIDI-Monitor sind (auf Wunsch, 2.0.73) nicht mehr erreichbar - was damit schon eingestellt wurde, laeuft in FL weiter.
    enum { tabOverview, tabKeys, tabShow, tabStudio, tabSeq, tabPresets, tabAudio, tabMidi, tabMidiOld, tabNone = 99, tabSamples = tabKeys };
    static constexpr int menuTabs[] = { tabOverview, tabKeys, tabShow, tabStudio, tabMidi };
    void showTab (int t)
    {
        shownTab = t;
        for (int i = 0; i < (int) std::size (menuTabs); ++i) if (menuTabs[i] == t) tabs.setSelected (i, false);
        for (auto& [card, tab] : cardTab) card->setVisible (tab == t);
        if (t != tabSeq && seqState != SeqState::stopped) seqStop();
        if (t == tabKeys) device.select (device.getSelected());
        else if (t == tabStudio) updateStudioDevice();
        else if (t == tabSeq) updateSeqDevice();
        else if (t == tabAudio) updateAudioDevice();
        else device.showChase();
        if (t == tabOverview) refreshOverview();
        if (t == tabPresets) refreshPresetList();
        if (t == tabStudio) refreshStudio(); previewOwn();
        if (t == tabSeq) refreshSeq();
        if (t == tabAudio) refreshAudio();
        if (t == tabMidi) refreshMidi();
        if (t == tabSamples || t == tabShow) refreshSamples (true);
        updateSampleTimer();
        relayout();
    }
    int currentTab() const { return shownTab; }

    // ================================================================== Samples (je nano)
    void buildSamples()
    {
        auto& c = form.section ("Samples", de ("Deine Verknüpfungen aus FL erscheinen von selbst. Zum Ändern auf eine Taste klicken."));
        cardTab[&c] = tabSamples;
        sampleDeviceRow = c.add (de ("Gerät"), {}, &sampleDevice, 300);
        sampleDevice.onChange = [this] (int) { refreshSamples (true); };
        for (auto* b : { &rescanBtn, &identBtn }) sampleButtons.addAndMakeVisible (*b);
        rescanBtn.setButtonText ("Neu erkennen"); identBtn.setButtonText (de ("Gerät zeigen"));
        identBtn.setTooltip (de ("Diese nano blinkt kurz"));
        sampleButtons.setSize (300, 30);
        sampleButtons.onResize = [this] { NanoUi::spread (sampleButtons.getLocalBounds(), { &rescanBtn, &identBtn }); };
        sampleInfoRow = c.add ("Erkennung", {}, &sampleButtons, 300);
        rescanBtn.onClick = [this] { ++rescanCount; Nano::writeBridge (rescanCount, samplePort(), identCount); rescanAt = juce::Time::getMillisecondCounterHiRes(); refreshSamples (true); };
        identBtn.onClick = [this] { ++identCount; Nano::writeBridge (rescanCount, samplePort(), identCount); };
        c.addCustom (&samplesView, NanoSamplesView::preferredHeight);
        samplesView.onCell = [this] (const juce::String& id, juce::Rectangle<int> area) { device.select (Nano::Samples::ledIds().indexOf (id)); refreshButton(); chooseSample (id, area); };

    }
    void buildOwnShow()
    {
        ownShowHolder.addAndMakeVisible (ownShowDevice); ownShowHolder.addAndMakeVisible (ownShow);
        ownShowHolder.setSize (300, 30);
        ownShowHolder.onResize = [this] { auto r = ownShowHolder.getLocalBounds(); ownShowDevice.setBounds (r.removeFromLeft (96)); r.removeFromLeft (8); ownShow.setBounds (r); };
        ownShowDevice.onChange = [this] { refreshOwnShow(); };
        for (auto& s : showItems()) ownShow.addItem (de (s.second), ownShow.getNumItems() + 1);
        ownShow.onChange = [this]
        {
            auto code = showItems()[(size_t) juce::jmax (0, ownShow.getSelectedItemIndex())].first;
            auto& shows = Nano::Samples::store().shows;
            if (*code == 0) shows.erase (ownShowPort()); else shows[ownShowPort()] = juce::String (code);
            saveAll();
        };
    }
    static const std::vector<std::pair<const char*, const char*>>& showItems()
    {
        static const std::vector<std::pair<const char*, const char*>> v { { "", "Wie oben" }, { "GAMING", "Gaming (Regen, Snake, Auge …)" }, { "TEXT", "Laufschrift" },
            { "LICHT", "Lichtsäule" }, { "STUDIO", "Eigener Effekt" }, { "OFF", "Aus" } };
        static const auto all = [] { auto a = v; std::vector<std::pair<const char*, const char*>> fx { { "MIX", "Mega-Mix (alle neuen)" }, { "MIXWIDE", "Mix über den Rand hinaus" } }; for (auto& i : Nano::Fx::all()) fx.push_back ({ i.code, i.label }); a.insert (a.end() - 1, fx.begin(), fx.end()); return a; }();
        return all;
    }
    int ownShowPort() const { return samplePortList.empty() ? 1 : samplePortList[(size_t) juce::jlimit (0, (int) samplePortList.size() - 1, ownShowDevice.getSelectedItemIndex())]; }
    void refreshOwnShow()
    {
        auto& shows = Nano::Samples::store().shows;
        int sel = 0;
        if (auto i = shows.find (ownShowPort()); i != shows.end()) for (size_t k = 0; k < showItems().size(); ++k) if (i->second == showItems()[k].first) sel = (int) k;
        ownShow.setSelectedItemIndex (sel, juce::dontSendNotification);
    }
    // Auswahl kurz halten: fruehere Effekte (Lichtstudio, Sequencer, Audio) nur zeigen, wenn sie noch eingestellt sind
    void fillChase()
    {
        auto c = settings.nano.chase.toUpperCase();
        chase.clear (juce::dontSendNotification);
        if (! own.empty()) { chase.addSectionHeading (de ("Eigene Effekte")); for (size_t i = 0; i < own.size(); ++i) chase.addItem (own[i].name, idOwn + (int) i); }
        chase.addSectionHeading (de ("Abwechselnd"));
        chase.addItem (de ("Gaming (Regen, Snake, Auge …)"), 1); chase.addItem (Nano::Fx::label ("MIX"), idMix); chase.addItem (Nano::Fx::label ("MIXWIDE"), idMixWide);
        chase.addSectionHeading (de ("Klassiker"));
        chase.addItem (de ("Laufschrift"), 2); chase.addItem (de ("Lichtsäule"), 3);
        if (c == "SEQ") chase.addItem (de ("Mein Sequencer-Muster"), 6);
        if (c == "AUDIO") chase.addItem ("Audio-reaktiv", 7);
        chase.addItem (de ("Aus"), 5);
        for (bool wide : { true, false })
        {
            chase.addSectionHeading (wide ? de ("Über den Rand hinaus") : de ("Auf dem Gerät"));
            for (size_t i = 0; i < Nano::Fx::all().size(); ++i) if (auto& f = Nano::Fx::all()[i]; f.wide == wide) chase.addItem (de (f.label), idFx + (int) i);
        }
    }
    Nano::Settings& nanoSettings() { return settings.nano; }
    NanoDevice& deviceForTests() { return device; }
    static constexpr int idMix = 90, idMixWide = 91, idFx = 100, idOwn = 1000;
    int chaseIdNow() const { return settings.nano.chase.equalsIgnoreCase ("STUDIO") ? idOwn + juce::jmax (0, ownIndex) : chaseId (settings.nano.chase); }
    void fillChaseKeep() { const bool was = loading; loading = true; fillChase(); chase.setSelectedId (chaseIdNow(), juce::dontSendNotification); loading = was; updateFxRows(); }
    // Pfeile neben der Auswahl: einfach durchblaettern
    void stepChase (int by)
    {
        const int n = chase.getNumItems(); if (n == 0) return;
        chase.setSelectedItemIndex (((chase.getSelectedItemIndex() + by) % n + n) % n, juce::sendNotificationSync);
    }
    static int chaseId (const juce::String& code)
    {
        const auto c = code.toUpperCase(); if (c == "MIX") return idMix; if (c == "MIXWIDE") return idMixWide;
        for (size_t i = 0; i < Nano::Fx::all().size(); ++i) if (c == Nano::Fx::all()[i].code) return idFx + (int) i;
        return c == "GAMING" ? 1 : (c == "TEXT" || c == "BWK") ? 2 : c == "LICHT" ? 3 : c == "STUDIO" ? 4 : c == "SEQ" ? 6 : c == "AUDIO" ? 7 : 5;
    }
    static juce::String chaseCode (int id)
    {
        if (id >= idOwn) return "STUDIO"; if (id == idMix) return "MIX"; if (id == idMixWide) return "MIXWIDE";
        if (id >= idFx && id < idFx + (int) Nano::Fx::all().size()) return Nano::Fx::all()[(size_t) (id - idFx)].code;
        const char* codes[] = { "GAMING", "TEXT", "LICHT", "STUDIO", "", "SEQ", "AUDIO" }; return codes[juce::jlimit (0, 6, id - 1)];
    }
    // Abriss: welcher Kanal ist die Kick? Namen aus dem offenen Projekt, dazu der gespeicherte
    void fillKicks()
    {
        juce::StringArray names; for (auto& c : samplesView.report.channels) if (c.name.isNotEmpty()) names.addIfNotAlreadyThere (c.name);
        const auto& now = settings.nano.kickName; if (now.isNotEmpty()) names.addIfNotAlreadyThere (now);
        if (names == kickNames && kickBox.getNumItems() > 0 && kickBox.getSelectedId() == (now.isEmpty() ? 1 : names.indexOf (now) + 2)) return;
        kickNames = names; kickBox.clear (juce::dontSendNotification); kickBox.addItem (de ("Automatisch (alle Kicks an Tasten)"), 1);
        for (int i = 0; i < names.size(); ++i) kickBox.addItem (names[i], i + 2);
        kickBox.setSelectedId (now.isEmpty() ? 1 : names.indexOf (now) + 2, juce::dontSendNotification);
    }
    void updateFxRows()
    {
        const bool smash = settings.nano.chase.equalsIgnoreCase ("ABRISS"); kickRow->setVisible (smash); if (smash) fillKicks();
        const auto& c = settings.nano.chase; const bool fx = Nano::Fx::isCode (c); auto* i = Nano::Fx::find (c);
        const bool wide = Nano::Fx::isMix (c) || (i != nullptr && i->wide), several = samplePortList.size() > 1;
        fxSpeedRow->setVisible (fx && ! smash); fxSwapRow->setVisible (wide && several);
        oldScript = Nano::oldScriptRunning();
        chaseRow->setDescription (oldScript ? de ("FL läuft noch mit der alten Version. Starte FL einmal neu, dann zeigt die nano die neuen Effekte.") : smash ? de ("Jedes Sample schlägt an seiner Taste ein. Bei Pause läuft eine Vorführung.") : ! wide ? juce::String() : several ? de ("Wandert von einer nano zur anderen.") : de ("Größer als das Gerät: kommt von draußen und fliegt wieder raus."));
    }
    int samplePort() const { return samplePortList.empty() ? 1 : samplePortList[(size_t) juce::jlimit (0, (int) samplePortList.size() - 1, sampleDevice.getSelected())]; }

    void refreshSamples (bool all)
    {
        if (all)
        {
            auto ports = Nano::samplePorts();
            if (ports != samplePortList || sampleDevice.getNumItems() == 0)
            {
                samplePortList = ports;
                juce::StringArray names;
                for (size_t i = 0; i < ports.size(); ++i) names.add ("nano " + juce::String ((int) i + 1));
                if (names.isEmpty()) names.add ("nano 1");
                sampleDevice.setItems (names);
                ownShowDevice.clear (juce::dontSendNotification); ownShowDevice.addItemList (names, 1); ownShowDevice.setSelectedItemIndex (0, juce::dontSendNotification);
            }
        }
        const int port = samplePort();
        const auto file = Nano::bridgeFile (port, "links");
        const bool running = Nano::scriptState (port).running;
        samplesView.report = Nano::Samples::parseReport (file.loadFileAsString());
        samplesView.leds = running ? Nano::bridgeFile (port, "leds").loadFileAsString() : juce::String();
        samplesView.repaint();
        sampleDeviceRow->setDescription ("Port " + juce::String (port) + " in FL" + juce::String::fromUTF8 ("  ·  ") + (running ? de ("Skript läuft") : de ("nicht aktiv")));
        auto& r = samplesView.report;
        juce::String t;
        if (! r.valid) t = de ("Noch nichts erkannt. Starte FL Studio über das FL Tool und öffne dein Projekt.");
        else
        {
            if (r.project.isNotEmpty()) t << r.project << juce::String::fromUTF8 ("  ·  ");
            t << juce::String (r.count ("AF")) << de (" erkannt, ") << juce::String (r.count ("M")) << de (" von Hand, ") << juce::String (r.count ("NG0")) << " frei";
            if (int n = r.count ("XC"); n > 0) t << ", " << juce::String (n) << " zu klären";
            const bool justNow = juce::Time::getMillisecondCounterHiRes() - rescanAt < 4000.0;
            const auto when = file.getLastModificationTime();
            t << ". " << (running ? (justNow && juce::Time::getCurrentTime() - when < juce::RelativeTime::seconds (5) ? de ("Gerade neu erkannt.") : de ("Aktuell."))
                                  : de ("Stand von ") + when.formatted ("%d.%m. %H:%M") + ".");
        }
        sampleInfoRow->setDescription (t);
        rescanBtn.setEnabled (running); identBtn.setEnabled (running);
        if (oldScript != Nano::oldScriptRunning()) { updateFxRows(); relayout(); }
        updateSampleKey();
        const bool several = samplePortList.size() > 1;         // Geraeteauswahl nur, wenn es etwas auszuwaehlen gibt
        sampleDeviceRow->setVisible (several); ownShowRow->setVisible (several); identBtn.setVisible (several); updateFxRows();
        if (all) refreshOwnShow();
        if (all) relayout();
    }

    // Knopf "Sample" bei der gewaehlten Taste
    void updateSampleKey()
    {
        const int i = device.getSelected();
        sampleKeyRow->setVisible (i < 30);
        if (i >= 30) return;
        auto l = samplesView.report.link (Nano::Samples::ledIds()[i]);
        sampleKeyBtn.setButtonText (l.state == "N" ? de ("Auswählen …") : NanoSamplesView::nameText (l));
        sampleKeyRow->setDescription (NanoSamplesView::stateText (l) + (samplePortList.size() > 1 ? juce::String::fromUTF8 ("  ·  nano ") + juce::String (sampleDevice.getSelected() + 1) : juce::String()));
    }

    juce::PopupMenu sampleMenu (const juce::String& id) const
    {
        auto& r = samplesView.report;
        auto l = r.link (id);
        juce::PopupMenu m;
        m.addSectionHeader (id + juce::String::fromUTF8 ("  ·  ") + NanoSamplesView::stateText (l));
        m.addItem (1, de ("Automatisch (Verknüpfung aus FL)"), r.valid, l.state == "A" || l.state == "G" || l.state == "N" || l.state == "F");
        m.addItem (2, "Kein Sample", r.valid, l.state == "0");
        if (l.state == "X" || l.state == "C") m.addItem (3, de ("Zuweisung löschen"));
        m.addSeparator();
        juce::PopupMenu part; int n = 0, from = 1; const int total = (int) r.channels.size();
        for (auto& c : r.channels)
        {
            auto& target = total > 30 ? part : m;
            target.addItem (100 + c.index, juce::String (c.index + 1) + "  " + c.name, true, l.state == "M" && l.number == c.index);
            if (total > 30 && (++n % 25 == 0 || n == total)) { m.addSubMenu (de ("Kanäle ") + juce::String (from) + juce::String::fromUTF8 (" – ") + juce::String (n), part); part.clear(); from = n + 1; }
        }
        if (total == 0) m.addItem (99, de ("Keine Kanäle gemeldet – FL Studio starten"), false);
        return m;
    }
    void chooseSample (const juce::String& id, juce::Rectangle<int> area)
    {
        juce::Component::SafePointer<NanoPage> safe (this);
        const int port = samplePort();
        sampleMenu (id).showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (area), [safe, id, port] (int result) { if (safe != nullptr && result > 0) safe->setSample (port, id, result); });
    }
    void setSample (int port, const juce::String& id, int result)
    {
        using namespace Nano::Samples;
        auto& data = Nano::Samples::store();       // (die Seite hat selbst eine Funktion store())
        adoptTwins (data, port, id, FLMidiSetup::nanosNow (Nano::scriptFolder().getFileName()).twins);
        auto& map = data.maps[port];
        if (result == 3) map.erase (id);
        else assign (map, id, result == 1 ? Choice::automatic : result == 2 ? Choice::none : Choice::channel, samplesView.report, result - 100);
        if (map.empty()) data.maps.erase (port);
        saveAll();
        ++rescanCount; Nano::writeBridge (rescanCount, port, identCount);           // Anzeige gleich nachziehen
    }
    NanoSamplesView& getSamplesView() { return samplesView; }

    void updateSampleTimer()
    {
        const bool on = isShowing() && currentTab() == tabSamples;
        if (on && ! sampleTimer.isTimerRunning()) { sampleTimer.tick = [this] { sampleTick(); }; sampleTimer.startTimer (120); }
        if (! on) sampleTimer.stopTimer();
    }
    void sampleTick()
    {
        const auto now = juce::Time::getMillisecondCounterHiRes();
        if (now - bridgeAt > 1500.0) { bridgeAt = now; Nano::writeBridge (rescanCount, samplePort(), identCount); refreshSamples (false); return; }
        if (rescanBtn.isEnabled())
            if (auto l = Nano::bridgeFile (samplePort(), "leds").loadFileAsString(); l.length() == 30 && l != samplesView.leds) { samplesView.leds = l; samplesView.repaint(); }
    }

    // ================================================================== Uebersicht
    void buildOverview()
    {
        auto& st = form.section ("Start", de ("Mehr musst du nicht einstellen. Das FL Tool richtet FL Studio selbst ein."));
        cardTab[&st] = tabOverview;
        scriptRow = st.add ("Skript in FL Studio", {}, &scriptBtn, 160);
        scriptBtn.onClick = [this] { Nano::install(); writeCfg(); refreshOverview(); };
        devicesRow = st.add ("Wie viele nanoKONTROL2 hast du?", {}, &devicesBar, 400);
        devicesBar.setSelected (settings.nanoDevices, false);
        devicesBar.onChange = [this] (int n)
        {
            settings.nanoDevices = FLMidiSetup::wantedDevices() = n;
            settings.save();
            FLMidiSetup::applyNow (Nano::scriptFolder().getFileName());      // nur wenn FL nicht laeuft, sonst sobald FL zu ist
            writeCfg();
            refreshOverview();
        };
        // Zusammenfassungen der frueheren Reiter: gibt es nur noch intern
        auto& old = form.section ("Zusammenfassung");
        cardTab[&old] = tabNone;
        chaseSumRow = old.add ("Lauflicht", {}, nullptr);
        studioSumRow = old.add ("Lichtstudio", {}, nullptr);
        seqSumRow = old.add ("Sequencer", {}, nullptr);
        presetSumRow = old.add ("Aktives Preset", {}, nullptr);
    }

    void refreshOverview()
    {
        auto state = Nano::installState();
        scriptBtn.setButtonText (state == Nano::InstallState::missing ? "Installieren" : state == Nano::InstallState::outdated ? "Aktualisieren" : "Neu installieren");
        scriptRow->setDescription (state == Nano::InstallState::missing ? de ("Noch nicht installiert – ohne Skript steuert FL die LEDs nicht.")
                                   : state == Nano::InstallState::outdated ? de ("Eine ältere Version ist installiert.")
                                   : de ("Installiert und aktuell. Das FL Tool stellt die nano in FL automatisch ein (beim Start über das FL Tool)."));
        {
            juce::StringArray names; for (auto& d : juce::MidiOutput::getAvailableDevices()) names.add (d.name);
            int found = 0; for (auto& n : names) found += n.containsIgnoreCase ("nanoKONTROL2") ? 1 : 0;
            juce::String text = found == 0 ? de ("Gerade keins angesteckt.") : found == 1 ? de ("Gerade ist 1 Gerät angesteckt.") : de ("Gerade angesteckte Geräte: ") + juce::String (found) + ".";
            text << " " << (settings.nanoDevices == 0 ? de ("Alle angesteckten laufen: jedes mit eigenen Tasten, die Lichtshow auf allen.")
                          : settings.nanoDevices == 1 ? de ("Nur ein Gerät wird in FL eingetragen.")
                                                      : de ("Jedes hat in FL einen eigenen Port und eigene Tasten. Die Lichtshow läuft auf allen."));
            if (Platform::findFL().running) text << " " << de ("Eine Änderung gilt, sobald FL neu gestartet ist.");
            devicesRow->setDescription (text);
        }
        chaseSumRow->setDescription (settings.nano.chase.isNotEmpty()
                                         ? chaseName() + juce::String::fromUTF8 ("  ·  ") + (settings.nano.chaseWhenStopped ? de ("bei Stop") : de ("nicht bei Stop"))
                                               + ", " + (settings.nano.chaseWhenPlaying ? de ("beim Spielen") : de ("nicht beim Spielen"))
                                         : de ("Aus"));
        studioSumRow->setDescription (studioSummary());
        {
            auto& q = settings.nano.seq;
            int used = 0; for (int i = 0; i < q.length; ++i) used += q.steps[(size_t) i] != 0 ? 1 : 0;
            bool isSeq = settings.nano.chase.equalsIgnoreCase ("SEQ");
            seqSumRow->setDescription (juce::String (q.length) + " Schritte, " + juce::String (used) + de (" mit Licht  ·  ")
                                       + (q.loop ? "Schleife" : "einmal") + juce::String::fromUTF8 ("  —  ")
                                       + (isSeq ? (settings.nano.chaseWhenStopped && settings.nano.chaseWhenPlaying ? de ("läuft bei Stop und beim Spielen")
                                                   : settings.nano.chaseWhenPlaying ? de ("läuft beim Spielen") : settings.nano.chaseWhenStopped ? de ("läuft bei Stop") : de ("aktiv, aber Lauflicht aus"))
                                                : de ("nicht in Verwendung")));
        }
        auto active = settings.file->getValue ("nano.preset");
        presetSumRow->setDescription (active.isNotEmpty() ? active : de ("Keins geladen – die Einstellungen sind trotzdem gespeichert."));
        relayout();
    }

    juce::String chaseName() const
    {
        auto c = settings.nano.chase.toUpperCase();
        if (c == "GAMING") return "Gaming";
        if (c == "TEXT" || c == "BWK") return "Laufschrift \"" + Nano::cleanText (settings.nano.text) + "\"";
        if (c == "LICHT") return de ("Lichtsäule");
        if (c == "STUDIO") return ownIndex >= 0 ? own[(size_t) ownIndex].name : de ("Eigener Effekt");
        if (c == "SEQ") return "Sequencer";
        if (c == "AUDIO") return "Audio-reaktiv";
        if (Nano::Fx::isCode (c)) return Nano::Fx::label (c);
        return "Aus";
    }

    juce::String studioSummary() const
    {
        auto& sc = settings.nano.studio;
        juce::String fx, dir, rate;
        for (auto& e : Nano::Studio::effects()) if (sc.fx == e.code) fx = de (e.label);
        for (auto& d : Nano::Studio::directions()) if (sc.dir == d.code) dir = de (d.label);
        for (auto& r : Nano::Studio::rates()) if (std::abs (r.beats - sc.rate) < 1e-6) rate = r.label;
        int n = 0; for (int i = 0; i < 30; ++i) n += Nano::Studio::has (sc.leds, i) ? 1 : 0;
        juce::String where = settings.nano.chase.equalsIgnoreCase ("STUDIO")
                                 ? (settings.nano.chaseWhenStopped && settings.nano.chaseWhenPlaying ? de ("läuft bei Stop und beim Spielen")
                                    : settings.nano.chaseWhenStopped ? de ("läuft bei Stop") : settings.nano.chaseWhenPlaying ? de ("läuft beim Spielen") : de ("aktiv, aber Lauflicht aus"))
                                 : de ("nicht in Verwendung");
        return fx + juce::String::fromUTF8 ("  ·  ") + (sc.fx == "CUSTOM" ? juce::String ((int) sc.frames.size()) + (sc.frames.size() == 1 ? " Bild" : " Bilder") : juce::String (n) + " LEDs")
               + juce::String::fromUTF8 ("  ·  ") + rate + juce::String::fromUTF8 ("  ·  ") + dir + juce::String::fromUTF8 ("  —  ") + where;
    }

    // ================================================================== Eigene Effekte
    // Oben auf das Geraet malen, Bild fuer Bild. Der gewaehlte Effekt liegt in settings.nano.studio (CHASE = STUDIO)
    void buildOwn()
    {
        auto& c = form.section (de ("Eigene Effekte"), de ("Male oben mit der Maus auf das Gerät. Mehrere Bilder nacheinander ergeben deinen Effekt."));
        cardTab[&c] = tabStudio; ownCard = &c;
        auto hold = [] (NanoUi::Holder& h, std::initializer_list<juce::Component*> list, int w) { std::vector<juce::Component*> v (list); for (auto* x : v) h.addAndMakeVisible (x); h.setSize (w, 30); };
        hold (ownPick, { &ownBox, &ownNew, &ownRename, &ownDelete }, 460);
        ownNew.setButtonText (de ("Neu …")); ownRename.setButtonText (de ("Umbenennen")); ownDelete.setButtonText (de ("Löschen"));
        ownPick.onResize = [this] { auto r = ownPick.getLocalBounds(); ownDelete.setBounds (r.removeFromRight (78)); r.removeFromRight (6); ownRename.setBounds (r.removeFromRight (98)); r.removeFromRight (6); ownNew.setBounds (r.removeFromRight (66)); r.removeFromRight (8); ownBox.setBounds (r); };
        ownPickRow = c.add ("Effekt", {}, &ownPick, 460);
        ownBox.onChange = [this] { if (! loading) selectOwn (ownBox.getSelectedId() - 1); };
        ownNew.onClick = [this] { newOwnMenu(); };
        ownRename.onClick = [this] { if (ownIndex >= 0) askText (de ("Effekt umbenennen"), "Name", own[(size_t) ownIndex].name, [this] (juce::String n) { renameOwn (n); }); };
        ownDelete.onClick = [this] { askDeleteOwn(); };

        hold (ownRun, { &studioPlay, &ownUse }, 300);
        ownRun.onResize = [this] { NanoUi::spread (ownRun.getLocalBounds(), { &studioPlay, &ownUse }); };
        ownRunRow = c.add (de ("Ansehen und benutzen"), {}, &ownRun, 300);
        studioPlay.onClick = [this] { studioPlaying = ! studioPlaying; showOwn(); };
        ownUse.onClick = [this] { useOwn(); };

        ownStripRow = c.add (de ("Bilder"), {}, &ownStrip, 0);
        ownStrip.frames = [this] { return ownIndex >= 0 ? &settings.nano.studio.frames : nullptr; };
        ownStrip.current = [this] { return studioPlaying ? device.studioFrameNow() : editFrame; };
        ownStrip.onPick = [this] (int f) { editFrame = f; studioPlaying = false; showOwn(); };

        hold (ownFrameTools, { &frameAdd, &frameCopy, &frameClear, &frameRemove }, 420);
        ownFrameTools.onResize = [this] { NanoUi::spread (ownFrameTools.getLocalBounds(), { &frameAdd, &frameCopy, &frameClear, &frameRemove }, 6); };
        frameAdd.setButtonText (de ("+ Leeres Bild")); frameCopy.setButtonText (de ("+ Kopie")); frameClear.setButtonText (de ("Leeren")); frameRemove.setButtonText (de ("Löschen"));
        ownFrameRow = c.add (de ("Dieses Bild"), {}, &ownFrameTools, 420);
        frameAdd.onClick = [this] { addFrame (false); }; frameCopy.onClick = [this] { addFrame (true); }; frameRemove.onClick = [this] { deleteFrame(); };
        frameClear.onClick = [this] { changeFrame ([] (Nano::Studio::Mask) { return (Nano::Studio::Mask) 0; }); };

        hold (ownMove, { &moveLeft, &moveRight, &moveUp, &moveDown, &moveInvert }, 420);
        ownMove.onResize = [this] { auto r = ownMove.getLocalBounds(); moveInvert.setBounds (r.removeFromRight (130)); r.removeFromRight (6); NanoUi::spread (r, { &moveLeft, &moveRight, &moveUp, &moveDown }, 6); };
        juce::TextButton* arrows[] = { &moveLeft, &moveRight, &moveUp, &moveDown }; const char* signs[] = { "←", "→", "↑", "↓" }; const int dx[] = { -1, 1, 0, 0 }, dy[] = { 0, 0, -1, 1 };
        for (int k = 0; k < 4; ++k) { arrows[k]->setButtonText (juce::String::fromUTF8 (signs[k])); arrows[k]->onClick = [this, x = dx[k], y = dy[k]] { changeFrame ([=] (Nano::Studio::Mask m) { return Nano::Own::shift (m, x, y); }); }; }
        moveInvert.setButtonText (de ("Umkehren")); moveInvert.onClick = [this] { changeFrame ([] (Nano::Studio::Mask m) { return ~m & Nano::Studio::allMask(); }); };
        ownMoveRow = c.add (de ("Verschieben"), {}, &ownMove, 420);

        for (auto& r : Nano::Studio::rates()) rateBox.addItem (de (r.label), rateBox.getNumItems() + 1);
        rateBox.addItem ("1/64", rateBox.getNumItems() + 1);
        dirBox.addItem (de ("Vorwärts"), 1); dirBox.addItem (de ("Rückwärts"), 2); dirBox.addItem (de ("Hin und her"), 3);
        ownRateRow = c.add ("Tempo", de ("So lange steht ein Bild. Läuft im Takt von FL."), &rateBox, 280);
        ownDirRow = c.add ("Ablauf", {}, &dirBox, 280);
        rateBox.onChange = dirBox.onChange = [this]
        {
            if (loading || ownIndex < 0) return;
            const auto& rates = Nano::Studio::rates(); const int k = rateBox.getSelectedId() - 1;
            settings.nano.studio.rate = k >= 0 && k < (int) rates.size() ? rates[(size_t) k].beats : 0.0625;
            settings.nano.studio.dir = juce::StringArray { "LR", "RL", "PING" }[juce::jlimit (0, 2, dirBox.getSelectedId() - 1)];
            studioPlaying = true; ownChanged();
        };

        device.onStudioClick = [this] (int i) { if (currentTab() == tabSeq) seqLedClicked (i); else paintLed (i, true); };
        device.onStudioDrag = [this] (int i) { if (currentTab() == tabStudio) paintLed (i, false); };
        device.onStudioUp = [this] { if (currentTab() == tabStudio && ownDirty) ownChanged(); };
    }

    // ---------- Sammlung (in den Einstellungen des Tools; das FL-Skript bekommt immer nur den gewaehlten Effekt)
    void loadOwn()
    {
        own = Nano::Own::parse (settings.file->getValue ("nano.own"));
        syncOwn();
    }
    // Zum Effekt in den Einstellungen den Eintrag finden. Ein aelterer Lichtstudio-Effekt, der noch laeuft, wird uebernommen
    void syncOwn()
    {
        auto& sc = settings.nano.studio;
        ownIndex = juce::jlimit (-1, (int) own.size() - 1, settings.file->getIntValue ("nano.own.sel", own.empty() ? -1 : 0));
        if (ownIndex >= 0 && own[(size_t) ownIndex].scene == sc) return;
        for (size_t i = 0; i < own.size(); ++i) if (own[i].scene == sc) { ownIndex = (int) i; return; }
        const bool used = settings.nano.chase.equalsIgnoreCase ("STUDIO") || (sc.fx == "CUSTOM" && ! sc.frames.empty());
        if (used && (int) own.size() < Nano::Own::maxEffects) { sc = Nano::Own::bake (sc); own.push_back ({ freeName (de ("Mein Effekt")), sc }); ownIndex = (int) own.size() - 1; storeOwnList(); }
        else if (ownIndex >= 0) sc = own[(size_t) ownIndex].scene;
    }
    void storeOwnList()
    {
        settings.file->setValue ("nano.own", Nano::Own::toText (own)); settings.file->setValue ("nano.own.sel", ownIndex); settings.file->saveIfNeeded();
    }
    juce::String freeName (const juce::String& wanted) const
    {
        auto taken = [this] (const juce::String& n) { for (auto& e : own) if (e.name.equalsIgnoreCase (n)) return true; return false; };
        auto base = Nano::Own::cleanName (wanted); if (base.isEmpty()) base = Nano::Own::cleanName (de ("Mein Effekt"));
        auto n = base; for (int k = 2; taken (n); ++k) n = base.substring (0, 28) + " " + juce::String (k);
        return n;
    }
    void addOwn (const juce::String& name, Nano::Studio::Scene scene)
    {
        if ((int) own.size() >= Nano::Own::maxEffects) return;
        const bool drawn = scene.frames.size() > 1; if (scene.frames.empty()) scene.frames.push_back (0);
        own.push_back ({ freeName (name), scene }); ownIndex = (int) own.size() - 1; editFrame = 0; studioPlaying = drawn;
        settings.nano.studio = scene; ownChanged();
    }
    void selectOwn (int i)
    {
        if (i < 0 || i >= (int) own.size()) return;
        ownIndex = i; editFrame = 0; studioPlaying = true; settings.nano.studio = own[(size_t) i].scene; ownChanged();
    }
    void renameOwn (const juce::String& n)
    {
        auto clean = Nano::Own::cleanName (n); if (ownIndex < 0 || clean.isEmpty() || clean == own[(size_t) ownIndex].name) return;
        own[(size_t) ownIndex].name = {}; own[(size_t) ownIndex].name = freeName (clean); storeOwnList(); fillChaseKeep(); showOwn();
    }
    void askDeleteOwn()
    {
        if (ownIndex < 0) return;
        juce::Component::SafePointer<NanoPage> safe (this);
        confirm (de ("Effekt löschen"), own[(size_t) ownIndex].name + "?", [safe] { if (safe != nullptr) safe->deleteOwn(); });
    }
    void deleteOwn()
    {
        if (ownIndex < 0) return;
        own.erase (own.begin() + ownIndex); ownIndex = juce::jmin (ownIndex, (int) own.size() - 1); editFrame = 0;
        settings.nano.studio = ownIndex >= 0 ? own[(size_t) ownIndex].scene : Nano::Studio::Scene();
        if (ownIndex < 0)
        {
            if (settings.nano.chase.equalsIgnoreCase ("STUDIO")) settings.nano.chase = "GAMING";
            auto& shows = Nano::Samples::store().shows; for (auto i = shows.begin(); i != shows.end();) i = i->second == "STUDIO" ? shows.erase (i) : std::next (i);
        }
        ownChanged();
    }
    // Alles, was sich am gewaehlten Effekt aendert, landet hier: merken, an FL geben, zeigen
    void ownChanged()
    {
        ownDirty = false;
        if (ownIndex >= 0) { settings.nano.studio.clamp(); own[(size_t) ownIndex].scene = settings.nano.studio; }
        storeOwnList(); saveAll(); fillChaseKeep(); showOwn();
    }
    void newOwnMenu()
    {
        juce::PopupMenu m, base, wide, small;
        m.addItem (1, de ("Leer anfangen")); m.addItem (2, de ("Laufschrift …")); m.addSeparator();
        int id = 100; for (auto& e : Nano::Studio::effects()) { if (juce::String (e.code) != "CUSTOM") base.addItem (id, de (e.label)); ++id; }
        id = 200; for (auto& f : Nano::Fx::all()) (f.wide ? wide : small).addItem (id++, de (f.label));
        m.addSectionHeader (de ("Vorlage zum Umbauen")); m.addSubMenu (de ("Einfach"), base); m.addSubMenu (de ("Auf dem Gerät"), small); m.addSubMenu (de ("Über den Rand hinaus"), wide);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (ownNew), [safe = juce::Component::SafePointer<NanoPage> (this)] (int r) { if (safe != nullptr && r > 0) safe->newOwn (r); });
    }
    void newOwn (int id)
    {
        if (id == 1) addOwn (de ("Mein Effekt"), Nano::Own::make ({}, 0.25));
        else if (id == 2) askText (de ("Laufschrift"), de ("Text"), "TEKK", [this] (juce::String t) { if (auto c = Nano::cleanText (t); c.isNotEmpty()) addOwn (c, Nano::Own::fromText (c)); });
        else if (id >= 200 && id < 200 + (int) Nano::Fx::all().size()) { auto& f = Nano::Fx::all()[(size_t) (id - 200)]; addOwn (de ("Mein ") + de (f.label).upToFirstOccurrenceOf (" (", false, false), Nano::Own::fromShow (f)); }
        else if (id >= 100 && id < 100 + (int) Nano::Studio::effects().size()) { auto& e = Nano::Studio::effects()[(size_t) (id - 100)]; Nano::Studio::Scene s; s.fx = e.code; addOwn (de ("Mein ") + de (e.label).upToFirstOccurrenceOf (" (", false, false), Nano::Own::bake (s)); }
    }

    // ---------- Bilder
    void paintLed (int i, bool first)
    {
        if (ownIndex < 0) { if (! first) return; addOwn (de ("Mein Effekt"), Nano::Own::make ({}, 0.25)); }
        auto& f = settings.nano.studio.frames; if (f.empty()) f.push_back (0);
        if (studioPlaying) { editFrame = device.studioFrameNow(); studioPlaying = false; }      // mitten im Abspielen: das Bild, das gerade zu sehen ist
        editFrame = juce::jlimit (0, (int) f.size() - 1, editFrame);
        auto& m = f[(size_t) editFrame]; if (first) paintOn = ! Nano::Studio::has (m, i);
        if (paintOn) m |= 1u << i; else m &= ~(1u << i);
        ownDirty = true; updateStudioDevice(); ownStrip.repaint();
    }
    void changeFrame (std::function<Nano::Studio::Mask (Nano::Studio::Mask)> how)
    {
        auto& f = settings.nano.studio.frames; if (ownIndex < 0 || f.empty()) return;
        editFrame = juce::jlimit (0, (int) f.size() - 1, editFrame); f[(size_t) editFrame] = how (f[(size_t) editFrame]); studioPlaying = false; ownChanged();
    }
    void addFrame (bool copy)
    {
        auto& f = settings.nano.studio.frames; if (ownIndex < 0 || (int) f.size() >= Nano::Studio::kMaxFrames) return;
        const auto m = copy && editFrame < (int) f.size() ? f[(size_t) editFrame] : (Nano::Studio::Mask) 0; const int at = f.empty() ? 0 : juce::jmin (editFrame + 1, (int) f.size());
        f.insert (f.begin() + at, m); editFrame = at; studioPlaying = false; ownChanged();
    }
    void deleteFrame()
    {
        auto& f = settings.nano.studio.frames; if (ownIndex < 0 || f.empty()) return;
        if (f.size() == 1) f[0] = 0; else f.erase (f.begin() + juce::jlimit (0, (int) f.size() - 1, editFrame));
        editFrame = juce::jlimit (0, (int) f.size() - 1, editFrame); studioPlaying = false; ownChanged();
    }

    // ---------- Anzeige
    bool ownInUse() const { return ownIndex >= 0 && settings.nano.chase.equalsIgnoreCase ("STUDIO"); }
    void useOwn()
    {
        if (ownIndex < 0) return;
        settings.nano.chase = ownInUse() ? "GAMING" : "STUDIO";
        if (ownInUse())
        {
            int connected = 0; for (auto& d : juce::MidiOutput::getAvailableDevices()) connected += FLMidiSetup::isNano (d.name) ? 1 : 0;
            if (Nano::dropHidingShows (Nano::Samples::store().shows, samplePortList, connected)) refreshOwnShow();
        }
        ownChanged();
    }
    void showOwn() { updateStudioDevice(); refreshStudio(); previewOwn(); }
    void refreshStudio()
    {
        const bool any = ownIndex >= 0; auto& sc = settings.nano.studio; const int n = any ? (int) sc.frames.size() : 0; const bool wasLoading = loading; loading = true;
        ownBox.clear (juce::dontSendNotification); for (size_t i = 0; i < own.size(); ++i) ownBox.addItem (own[i].name, (int) i + 1);
        ownBox.setTextWhenNothingSelected (de ("Noch keiner")); ownBox.setSelectedId (ownIndex + 1, juce::dontSendNotification); ownBox.setEnabled (any);
        int rate = (int) Nano::Studio::rates().size(); for (int k = 0; k < rate; ++k) if (std::abs (Nano::Studio::rates()[(size_t) k].beats - sc.rate) < 0.01) { rate = k; break; }
        rateBox.setSelectedId (rate + 1, juce::dontSendNotification); dirBox.setSelectedId (juce::jmax (0, juce::StringArray { "LR", "RL", "PING" }.indexOf (sc.dir)) + 1, juce::dontSendNotification);
        editFrame = juce::jlimit (0, juce::jmax (0, n - 1), editFrame);
        ownNew.setEnabled ((int) own.size() < Nano::Own::maxEffects); ownRename.setEnabled (any); ownDelete.setEnabled (any);
        frameAdd.setEnabled (n < Nano::Studio::kMaxFrames); frameCopy.setEnabled (n < Nano::Studio::kMaxFrames);
        for (auto* r : { ownStripRow, ownFrameRow, ownMoveRow, ownRateRow, ownDirRow, ownRunRow }) r->setVisible (any);
        ownPickRow->setDescription (any ? juce::String() : de ("Male einfach los oder nimm über „Neu“ eine Vorlage."));
        ownStripRow->setDescription (juce::String (n) + de (" von höchstens 64. Anklicken zum Bearbeiten."));
        ownStrip.setSize (juce::jmax (10, ownStrip.getWidth()), Nano::Own::Strip::heightFor (n)); ownStrip.repaint();
        studioPlay.setButtonText (studioPlaying ? de ("■  Stopp") : de ("▶  Abspielen")); ownUse.setButtonText (ownInUse() ? de ("Nicht mehr benutzen") : de ("Als Lichtshow"));
        ownRunRow->setDescription (Nano::oldScriptRunning() ? de ("FL läuft noch mit der alten Version. Starte FL einmal neu, dann zeigt die nano die neuen Effekte.") : ownInUse() ? de ("Dieser Effekt ist gerade deine Lichtshow.") : juce::String());
        loading = wasLoading; relayout();
    }
    void updateStudioDevice()
    {
        const bool any = ownIndex >= 0; auto& sc = settings.nano.studio; static const Nano::Studio::Scene empty = Nano::Own::make ({ 0 }, 0.25);
        const bool play = any && studioPlaying;
        if (! (play && device.isStudioPlaying (&sc))) device.showStudio (any ? &sc : &empty, play ? -1 : editFrame, play);
        device.studioMarked = {};
        device.studioCaption = ! any ? de ("Tippe auf die Tasten und male dein erstes Bild") : play ? own[(size_t) ownIndex].name + de ("  (Vorschau bei 150 BPM)")
                                     : de ("Bild ") + juce::String (editFrame + 1) + de (": mit der Maus Lichter an- und ausmalen");
    }
    // FL offen: das Skript zeigt den Effekt bzw. das Bild, an dem gerade gemalt wird. FL zu: macht NanoLive direkt
    void previewOwn()
    {
        const bool want = settings.nanoLive && isShowing() && currentTab() == tabStudio && ownIndex >= 0 && live.getStatus() == NanoLive::Status::paused;
        if (want) { const auto& f = settings.nano.studio.frames; previewOnDevice (studioPlaying ? juce::String ("OWN") : "STILL:" + juce::String::toHexString ((int) (editFrame < (int) f.size() ? f[(size_t) editFrame] : 0))); ownPreview = true; }
        else if (ownPreview) { ownPreview = false; previewOnDevice ("END"); }
    }
    std::vector<Nano::Own::Effect>& ownEffects() { return own; }
    int ownSelected() const { return ownIndex; }
    int ownFrame() const { return editFrame; }

    // ================================================================== Sequencer
    enum class SeqState { stopped, playing, paused };

    void buildSequencer()
    {
        auto& sc = form.section ("Sequencer", de ("16 Schritte, jede Zeile ist eine LED. Klicken oder ziehen zum Malen, auf eine Nummer tippen zeigt den Schritt oben am Gerät."));
        cardTab[&sc] = tabSeq;
        seqTransport.addAndMakeVisible (seqPlayBtn); seqTransport.addAndMakeVisible (seqPauseBtn); seqTransport.addAndMakeVisible (seqStopBtn);
        seqPlayBtn.setButtonText (juce::String::fromUTF8 ("▶  Start"));
        seqPauseBtn.setButtonText (juce::String::fromUTF8 ("❚❚  Pause"));
        seqStopBtn.setButtonText (juce::String::fromUTF8 ("■  Stop"));
        seqTransport.setSize (360, 30);
        seqTransport.onResize = [this] { NanoUi::spread (seqTransport.getLocalBounds(), { &seqPlayBtn, &seqPauseBtn, &seqStopBtn }, 6); };
        seqPlayRow = sc.add ("Wiedergabe", {}, &seqTransport, 360);
        seqPlayBtn.onClick = [this] { seqPlay(); };
        seqPauseBtn.onClick = [this] { seqPause(); };
        seqStopBtn.onClick = [this] { seqStop(); };
        seqBpm.setRange (40, 300);
        seqBpm.onChange = [this] { settings.file->setValue ("nano.seqBpm", seqBpm.getValue()); };
        sc.add ("Tempo (BPM)", de ("Nur für die Vorschau ohne FL. In FL läuft der Sequencer im Song-Tempo und an der Song-Position."), &seqBpm, 200);
        for (auto& r : Nano::Studio::rates()) seqRate.addItem (r.label, (int) (&r - &Nano::Studio::rates()[0]) + 1);
        sc.add (de ("Schrittlänge"), de ("1/16 = 16 Schritte sind genau ein Takt."), &seqRate, 280);
        for (int i = 1; i <= 16; ++i) seqLen.addItem (juce::String (i) + (i == 1 ? " Schritt" : " Schritte"), i);
        sc.add (de ("Länge"), {}, &seqLen, 280);
        sc.add ("Schleife", de ("Aus: läuft nur einmal durch."), &seqLoop, 44);
        seqRate.onChange = seqLen.onChange = [this] { storeSeq(); };
        seqLoop.onClick = [this] { storeSeq(); };
        seqGrid.pattern = &settings.nano.seq;
        seqGrid.setSize (600, NanoSeqGrid::idealHeight());
        sc.addCustom (&seqGrid, NanoSeqGrid::idealHeight());
        seqGrid.onChange = [this] { saveAll(); updateSeqDevice(); refreshSeqSummary(); };
        seqGrid.onSelectStep = [this] (int) { updateSeqDevice(); };
        seqTools.addAndMakeVisible (seqClearBtn); seqTools.addAndMakeVisible (seqLeftBtn);
        seqTools.addAndMakeVisible (seqRightBtn); seqTools.addAndMakeVisible (seqRandomBtn);
        seqClearBtn.setButtonText ("Leeren");
        seqLeftBtn.setButtonText (juce::String::fromUTF8 ("◀  Schieben"));
        seqRightBtn.setButtonText (juce::String::fromUTF8 ("Schieben  ▶"));
        seqRandomBtn.setButtonText ("Zufall");
        seqTools.setSize (460, 30);
        seqTools.onResize = [this] { NanoUi::spread (seqTools.getLocalBounds(), { &seqClearBtn, &seqLeftBtn, &seqRightBtn, &seqRandomBtn }, 6); };
        sc.add ("Werkzeuge", {}, &seqTools, 460);
        seqClearBtn.onClick = [this] { confirm (de ("Pattern leeren?"), de ("Alle 16 Schritte werden gelöscht."), [this] { settings.nano.seq.steps = {}; seqChanged(); }); };
        seqLeftBtn.onClick = [this] { Nano::Seq::shift (settings.nano.seq, -1); seqChanged(); };
        seqRightBtn.onClick = [this] { Nano::Seq::shift (settings.nano.seq, 1); seqChanged(); };
        seqRandomBtn.onClick = [this] { juce::Random r; Nano::Seq::randomise (settings.nano.seq, r); seqChanged(); };

        // Bibliothek
        auto& lib = form.section ("Pattern-Bibliothek", de ("Eigene Sequencer-Patterns sammeln und als JSON teilen."));
        cardTab[&lib] = tabSeq;
        patternModel.owner = this;
        patternList.setModel (&patternModel);
        patternList.setRowHeight (30);
        patternList.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        lib.addCustom (&patternList, 150);
        patternActions.addAndMakeVisible (patLoadBtn); patternActions.addAndMakeVisible (patSaveBtn); patternActions.addAndMakeVisible (patDeleteBtn);
        patternActions.addAndMakeVisible (patImportBtn); patternActions.addAndMakeVisible (patExportBtn);
        patLoadBtn.setButtonText ("Laden"); patSaveBtn.setButtonText (de ("Speichern …")); patDeleteBtn.setButtonText (de ("Löschen"));
        patImportBtn.setButtonText (de ("Importieren …")); patExportBtn.setButtonText (de ("Exportieren …"));
        patternActions.setSize (560, 30);
        patternActions.onResize = [this] { NanoUi::spread (patternActions.getLocalBounds(), { &patLoadBtn, &patSaveBtn, &patDeleteBtn, &patImportBtn, &patExportBtn }, 6); };
        lib.addCustom (&patternActions, 50);
        patLoadBtn.onClick = [this] { if (auto f = selectedPattern(); f.existsAsFile()) loadPattern (f); };
        patSaveBtn.onClick = [this] { askText (de ("Pattern speichern"), "Name", "Mein Pattern", [this] (juce::String n) { savePattern (n); }); };
        patDeleteBtn.onClick = [this]
        {
            auto f = selectedPattern();
            if (f.existsAsFile()) confirm (de ("Pattern löschen?"), de ("Kommt in den Papierkorb."), [this, f] { (f.moveToTrash() || f.deleteFile()); refreshPatternList(); });
        };
        patImportBtn.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Pattern importieren", juce::File::getSpecialLocation (juce::File::userDesktopDirectory), "*.json");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) importPattern (fc.getResult()); });
        };
        patExportBtn.onClick = [this]
        {
            auto f = selectedPattern();
            if (! f.existsAsFile()) return;
            chooser = std::make_unique<juce::FileChooser> ("Pattern exportieren", juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (f.getFileName()), "*.json");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [this, f] (const juce::FileChooser& fc)
                                  {
                                      if (fc.getResult() == juce::File()) return;
                                      bool ok = f.copyFileTo (fc.getResult().withFileExtension ("json"));
                                      status.setText (ok ? de ("Pattern exportiert.") : de ("Export fehlgeschlagen."), juce::dontSendNotification);
                                  });
        };

        // Verwenden
        auto& use = form.section ("Sequencer verwenden", de ("Ersetzt das Lauflicht aus „Lichtshow“. In FL taktgenau an der Song-Position."));
        cardTab[&use] = tabSeq;
        use.add ("Bei Stop zeigen", de ("Wenn FL nicht spielt (eigene Uhr)."), &seqUseStopped, 44);
        use.add ("Beim Spielen zeigen", de ("Im Takt des Songs, solange keine Taste aktiv ist."), &seqUsePlaying, 44);
        seqOnNano.setButtonText (de ("Auf der nano"));
        use.add ("Vorschau", de ("Läuft FL, zeigt die nano das Pattern 8 Sekunden lang."), &seqOnNano, 160);
        seqUseStopped.onClick = seqUsePlaying.onClick = [this] { storeSeqUse(); };
        seqOnNano.onClick = [this] { previewOnDevice ("SEQ"); };

        seqClock.owner = this;
        seqBpm.setValue ((int) settings.file->getIntValue ("nano.seqBpm", 150), false);
    }

    void refreshSeq()
    {
        loading = true;
        auto& q = settings.nano.seq;
        int best = 1; double bd = 1e9;
        for (int k = 0; k < (int) Nano::Studio::rates().size(); ++k)
            if (std::abs (Nano::Studio::rates()[(size_t) k].beats - q.rate) < bd) { bd = std::abs (Nano::Studio::rates()[(size_t) k].beats - q.rate); best = k + 1; }
        seqRate.setSelectedId (best, juce::dontSendNotification);
        seqLen.setSelectedId (q.length, juce::dontSendNotification);
        seqLoop.setToggleState (q.loop, juce::dontSendNotification);
        bool isSeq = settings.nano.chase.equalsIgnoreCase ("SEQ");
        seqUseStopped.setToggleState (isSeq && settings.nano.chaseWhenStopped, juce::dontSendNotification);
        seqUsePlaying.setToggleState (isSeq && settings.nano.chaseWhenPlaying, juce::dontSendNotification);
        loading = false;
        refreshSeqSummary();
        refreshPatternList();
    }

    void refreshSeqSummary()
    {
        auto live = this->live.getStatus();
        juce::String mode = live == NanoLive::Status::connected ? de ("Läuft auch auf deiner nano.")
                          : live == NanoLive::Status::paused ? de ("FL läuft: dort steuert der Song den Sequencer („Auf der nano“ zeigt ihn).")
                          : de ("Simulation – nur hier im Tool. Für das echte Gerät oben rechts „Live auf der nano“ einschalten.");
        juce::String state = seqState == SeqState::playing ? de ("Läuft") : seqState == SeqState::paused ? de ("Pausiert") : de ("Gestoppt");
        seqPlayRow->setDescription (state + juce::String::fromUTF8 ("  ·  ") + mode);
        seqPauseBtn.setEnabled (seqState == SeqState::playing);
        seqStopBtn.setEnabled (seqState != SeqState::stopped);
        relayout();
    }

    void storeSeq()
    {
        if (loading) return;
        auto& q = settings.nano.seq;
        q.rate = Nano::Studio::rates()[(size_t) juce::jlimit (0, (int) Nano::Studio::rates().size() - 1, seqRate.getSelectedId() - 1)].beats;
        q.length = juce::jlimit (1, 16, seqLen.getSelectedId());
        q.loop = seqLoop.getToggleState();
        q.clamp();
        seqChanged();
    }
    void seqChanged()
    {
        saveAll();
        seqGrid.repaint();
        updateSeqDevice();
        refreshSeqSummary();
    }
    void storeSeqUse()
    {
        if (loading) return;
        auto& n = settings.nano;
        bool st = seqUseStopped.getToggleState(), pl = seqUsePlaying.getToggleState();
        if (st || pl) { n.chase = "SEQ"; n.chaseWhenStopped = st; n.chaseWhenPlaying = pl; }
        else if (n.chase.equalsIgnoreCase ("SEQ")) { n.chase = "GAMING"; n.chaseWhenStopped = true; n.chaseWhenPlaying = false; }
        saveAll();
        refresh();
        refreshSeq();
    }
    void setSeqUse (bool stopped, bool playing)
    {
        seqUseStopped.setToggleState (stopped, juce::dontSendNotification);
        seqUsePlaying.setToggleState (playing, juce::dontSendNotification);
        storeSeqUse();
    }

    // LED oben angeklickt: im gewaehlten Schritt an/aus
    void seqLedClicked (int i)
    {
        auto& m = settings.nano.seq.steps[(size_t) seqGrid.selectedStep];
        m ^= 1u << i;
        seqChanged();
    }

    // ---------- Wiedergabe im Tool (eigene Uhr; Simulation oder live auf der nano)
    void seqPlay()
    {
        if (seqState == SeqState::stopped) seqPos = 0.0;
        seqState = SeqState::playing;
        seqLastTick = juce::Time::getMillisecondCounterHiRes();
        seqClock.startTimerHz (60);
        updateSeqDevice(); refreshSeqSummary();
    }
    void seqPause()
    {
        if (seqState != SeqState::playing) return;
        seqState = SeqState::paused;
        seqClock.stopTimer();
        updateSeqDevice(); refreshSeqSummary();
    }
    void seqStop()
    {
        seqState = SeqState::stopped;
        seqClock.stopTimer();
        seqPos = 0.0;
        seqGrid.playStep = -1;
        seqGrid.repaint();
        updateSeqDevice(); refreshSeqSummary();
    }
    // dt Sekunden weiterlaufen (Timer und Tests)
    void seqAdvance (double seconds)
    {
        if (seqState != SeqState::playing) return;
        seqPos += seconds * (double) seqBpm.getValue() / 60.0;
        int st = Nano::Seq::stepAt (settings.nano.seq, seqPos);
        if (st < 0) { seqStop(); return; }                               // ohne Schleife: am Ende anhalten
        if (st != seqGrid.playStep) { seqGrid.playStep = st; seqGrid.repaint(); }
    }
    void updateSeqDevice()
    {
        device.showExternal ([this]
        {
            auto& q = settings.nano.seq;
            return seqState == SeqState::stopped ? q.steps[(size_t) seqGrid.selectedStep] : Nano::Seq::mask (q, seqPos);
        });
        device.studioMarked = [this] (int i) { return seqState != SeqState::stopped && Nano::Studio::has (settings.nano.seq.steps[(size_t) seqGrid.selectedStep], i); };
        device.studioCaption = seqState == SeqState::stopped
                                   ? de ("Schritt ") + juce::String (seqGrid.selectedStep + 1) + de (" – tippe auf LEDs zum An-/Ausschalten")
                                   : de ("Sequencer: ") + juce::String (seqBpm.getValue()) + " BPM" + (seqState == SeqState::paused ? de ("  (Pause)") : juce::String());
    }
    SeqState sequencerState() const { return seqState; }
    int sequencerStep() const { return seqGrid.playStep; }
    NanoSeqGrid& sequencerGrid() { return seqGrid; }

    // ---------- Pattern-Bibliothek
    juce::File patternFolder() const { return patternDir != juce::File() ? patternDir : Nano::Seq::folder(); }
    void setPatternFolderForTests (const juce::File& d) { patternDir = d; refreshPatternList(); }
    const std::vector<Nano::Seq::Entry>& patterns() const { return patternEntries; }
    juce::File savePattern (const juce::String& name)
    {
        auto f = Nano::Seq::save (name, settings.nano.seq, patternFolder());
        status.setText (f.existsAsFile() ? de ("Pattern gespeichert.") : de ("Speichern fehlgeschlagen."), juce::dontSendNotification);
        refreshPatternList (f);
        return f;
    }
    bool loadPattern (const juce::File& f)
    {
        auto p = Nano::Seq::parse (f.loadFileAsString());
        if (! p.ok) { status.setText (de ("Pattern ungültig: ") + p.error, juce::dontSendNotification); return false; }
        settings.nano.seq = p.pattern;
        seqStop();
        refreshSeq();
        seqChanged();
        status.setText (de ("Pattern geladen: ") + p.name, juce::dontSendNotification);
        return true;
    }
    bool importPattern (const juce::File& src)
    {
        juce::File imp;
        auto r = Nano::Seq::importFrom (src, imp, patternFolder());
        status.setText (r.wasOk() ? de ("Pattern importiert.") : de ("Import abgelehnt: ") + r.getErrorMessage(), juce::dontSendNotification);
        refreshPatternList (imp);
        return r.wasOk();
    }
    void refreshPatternList (const juce::File& select = {})
    {
        patternEntries = Nano::Seq::list (patternFolder());
        patternList.updateContent();
        for (int i = 0; i < (int) patternEntries.size(); ++i) if (patternEntries[(size_t) i].file == select) patternList.selectRow (i);
        patternList.repaint();
        bool has = selectedPattern().existsAsFile();
        for (auto* b : { &patLoadBtn, &patDeleteBtn, &patExportBtn }) b->setEnabled (has);
    }
    juce::File selectedPattern() const
    {
        int r = patternList.getSelectedRow();
        return r >= 0 && r < (int) patternEntries.size() ? patternEntries[(size_t) r].file : juce::File();
    }

    struct PatternModel : juce::ListBoxModel
    {
        NanoPage* owner = nullptr;
        int getNumRows() override { return (int) owner->patternEntries.size(); }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
        {
            if (row < 0 || row >= getNumRows()) return;
            if (selected) { g.setColour (Theme::red.withAlpha (0.22f)); g.fillRoundedRectangle (0.0f, 1.0f, (float) w, (float) h - 2.0f, 8.0f); }
            g.setColour (Theme::chrome); g.setFont (juce::FontOptions (13.0f));
            g.drawText (owner->patternEntries[(size_t) row].name, 12, 0, w - 24, h, juce::Justification::centredLeft, true);
        }
        void selectedRowsChanged (int) override { owner->refreshPatternButtons(); }
        void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override
        {
            if (row >= 0 && row < getNumRows()) owner->loadPattern (owner->patternEntries[(size_t) row].file);
        }
    };
    void refreshPatternButtons() { bool has = selectedPattern().existsAsFile(); for (auto* b : { &patLoadBtn, &patDeleteBtn, &patExportBtn }) b->setEnabled (has); }

    struct SeqClock : juce::Timer
    {
        NanoPage* owner = nullptr;
        void timerCallback() override
        {
            double now = juce::Time::getMillisecondCounterHiRes();
            owner->seqAdvance ((now - owner->seqLastTick) / 1000.0);
            owner->seqLastTick = now;
        }
    };


    // ================================================================== Audio-reaktiv
    void buildAudio()
    {
        auto& a = form.section ("Audio-reaktiv", de ("LEDs reagieren auf Musik. In FL: Pegel aus dem Mixer. Ohne FL: Audio-Eingang des Rechners."));
        cardTab[&a] = tabAudio;
        audioModeBar.onChange = [this] (int i) { settings.nano.audioMode = Nano::Audio::modes()[i]; audioState = {}; saveAll(); refreshAudio(); };
        a.addCustom (&audioModeBar, 52);
        Ui::caption (audioModeInfo, 12.0f);
        audioModeInfo.setJustificationType (juce::Justification::topLeft);
        a.addCustom (&audioModeInfo, 34);
        audioGain.setRange (0.25, 4.0, 0.05); audioGain.setSkewFactorFromMidPoint (1.0);
        audioGain.setSliderStyle (juce::Slider::LinearHorizontal); audioGain.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 22);
        audioGain.onValueChange = [this] { settings.nano.audioGain = audioGain.getValue(); };
        audioGain.onDragEnd = [this] { saveAll(); };
        audioGain.setSize (260, 28); Motion::asVolume (audioGain);
        a.add ("Empfindlichkeit", de ("Höher = reagiert schon auf leise Musik"), &audioGain, 260);

        auto& f = form.section ("In FL Studio", de ("Das Skript liest den Pegel direkt aus dem Mixer – taktgenau, ohne Kabel oder Zusatz-Software."));
        cardTab[&f] = tabAudio;
        audioTrack.addItem ("Master", 1);
        for (int i = 1; i <= 32; ++i) audioTrack.addItem ("Insert " + juce::String (i), i + 1);
        audioTrack.onChange = [this] { settings.nano.audioTrack = juce::jmax (0, audioTrack.getSelectedId() - 1); saveAll(); };
        audioTrack.setSize (200, 28);
        f.add ("Quelle", de ("„Full Spectrum“ nutzt in FL die Inserts 1–8 als 8 Spalten"), &audioTrack, 200);
        audioUseStopped.onClick = audioUsePlaying.onClick = [this] { storeAudioUse(); };
        f.add ("Bei Stop zeigen", {}, &audioUseStopped, 44);
        f.add ("Beim Spielen zeigen", de ("Solange keine Taste aktiv ist"), &audioUsePlaying, 44);

        auto& o = form.section ("Ohne FL (Audio-Eingang)", de ("Vorschau hier und – mit „Live auf der nano“ – auf dem Gerät, solange FL geschlossen ist."));
        cardTab[&o] = tabAudio;
        audioInputBox.onChange = [this]
        {
            settings.nano.audioInput = audioInputBox.getSelectedId() <= 1 ? juce::String() : audioInputBox.getText();
            saveAll();
            if (audioIn.isRunning()) startAudioInput();
        };
        audioInputBox.setSize (280, 28);
        o.add ("Eingang", de ("Systemton: BlackHole (Mac) oder Stereomix / VB-Cable (Windows) wählen"), &audioInputBox, 280);
        audioRunBtn.setButtonText (de ("Eingang starten"));
        audioRunBtn.onClick = [this] { if (audioIn.isRunning()) stopAudioInput(); else startAudioInput(); };
        o.add ("Audio", {}, &audioRunBtn, 160);
        audioMeter.page = this;
        o.addCustom (&audioMeter, 40);
        Ui::caption (audioStatus, 12.0f);
        o.addCustom (&audioStatus, 36);
        audioClock.owner = this;
        device.audioMask = [this] { return audioMaskNow; };
    }
    void refreshAudio()
    {
        auto& n = settings.nano;
        audioModeBar.setSelected (juce::jmax (0, Nano::Audio::modes().indexOf (n.audioMode)), false);
        const char* info[] = { "Kick Flash: bei jedem Schlag blitzen die oberen zwei Reihen.",
                               "Bass Pulse: Pegelanzeige über alle 8 Spalten, laut = alle drei Reihen.",
                               "Drop Mode: Pegel auf der unteren Reihe; nach einem leisen Break (1,5 s) und dem ersten Schlag 2 s Stroboskop.",
                               "Rave Strobe: bei jedem Schlag kurzes Stroboskop über alle LEDs.",
                               "Full Spectrum: 8 Frequenzbänder als 8 Spalten (in FL: Inserts 1–8).",
                               "Beat Sync: eine Spalte wandert mit jedem Schlag weiter, PLAY blinkt im Takt." };
        audioModeInfo.setText (de (info[juce::jlimit (0, 5, Nano::Audio::modes().indexOf (n.audioMode))]), juce::dontSendNotification);
        audioGain.setValue (n.audioGain, juce::dontSendNotification);
        audioTrack.setSelectedId (n.audioTrack + 1, juce::dontSendNotification);
        bool isAudio = n.chase.equalsIgnoreCase ("AUDIO");
        audioUseStopped.setToggleState (isAudio && n.chaseWhenStopped, juce::dontSendNotification);
        audioUsePlaying.setToggleState (isAudio && n.chaseWhenPlaying, juce::dontSendNotification);
        if (audioInputBox.getNumItems() == 0) refreshAudioInputs();
        audioRunBtn.setButtonText (audioIn.isRunning() ? de ("Eingang stoppen") : de ("Eingang starten"));
        if (! audioIn.isRunning() && audioStatus.getText().isEmpty())
            audioStatus.setText (de ("Eingang aus. In FL braucht es keinen Eingang – dort misst das Skript selbst."), juce::dontSendNotification);
    }
    void refreshAudioInputs()
    {
        audioInputBox.clear (juce::dontSendNotification);
        audioInputBox.addItem ("Standard-Eingang", 1);
        int id = 2;
        for (auto& nme : audioIn.deviceNames()) audioInputBox.addItem (nme, id++);
        audioInputBox.setSelectedId (1, juce::dontSendNotification);
        for (int i = 0; i < audioInputBox.getNumItems(); ++i)
            if (audioInputBox.getItemText (i) == settings.nano.audioInput) audioInputBox.setSelectedItemIndex (i, juce::dontSendNotification);
    }
    void storeAudioUse()
    {
        if (loading) return;
        auto& n = settings.nano;
        bool st = audioUseStopped.getToggleState(), pl = audioUsePlaying.getToggleState();
        if (st || pl) { n.chase = "AUDIO"; n.chaseWhenStopped = st; n.chaseWhenPlaying = pl; }
        else if (n.chase.equalsIgnoreCase ("AUDIO")) { n.chase = "GAMING"; n.chaseWhenStopped = true; n.chaseWhenPlaying = false; }
        saveAll(); refresh(); refreshAudio();
    }
    void setAudioUse (bool stopped, bool playing)
    {
        audioUseStopped.setToggleState (stopped, juce::dontSendNotification);
        audioUsePlaying.setToggleState (playing, juce::dontSendNotification);
        storeAudioUse();
    }
    void startAudioInput()
    {
        auto err = audioIn.start (settings.nano.audioInput);
        audioStatus.setText (err.isEmpty() ? de ("Läuft: ") + audioIn.currentName() : de ("Eingang nicht startbar: ") + err, juce::dontSendNotification);
        audioState = {};
        audioLastTick = juce::Time::getMillisecondCounterHiRes();
        if (audioIn.isRunning()) audioClock.startTimerHz (30);
        updateAudioDevice(); refreshAudio();
    }
    void stopAudioInput()
    {
        audioClock.stopTimer(); audioIn.stop(); audioMaskNow = 0;
        audioStatus.setText (de ("Eingang gestoppt."), juce::dontSendNotification);
        updateAudioDevice(); refreshAudio();
    }
    // Ein Schritt der Audio-Auswertung (vom Timer oder aus Tests mit eigenen Werten)
    void audioStep (double level, const double* bands, double dtMs)
    {
        audioLevel = level;
        audioMaskNow = Nano::Audio::update (audioState, settings.nano.audioMode, settings.nano.audioGain, level, bands, dtMs);
        audioMeter.repaint();
        if (currentTab() == tabAudio || settings.nano.chase.equalsIgnoreCase ("AUDIO")) device.repaint();
    }
    void updateAudioDevice()
    {
        if (currentTab() == tabAudio) device.showExternal ([this] { return audioMaskNow; });
    }
    Nano::Studio::Mask audioMask() const { return audioMaskNow; }
    bool audioRunning() const { return audioIn.isRunning(); }

    struct AudioClock : juce::Timer
    {
        NanoPage* owner = nullptr;
        void timerCallback() override
        {
            double now = juce::Time::getMillisecondCounterHiRes();
            double b[8]; owner->audioIn.getBands (b);
            owner->audioStep (owner->audioIn.getLevel(), b, now - owner->audioLastTick);
            owner->audioLastTick = now;
        }
    };
    struct AudioMeter : juce::Component
    {
        NanoPage* page = nullptr;
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().reduced (0, 6);
            g.setColour (Theme::control.darker (0.3f)); g.fillRoundedRectangle (r, 6.0f);
            double lv = juce::jlimit (0.0, 1.0, page->audioLevel * page->settings.nano.audioGain);
            g.setColour (lv > 0.85 ? juce::Colour (0xffff453a) : lv > 0.5 ? juce::Colour (0xffff9f0a) : juce::Colour (0xff30d158));
            g.fillRoundedRectangle (r.withWidth ((float) (r.getWidth() * lv)), 6.0f);
            g.setColour (Theme::chrome); g.setFont (juce::FontOptions (11.5f));
            g.drawText (de ("Pegel"), r.reduced (8, 0), juce::Justification::centredLeft);
        }
    };


    // ================================================================== MIDI-Manager
    void buildDiagnose()
    {
        auto& d = form.section (de ("Läuft alles?"), de ("Klappt etwas nicht, schick einen Screenshot von dieser Seite."));
        cardTab[&d] = tabMidi;
        Ui::caption (diagLabel, 12.5f);
        diagLabel.setJustificationType (juce::Justification::topLeft);
        d.addCustom (&diagLabel, 170);
        diagBtn.setButtonText (de ("Neu prüfen"));
        diagBtn.onClick = [this] { refreshDiagnose(); };
        d.add ({}, {}, &diagBtn, 160);
        ledTestBtn.setButtonText (de ("LED-Test"));
        ledTestBtn.setTooltip (de ("Lässt alle LEDs der angeschlossenen nano(s) nacheinander aufleuchten – unabhängig von FL und Samples."));
        ledTestBtn.onClick = [this] { startLedTest(); };
        d.add ({}, {}, &ledTestBtn, 160);
    }
    void buildMidi()
    {
        auto& p = form.section ("Profile", de ("Fertige Belegungen für Fader, Drehregler und Tasten. Licht und Lichtshow bleiben, wie sie sind."));
        cardTab[&p] = tabMidiOld;
        for (int i = 0; i < (int) Nano::Midi::profiles().size(); ++i)
        {
            auto* b = profileBtns.add (new juce::TextButton (de ("Anwenden")));
            b->onClick = [this, i] { applyMidiProfile (i); };
            auto& pr = Nano::Midi::profiles()[(size_t) i];
            p.add (pr.name, de (pr.description), b, 120);
        }
        auto& m = form.section ("Fader & Drehregler", de ("Ohne „Link to controller“: das Skript stellt Lautstärke/Panorama direkt ein."));
        cardTab[&m] = tabMidiOld;
        for (int i = 0; i < 8; ++i) ccControlBox.addItem ("Fader " + juce::String (i + 1), i + 1);
        for (int i = 0; i < 8; ++i) ccControlBox.addItem (de ("Drehregler ") + juce::String (i + 1), 9 + i);
        ccControlBox.setSelectedId (1, juce::dontSendNotification);
        ccControlBox.onChange = [this] { refreshMidi(); };
        ccControlBox.setSize (200, 28);
        m.add ("Bedienelement", de ("Oder „Lernen“ drücken und den Regler an der nano bewegen"), &ccControlBox, 200);
        ccLearnBtn.setButtonText (de ("Lernen"));
        ccLearnBtn.setClickingTogglesState (true);
        ccLearnBtn.onClick = [this]
        {
            if (ccLearnBtn.getToggleState() && ! midiMon.isOpen()) openMidiMonitor();
            midiStatus.setText (ccLearnBtn.getToggleState() ? de ("Lernen: bewege einen Fader oder Drehregler an der nano …") : juce::String(), juce::dontSendNotification);
        };
        m.add ("MIDI Learn", {}, &ccLearnBtn, 120);
        ccFnBox.addItemList ({ "Link to controller (FL)", de ("Mixer-Lautstärke"), "Mixer-Panorama", de ("Kanal-Lautstärke"), "Kanal-Panorama" }, 1);
        ccFnBox.onChange = [this] { storeCcFunction(); };
        ccFnBox.setSize (220, 28);
        m.add ("Funktion", {}, &ccFnBox, 220);
        ccNumber.setRange (0, 125, 1); ccNumber.setSliderStyle (juce::Slider::IncDecButtons); ccNumber.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 60, 26);
        ccNumber.onValueChange = [this] { storeCcFunction(); };
        ccNumber.setSize (140, 28);
        m.add ("Insert / Kanal", de ("Insert 0 = Master"), &ccNumber, 140);
        Ui::caption (ccSummary, 11.5f);
        ccSummary.setJustificationType (juce::Justification::topLeft);
        m.addCustom (&ccSummary, 150);

        auto& mo = form.section ("MIDI-Monitor", de ("Zeigt, was die nano sendet. Unter Windows nur, solange FL geschlossen ist."));
        cardTab[&mo] = tabMidiOld;
        midiInputBox.setSize (260, 28);
        mo.add ("Eingang", {}, &midiInputBox, 260);
        midiRunBtn.setButtonText (de ("Monitor starten"));
        midiRunBtn.onClick = [this] { if (midiMon.isOpen()) { midiMon.close(); refreshMidi(); } else openMidiMonitor(); };
        midiClearBtn.setButtonText (de ("Leeren"));
        midiClearBtn.onClick = [this] { midiMon.clear(); refreshMidiLog(); };
        mo.add ("Monitor", {}, &midiRunBtn, 160);
        mo.add ({}, {}, &midiClearBtn, 160);
        midiLog.setMultiLine (true); midiLog.setReadOnly (true);
        midiLog.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::plain));
        mo.addCustom (&midiLog, 180);
        Ui::caption (midiStatus, 12.0f);
        mo.addCustom (&midiStatus, 30);
        midiMon.onMessages = [this] { refreshMidiLog(); };
        midiMon.onMessage = [this] (const juce::MidiMessage& msg) { midiLearn (msg); };
    }
    void applyMidiProfile (int i)
    {
        Nano::Midi::applyProfile (settings.nano, i);
        saveAll(); refresh(); refreshMidi();
        midiStatus.setText (de ("Profil „") + Nano::Midi::profiles()[(size_t) i].name + de ("“ angewendet."), juce::dontSendNotification);
    }
    juce::StringArray& ccList (int id) { return id <= 8 ? settings.nano.fnFader : settings.nano.fnKnob; }
    int ccIndex() const { int id = ccControlBox.getSelectedId(); return (id - 1) % 8; }
    void storeCcFunction()
    {
        if (midiLoading) return;
        const char* kinds[] = { "LINK", "MXVOL", "MXPAN", "CHVOL", "CHPAN" };
        int k = juce::jlimit (0, 4, ccFnBox.getSelectedId() - 1);
        int n = (int) ccNumber.getValue();
        if (k >= 3) n = juce::jmax (1, n);
        auto code = k == 0 ? juce::String ("LINK") : juce::String (kinds[k]) + ":" + juce::String (n);
        ccList (ccControlBox.getSelectedId()).set (ccIndex(), code);
        saveAll(); refreshMidi();
    }
    void setCcFunction (int control, const juce::String& code)      // control 0-7 Fader, 8-15 Regler
    {
        ccControlBox.setSelectedId (control + 1, juce::dontSendNotification);
        (control < 8 ? settings.nano.fnFader : settings.nano.fnKnob).set (control % 8, code);
        saveAll(); refreshMidi();
    }
    void midiLearn (const juce::MidiMessage& msg)
    {
        if (! ccLearnBtn.getToggleState() || ! msg.isController()) return;
        auto c = Nano::Midi::controlFor (msg.getChannel(), msg.getControllerNumber());
        if (c.kind != 0 && c.kind != 1) return;
        ccControlBox.setSelectedId (c.kind * 8 + c.index + 1, juce::dontSendNotification);
        ccLearnBtn.setToggleState (false, juce::dontSendNotification);
        midiStatus.setText (de ("Gelernt: ") + c.name, juce::dontSendNotification);
        refreshMidi();
    }
    void openMidiMonitor()
    {
        auto devs = Nano::Midi::Monitor::inputs();
        int idx = midiInputBox.getSelectedItemIndex();
        if (idx < 0 || idx >= devs.size()) idx = Nano::Midi::Monitor::nanoIndex (devs);
        if (idx < 0) { midiStatus.setText (de ("Kein MIDI-Eingang gefunden."), juce::dontSendNotification); return; }
        auto err = midiMon.open (devs[idx]);
        midiStatus.setText (err.isEmpty() ? de ("Monitor läuft: ") + devs[idx].name : err, juce::dontSendNotification);
        refreshMidi();
    }
    void refreshMidiLog()
    {
        juce::String t;
        auto e = midiMon.entries();
        for (size_t i = e.size() > 60 ? e.size() - 60 : 0; i < e.size(); ++i) t << Nano::Midi::describe (e[i].msg) << "\n";
        midiLog.setText (t, false);
        midiLog.moveCaretToEnd();
    }
    void refreshMidi()
    {
        midiLoading = true;
        auto code = ccList (ccControlBox.getSelectedId())[ccIndex()];
        auto kind = code.upToFirstOccurrenceOf (":", false, false);
        int k = kind == "MXVOL" ? 2 : kind == "MXPAN" ? 3 : kind == "CHVOL" ? 4 : kind == "CHPAN" ? 5 : 1;
        ccFnBox.setSelectedId (k, juce::dontSendNotification);
        ccNumber.setValue (code.fromFirstOccurrenceOf (":", false, false).getIntValue(), juce::dontSendNotification);
        ccNumber.setEnabled (k != 1);
        juce::String sum;
        for (int i = 0; i < 8; ++i)
            sum << "Fader " << (i + 1) << ": " << Nano::Midi::ccFunctionLabel (settings.nano.fnFader[i]) << "      "
                << de ("Drehregler ") << (i + 1) << ": " << Nano::Midi::ccFunctionLabel (settings.nano.fnKnob[i]) << "\n";
        ccSummary.setText (sum, juce::dontSendNotification);
        auto devs = Nano::Midi::Monitor::inputs();
        auto sel = midiInputBox.getText();
        midiInputBox.clear (juce::dontSendNotification);
        for (int i = 0; i < devs.size(); ++i) midiInputBox.addItem (devs[i].name, i + 1);
        int pick = -1;
        for (int i = 0; i < devs.size(); ++i) if (devs[i].name == sel) pick = i;
        if (pick < 0) pick = Nano::Midi::Monitor::nanoIndex (devs);
        if (pick >= 0) midiInputBox.setSelectedItemIndex (pick, juce::dontSendNotification);
        midiRunBtn.setButtonText (midiMon.isOpen() ? de ("Monitor stoppen") : de ("Monitor starten"));
        midiLoading = false;
        refreshDiagnose();
    }
    // Manueller LED-Test: nutzt die Live-Verbindung (Geraete-Anfrage, LED-Modus, alle nanos). Unter Windows nur,
    // solange FL geschlossen ist - dann gehoert der Anschluss FL.
    void startLedTest()
    {
        if (Platform::findFL().running)
        {
            ledTestResult = de ("LED-Test: FL läuft – dort steuert das Skript die LEDs. Für den Test FL schließen.");
            refreshDiagnose();
            return;
        }
        ledTestStart = juce::Time::getMillisecondCounterHiRes();
        ledTestUntil = ledTestStart + 4000.0;
        live.setActive (true);
        ledTestResult = de ("LED-Test läuft …");
        refreshDiagnose();
        juce::Timer::callAfterDelay (4300, [safe = juce::Component::SafePointer<NanoPage> (this)]
        {
            if (safe == nullptr) return;
            auto st = safe->live.getStatus();
            safe->ledTestResult = st == NanoLive::Status::connected
                ? de ("LED-Test: Gerät hat geantwortet, die LEDs sind einmal durchgelaufen. Leuchtete nichts, KORG KONTROL Editor schließen und Kabel neu stecken.")
                : de ("LED-Test fehlgeschlagen: ") + safe->live.statusText();
            safe->updateLive();
            safe->refreshDiagnose();
        });
    }

    void refreshDiagnose()
    {
        juce::String t;
        for (auto& c : Nano::Midi::diagnose (settings.nano, live.getStatus() != NanoLive::Status::off))
            t << (c.level == 0 ? juce::String::fromUTF8 ("✓  ") : c.level == 1 ? juce::String::fromUTF8 ("•  ") : juce::String::fromUTF8 ("✗  ")) << de (c.title) << ": " << c.detail << "\n";
        if (ledTestResult.isNotEmpty()) t << ledTestResult << "\n";
        diagLabel.setText (t, juce::dontSendNotification);
    }
    Nano::Midi::Monitor& midiMonitor() { return midiMon; }
    juce::String ccSummaryText() const { return ccSummary.getText(); }
    juce::String diagnoseText() const { return diagLabel.getText(); }
    int ccSelected() const { return ccControlBox.getSelectedId() - 1; }
    void setLearn (bool on) { ccLearnBtn.setToggleState (on, juce::dontSendNotification); }

    // ================================================================== Presets
    void buildPresets()
    {
        auto& pc = form.section ("Presets", de ("Komplette nano-Einstellung: Tasten, Licht, Lichtshows und Lichtstudio. Teilen als JSON-Datei."));
        cardTab[&pc] = tabPresets;
        presetList.setModel (this);
        presetList.setRowHeight (34);
        presetList.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        presetList.setOutlineThickness (0);
        pc.addCustom (&presetList, 210);
        presetActions.addAndMakeVisible (loadPresetBtn); presetActions.addAndMakeVisible (overwritePresetBtn);
        presetActions.addAndMakeVisible (renamePresetBtn); presetActions.addAndMakeVisible (dupPresetBtn); presetActions.addAndMakeVisible (deletePresetBtn);
        loadPresetBtn.setButtonText ("Laden"); overwritePresetBtn.setButtonText (de ("Überschreiben"));
        renamePresetBtn.setButtonText ("Umbenennen"); dupPresetBtn.setButtonText ("Duplizieren"); deletePresetBtn.setButtonText (de ("Löschen"));
        loadPresetBtn.getProperties().set ("hot", true);
        presetActions.setSize (560, 30);
        presetActions.onResize = [this] { NanoUi::spread (presetActions.getLocalBounds(), { &loadPresetBtn, &overwritePresetBtn, &renamePresetBtn, &dupPresetBtn, &deletePresetBtn }, 6); };
        pc.addCustom (&presetActions, 50);
        newPresetBtn.setButtonText (de ("Aktuellen Stand speichern …"));
        pc.add ("Neues Preset", de ("Speichert, was gerade eingestellt ist."), &newPresetBtn, 240);
        ioHolder.addAndMakeVisible (importBtn); ioHolder.addAndMakeVisible (exportBtn);
        importBtn.setButtonText (de ("Importieren …")); exportBtn.setButtonText (de ("Exportieren …"));
        ioHolder.setSize (300, 30);
        ioHolder.onResize = [this] { NanoUi::spread (ioHolder.getLocalBounds(), { &importBtn, &exportBtn }); };
        presetIoRow = pc.add ("JSON-Datei", de ("Presets mit anderen tauschen. Importierte Dateien werden vorher geprüft."), &ioHolder, 300);

        newPresetBtn.onClick = [this] { askText (de ("Preset speichern"), "Name", de ("Mein nano-Setup"), [this] (juce::String n) { saveNewPreset (n); }); };
        loadPresetBtn.onClick = [this] { if (auto f = selectedPreset(); f.existsAsFile()) loadPreset (f); };
        overwritePresetBtn.onClick = [this]
        {
            auto f = selectedPreset();
            if (! f.existsAsFile()) return;
            confirm (de ("Preset überschreiben?"), de ("„") + presetName (f) + de ("“ wird durch den aktuellen Stand ersetzt."), [this, f] { overwritePreset (f); });
        };
        renamePresetBtn.onClick = [this]
        {
            auto f = selectedPreset();
            if (! f.existsAsFile()) return;
            askText ("Umbenennen", "Neuer Name", presetName (f), [this, f] (juce::String n) { renamePreset (f, n); });
        };
        dupPresetBtn.onClick = [this] { if (auto f = selectedPreset(); f.existsAsFile()) duplicatePreset (f); };
        deletePresetBtn.onClick = [this]
        {
            auto f = selectedPreset();
            if (! f.existsAsFile()) return;
            confirm (de ("Preset löschen?"), de ("„") + presetName (f) + de ("“ kommt in den Papierkorb."), [this, f] { deletePreset (f); });
        };
        importBtn.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Preset importieren", juce::File::getSpecialLocation (juce::File::userDesktopDirectory), "*.json");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) importPreset (fc.getResult()); });
        };
        exportBtn.onClick = [this]
        {
            auto f = selectedPreset();
            if (! f.existsAsFile()) { presetIoRow->setDescription (de ("Erst ein Preset in der Liste auswählen.")); relayout(); return; }
            chooser = std::make_unique<juce::FileChooser> ("Preset exportieren", juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (f.getFileName()), "*.json");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [this, f] (const juce::FileChooser& fc) { if (fc.getResult() != juce::File()) exportPreset (f, fc.getResult().withFileExtension ("json")); });
        };
    }

    // ---------- Preset-Aktionen (auch fuer die Tests direkt aufrufbar)
    juce::File presetFolder() const { return presetDir != juce::File() ? presetDir : Nano::Presets::folder(); }
    void setPresetFolderForTests (const juce::File& d) { presetDir = d; refreshPresetList(); }
    const std::vector<Nano::Presets::Entry>& presets() const { return presetEntries; }
    juce::String presetMessage() const { return lastPresetMessage; }

    juce::File saveNewPreset (const juce::String& name)
    {
        auto f = Nano::Presets::save (name.isNotEmpty() ? name : "Preset", settings.nano, JUCE_APPLICATION_VERSION_STRING, presetFolder());
        setActivePreset (f.existsAsFile() ? presetName (f) : juce::String());
        presetMsg (f.existsAsFile() ? de ("Gespeichert: ") + presetName (f) : de ("Speichern fehlgeschlagen."));
        refreshPresetList (f);
        return f;
    }
    bool loadPreset (const juce::File& f)
    {
        auto p = Nano::Presets::parse (f.loadFileAsString());
        if (! p.ok) { presetMsg (de ("Preset ist ungültig: ") + p.errors.joinIntoString ("; ")); return false; }
        settings.nano = p.settings;
        saveAll();
        setActivePreset (p.name);
        refresh();
        presetMsg (de ("Geladen: ") + p.name + (p.warnings.isEmpty() ? juce::String() : "  (" + p.warnings.joinIntoString ("; ") + ")"));
        return true;
    }
    void overwritePreset (const juce::File& f)
    {
        bool ok = Nano::Presets::overwrite (f, presetName (f), settings.nano, JUCE_APPLICATION_VERSION_STRING);
        presetMsg (ok ? de ("Überschrieben: ") + presetName (f) : de ("Überschreiben fehlgeschlagen."));
        refreshPresetList (f);
    }
    void renamePreset (juce::File f, const juce::String& n)
    {
        bool wasActive = presetName (f) == settings.file->getValue ("nano.preset");
        auto r = Nano::Presets::rename (f, n, JUCE_APPLICATION_VERSION_STRING);
        if (r.wasOk() && wasActive) setActivePreset (presetName (f));
        presetMsg (r.wasOk() ? de ("Umbenannt in ") + presetName (f) : r.getErrorMessage());
        refreshPresetList (f);
    }
    void duplicatePreset (const juce::File& f)
    {
        auto d = Nano::Presets::duplicate (f, JUCE_APPLICATION_VERSION_STRING);
        presetMsg (d.existsAsFile() ? de ("Kopie angelegt: ") + presetName (d) : de ("Duplizieren fehlgeschlagen."));
        refreshPresetList (d);
    }
    void deletePreset (const juce::File& f)
    {
        auto name = presetName (f);
        bool ok = Nano::Presets::remove (f);
        if (ok && name == settings.file->getValue ("nano.preset")) setActivePreset ({});
        presetMsg (ok ? de ("Gelöscht: ") + name : de ("Löschen fehlgeschlagen."));
        refreshPresetList();
    }
    bool importPreset (const juce::File& src)
    {
        juce::File imported; juce::StringArray warnings;
        auto r = Nano::Presets::importFrom (src, JUCE_APPLICATION_VERSION_STRING, imported, warnings, presetFolder());
        presetMsg (r.wasOk() ? de ("Importiert: ") + presetName (imported) + (warnings.isEmpty() ? juce::String() : "  (" + warnings.joinIntoString ("; ") + ")")
                             : de ("Import abgelehnt: ") + r.getErrorMessage().replace ("\n", "; "));
        refreshPresetList (imported);
        return r.wasOk();
    }
    bool exportPreset (const juce::File& f, const juce::File& dest)
    {
        auto r = Nano::Presets::exportTo (f, dest);
        presetMsg (r.wasOk() ? de ("Exportiert nach ") + dest.getFullPathName() : r.getErrorMessage());
        return r.wasOk();
    }

    // ListBoxModel
    int getNumRows() override { return (int) presetEntries.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (row < 0 || row >= (int) presetEntries.size()) return;
        auto& e = presetEntries[(size_t) row];
        if (selected) { g.setColour (Theme::red.withAlpha (0.22f)); g.fillRoundedRectangle (0.0f, 1.0f, (float) w, (float) h - 2.0f, 8.0f); }
        bool active = e.name == settings.file->getValue ("nano.preset");
        g.setColour (Theme::chrome);
        g.setFont (juce::FontOptions (13.5f, active ? juce::Font::bold : juce::Font::plain));
        g.drawText (e.name + (active ? de ("  ·  aktiv") : juce::String()), 12, 0, w - 180, h, juce::Justification::centredLeft, true);
        g.setColour (Theme::dim);
        g.setFont (juce::FontOptions (11.5f));
        g.drawText (e.modified.formatted ("%d.%m.%Y %H:%M"), w - 170, 0, 158, h, juce::Justification::centredRight);
    }
    void selectedRowsChanged (int) override { updatePresetButtons(); }
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override
    {
        if (row >= 0 && row < (int) presetEntries.size()) loadPreset (presetEntries[(size_t) row].file);
    }

    void refreshPresetList (const juce::File& select = {})
    {
        presetEntries = Nano::Presets::list (presetFolder());
        presetList.updateContent();
        int idx = -1;
        for (int i = 0; i < (int) presetEntries.size(); ++i) if (presetEntries[(size_t) i].file == select) idx = i;
        if (idx >= 0) presetList.selectRow (idx);
        else if (presetList.getSelectedRow() >= (int) presetEntries.size()) presetList.deselectAllRows();
        presetList.repaint();
        updatePresetButtons();
    }
    void updatePresetButtons()
    {
        bool has = selectedPreset().existsAsFile();
        for (auto* b : { &loadPresetBtn, &overwritePresetBtn, &renamePresetBtn, &dupPresetBtn, &deletePresetBtn }) b->setEnabled (has);
        exportBtn.setEnabled (has);
    }
    juce::File selectedPreset() const
    {
        int r = presetList.getSelectedRow();
        return r >= 0 && r < (int) presetEntries.size() ? presetEntries[(size_t) r].file : juce::File();
    }
    static juce::String presetName (const juce::File& f)
    {
        auto p = Nano::Presets::parse (f.loadFileAsString());
        return p.ok ? p.name : f.getFileNameWithoutExtension();
    }
    void setActivePreset (const juce::String& n) { settings.file->setValue ("nano.preset", n); settings.file->saveIfNeeded(); }
    void presetMsg (const juce::String& m)
    {
        lastPresetMessage = m;
        status.setText (m, juce::dontSendNotification);
    }

    // ---------- kleine Dialoge (nicht blockierend)
    void askText (const juce::String& title, const juce::String& label, const juce::String& initial, std::function<void (juce::String)> done)
    {
        auto* w = new juce::AlertWindow (Lang::tr (title), {}, juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", initial, Lang::tr (label));
        w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton (de ("Abbrechen"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        Motion::MenuGrow::pop (*w); w->enterModalState (true, juce::ModalCallbackFunction::create ([w, done] (int r)
        {
            if (r == 1) done (w->getTextEditorContents ("name").trim());
        }), true);
    }
    void confirm (const juce::String& title, const juce::String& text, std::function<void()> yes)
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, Lang::tr (title), text, "OK", Lang::tr (de ("Abbrechen")), this,
                                            juce::ModalCallbackFunction::create ([yes] (int r) { if (r == 1) yes(); }));
    }

    void reload() { refresh(); }

    // FL startet: Live-Vorschau und Monitor geben den MIDI-Anschluss frei (unter Windows kann ihn nur EIN Programm nutzen)
    void releaseMidi()
    {
        live.setActive (false);
        juce::Timer::callAfterDelay (15000, [safe = juce::Component::SafePointer<NanoPage> (this)] { if (safe != nullptr) safe->updateLive(); });      // FL laeuft dann: Vorschau geht ueber das Skript weiter
        if (midiMon.isOpen()) { midiMon.close(); refreshMidi(); }
    }
    void visibilityChanged() override { updateLive(); updateSampleTimer(); }
    void parentHierarchyChanged() override { updateLive(); updateSampleTimer(); }

    void updateLive()
    {
        bool shouldRun = settings.nanoLive && isShowing();
        live.setActive (shouldRun);
        liveSwitch.setToggleState (settings.nanoLive, juce::dontSendNotification);
        showLiveState(); previewOwn();
    }

    void showLiveState()
    {
        using S = NanoLive::Status; const auto st = live.getStatus();
        liveInfo.setText (! settings.nanoLive ? de ("Aus") : st == S::connected ? de ("Verbunden") : st == S::paused ? de ("FL ist offen: Licht kommt über FL") : st == S::searching ? de ("Suche nanoKONTROL2 …") : st == S::notFound ? de ("Keine nano gefunden") : juce::String(), juce::dontSendNotification);
        liveInfo.setColour (juce::Label::textColourId, settings.nanoLive && (st == S::connected || st == S::paused) ? juce::Colour (0xff30d158) : Theme::dim);
    }

    void resized() override
    {
        { auto r = getLocalBounds().withTrimmedRight (150).removeFromTop (76); /* rechts daneben haengt der Becher */ liveSwitch.setBounds (r.getRight() - 44, 24, 44, 28); liveTitle.setBounds (r.getRight() - 50 - 200, 24, 200, 28); liveInfo.setBounds (r.getRight() - 230, 55, 230, 18); }
        device.setBounds (getLocalBounds().withTrimmedTop (84).withHeight (deviceHeight).reduced (32, 0));
        tabs.setBounds (36, 84 + deviceHeight + 8, juce::jmin (520, getWidth() - 58), 32);
        Ui::Page::resized();
    }

private:
    static constexpr int deviceHeight = 230;
    static constexpr int tabBarH = 50;

    juce::Rectangle<int> contentArea() const override
    {
        return getLocalBounds().withTrimmedTop (84 + deviceHeight + 10 + tabBarH).withTrimmedLeft (36).withTrimmedRight (22).withTrimmedBottom (30);
    }

    struct ModeItem { const char* code; const char* label; bool hasDivision; bool transportOnly; };
    static constexpr ModeItem modeItems[] = {
        { "S", "Mit dem Sample", true,  false },
        { "B", "Blinkt im Takt",                       true,  false },
        { "D", "Kurzer Blitz im Takt",                 true,  false },
        { "A", "An / Aus per Tastendruck",             false, false },
        { "C", "Immer an",                             false, false },
        { "E", "Immer aus",                            false, false },
        { "F", "Langsam auf- und abblenden",           false, false },
        { "W", "Welle",                                false, false },
        { "L", "Abblenden und Welle im Wechsel",       false, false },
        { "T", "Leuchtet bei Play / Aufnahme",         false, true  },
    };
    static constexpr const char* divCodes[] = { "1/1", "1/2", "1/4", "1/8", "1/16", "2x1/4" };

    static juce::String buttonName (int i) { return NanoDevice::buttonName (i); }

    // Funktionen einer Taste (Code wie im Skript; numbered: 1 = Kanal 1-999, 2 = Mixer-Spur 0-125)
    struct FnItem { const char* code; const char* label; int numbered; };
    static constexpr FnItem fnItems[] = {
        { "LINK",     "Wie in FL verknüpft (Standard)", 0 },
        { "CHMUTE",   "Kanal stumm schalten",           1 },
        { "CHSOLO",   "Kanal solo",                     1 },
        { "MXMUTE",   "Mixer-Spur stumm schalten",      2 },
        { "MXSOLO",   "Mixer-Spur solo",                2 },
        { "PLAY",     "Play / Pause",                   0 },
        { "STOP",     "Stop",                           0 },
        { "REC",      "Aufnahme an/aus",                0 },
        { "PAT+",     "Nächstes Pattern",               0 },
        { "PAT-",     "Vorheriges Pattern",             0 },
        { "LOOPMODE", "Song / Pattern umschalten",      0 },
        { "METRO",    "Metronom an/aus",                0 },
        { "TOSTART",  "Zum Anfang springen",            0 },
        { "UNDO",     "Rückgängig",                     0 },
        { "NONE",     "Nichts",                         0 },
    };

    // Kurztext fuer die Beschriftung unter dem Geraet, z. B. "Kanal 3 stumm schalten"
    juce::String functionText (int i)
    {
        if (i < 0) return {};
        if (settings.nano.patternMode && (i == 30 || i == 31))
            return Lang::tr (i == 30 ? de ("Vorheriges Pattern") : de ("Nächstes Pattern"));
        auto fn = *settings.nano.function (i);
        auto code = fn.upToFirstOccurrenceOf (":", false, false).toUpperCase();
        for (auto& f : fnItems)
            if (code == f.code)
            {
                auto text = Lang::tr (de (f.label));
                if (f.numbered) text << " " << fn.fromFirstOccurrenceOf (":", false, false);
                return text;
            }
        return Lang::tr (de (fnItems[0].label));
    }

    juce::String& modeRef (int i)
    {
        auto& n = settings.nano;
        if (i < 8) return n.solo.getReference (i);
        if (i < 16) return n.mute.getReference (i - 8);
        if (i < 24) return n.rec.getReference (i - 16);
        return *n.transport (i - 24);
    }

    void refreshButton()
    {
        loading = true;
        int i = device.getSelected();
        bool hasLed = i < 30;
        modeRow->setVisible (hasLed);
        applyRow->setVisible (false);
        updateSampleKey();
        // Funktion
        auto fn = *settings.nano.function (i);
        auto fnCode = fn.upToFirstOccurrenceOf (":", false, false).toUpperCase();
        int fid = 1;
        for (int k = 0; k < (int) std::size (fnItems); ++k) if (fnCode == fnItems[k].code) fid = k + 1;
        fnBox.setSelectedId (fid, juce::dontSendNotification);
        auto& fi = fnItems[fid - 1];
        numRow->setVisible (fi.numbered != 0);
        fnNumber.setRange (fi.numbered == 2 ? 0 : 1, fi.numbered == 2 ? 125 : 999);
        fnNumber.setValue (fn.fromFirstOccurrenceOf (":", false, false).getIntValue(), false);
        numRow->titleLabel.setText (fi.numbered == 2 ? de ("Welche Mixer-Spur?") : de ("Welcher Kanal?"), juce::dontSendNotification);
        numRow->setDescription (fi.numbered == 2 ? de ("0 = Master, 1 = erste Spur") : de ("Nummer im Channel Rack (1 = erster Kanal)"));
        bool patternTaken = settings.nano.patternMode && (i == 30 || i == 31);
        fnBox.setEnabled (! patternTaken);
        fnRow->setDescription (patternTaken ? de ("Belegt vom Pattern-Modus: ") + (i == 30 ? de ("vorheriges Pattern.") : de ("nächstes Pattern."))
                               : fid == 1 ? de ("Standard: so, wie du die Taste in FL verknüpft hast (Rechtsklick → Link to controller).")
                                          : de ("Gilt sofort, auch wenn FL gerade offen ist."));
        form.setSectionTitle (*keyCard, Lang::tr ("Taste") + " " + buttonName (i), de ("Tippe oben auf eine andere Taste, um sie einzustellen."));
        patternMode.setToggleState (settings.nano.patternMode, juce::dontSendNotification);
        if (! hasLed)
        {
            divRow->setVisible (false);
            rowBtn.setButtonText ("Alle ohne LED");
            loading = false;
            relayout();
            return;
        }
        bool transport = i >= 24, canT = i == 28 || i == 29;
        auto value = modeRef (i);
        auto code = value.upToFirstOccurrenceOf (":", false, false).toUpperCase();
        auto div = value.fromFirstOccurrenceOf (":", false, false);
        for (int k = 0; k < (int) std::size (modeItems); ++k)
        {
            // nur das Wichtigste anbieten; ein frueher gewaehltes anderes Licht bleibt waehlbar
            juce::String c (modeItems[k].code);
            if (k == 0) mode.clear (juce::dontSendNotification);
            if (juce::String ("SBCE").contains (c) || c == code || (c == "T" && canT)) mode.addItem (de (modeItems[k].label), k + 1);
        }
        int id = 1;
        for (int k = 0; k < (int) std::size (modeItems); ++k) if (code == modeItems[k].code) id = k + 1;
        mode.setSelectedId (id, juce::dontSendNotification);
        int d = 3;
        for (int k = 0; k < 6; ++k) if (div == divCodes[k]) d = k + 1;
        division.setSelectedId (d, juce::dontSendNotification);
        divRow->setVisible (false);
        rowBtn.setButtonText (transport ? "Alle Transport" : "Ganze Reihe");
        keyTitle = "Taste " + buttonName (i);
        modeRow->titleLabel.setText ("Licht", juce::dontSendNotification);
        loading = false;
        relayout();
    }

    void refresh()
    {
        loading = true;
        auto& n = settings.nano;
        auto c = n.chase.toUpperCase();
        syncOwn(); fillChase();
        chase.setSelectedId (chaseIdNow(), juce::dontSendNotification);
        fxSpeed.setValue (n.fxSpeed, juce::dontSendNotification); fxSwap.setToggleState (n.fxSwap, juce::dontSendNotification);
        text.setText (n.text, false);
        introText.setText (n.introText, false);
        intro.setToggleState (n.intro, juce::dontSendNotification);
        outro.setToggleState (n.outro, juce::dontSendNotification);
        introMode.setSelectedId (juce::jmax (0, Nano::Settings::introModes().indexOf (n.introMode)) + 1, juce::dontSendNotification);
        outroMode.setSelectedId (juce::jmax (0, Nano::Settings::outroModes().indexOf (n.outroMode)) + 1, juce::dontSendNotification);
        introSec.setValue (n.introSeconds, juce::dontSendNotification);
        outroSec.setValue (n.outroSeconds, juce::dontSendNotification);
        autoChannels.setToggleState (n.autoChannels, juce::dontSendNotification);
        bool flagValues[] = { n.chaseWhenStopped, n.chaseWhenPlaying, n.stoppedLit, n.smooth, n.autoSetup };
        for (int i = 0; i < 5; ++i) toggles[i]->setToggleState (flagValues[i], juce::dontSendNotification);
        double values[] = { (double) n.ledEarlyMs, (double) n.fadeBeats, (double) n.gamingBeats, (double) n.eyeSeconds, n.chaseBeats };
        for (int i = 0; i < 5; ++i) sliders[i]->setValue (values[i], juce::dontSendNotification);
        textRow->setVisible (chase.getSelectedId() == 2); updateFxRows();
        updateShowRows();
        for (int i = 0; i < advancedRows.size(); ++i) advancedRows[i]->setVisible (i == 5 || i == advancedRows.size() - 1);    // nur "LEDs frueher" und Zuruecksetzen
        sampleShow.setToggleState (n.sampleShow, juce::dontSendNotification);
        loading = false;
        refreshButton();
        updateStatus();
    }

    void storeButton()
    {
        if (loading) return;
        auto& item = modeItems[juce::jlimit (0, (int) std::size (modeItems) - 1, mode.getSelectedId() - 1)];
        juce::String v = item.code;
        int d = juce::jlimit (1, 6, division.getSelectedId());
        if (item.hasDivision && d != 3) v << ":" << divCodes[d - 1];
        modeRef (device.getSelected()) = v;
        device.showButton (device.getSelected());
        saveAll();
        refreshButton();
    }

    void applyTo (bool rowOnly)
    {
        int i = device.getSelected();
        // Funktion uebertragen: bei Kanal-/Mixer-Nummern zaehlt die Nummer mit der Spalte weiter
        auto fn = *settings.nano.function (i);
        auto fnCode = fn.upToFirstOccurrenceOf (":", false, false);
        int fnNum = fn.fromFirstOccurrenceOf (":", false, false).getIntValue();
        bool numbered = fn.containsChar (':');
        for (int k = 0; k < 35; ++k)
        {
            bool sameGroup = i >= 30 ? k >= 30 : (i >= 24 ? (k >= 24 && k < 30) : (k < 24 && k / 8 == i / 8));
            if (rowOnly && ! sameGroup) continue;
            if (numbered && k >= 24) continue;                          // Kanal-Nummern nur fuer S/M/R
            *settings.nano.function (k) = numbered ? fnCode + ":" + juce::String (juce::jmax (0, fnNum + (k % 8) - (i % 8))) : fn;
        }
        if (i >= 30) { saveAll(); refreshButton(); status.setText (de ("Funktion übernommen."), juce::dontSendNotification); return; }
        auto v = modeRef (i);
        bool vIsTransportOnly = v.startsWithIgnoreCase ("T");
        for (int k = 0; k < 30; ++k)
        {
            bool sameRow = (i >= 24) ? k >= 24 : (k < 24 && k / 8 == i / 8);
            if (rowOnly && ! sameRow) continue;
            if (vIsTransportOnly && ! (k == 28 || k == 29)) continue;
            modeRef (k) = v;
        }
        saveAll();
        device.showButton (i);
        status.setText (rowOnly ? de ("Für die ganze Reihe übernommen.") : de ("Für alle Tasten übernommen."), juce::dontSendNotification);
    }

    void store()
    {
        if (loading) return;
        auto& n = settings.nano;
        n.chase = chaseCode (chase.getSelectedId());
        if (const int o = chase.getSelectedId() - idOwn; o >= 0 && o < (int) own.size() && o != ownIndex) { ownIndex = o; editFrame = 0; n.studio = own[(size_t) o].scene; storeOwnList(); }
        n.fxSpeed = fxSpeed.getValue(); n.fxSwap = fxSwap.getToggleState();
        n.text = Nano::cleanText (text.getText());
        n.introText = Nano::cleanText (introText.getText());
        n.intro = intro.getToggleState();
        n.outro = outro.getToggleState();
        n.introMode = Nano::Settings::introModes()[juce::jlimit (0, 3, introMode.getSelectedId() - 1)];
        n.outroMode = Nano::Settings::outroModes()[juce::jlimit (0, 3, outroMode.getSelectedId() - 1)];
        n.introSeconds = introSec.getValue();
        n.outroSeconds = outroSec.getValue();
        bool* flagPtrs[] = { &n.chaseWhenStopped, &n.chaseWhenPlaying, &n.stoppedLit, &n.smooth, &n.autoSetup };
        for (int i = 0; i < 5; ++i) *flagPtrs[i] = toggles[i]->getToggleState();
        n.ledEarlyMs = (int) sliders[0]->getValue();
        n.fadeBeats = (int) sliders[1]->getValue();
        n.gamingBeats = (int) sliders[2]->getValue();
        n.eyeSeconds = (int) sliders[3]->getValue();
        n.chaseBeats = sliders[4]->getValue();
        saveAll();
        textRow->setVisible (chase.getSelectedId() == 2); updateFxRows();
        updateShowRows();
        relayout();
    }

    // Laeuft FL, steuert das Skript die LEDs: dann zeigt das Skript die Lichtshow (liest die Einstellungen jede Sekunde neu)
    void previewOnDevice (const juce::String& kind)
    {
        static int counter = (int) (juce::Time::currentTimeMillis() / 1000 % 90000);      // nie dieselbe Nummer wie beim letzten Start
        settings.nano.preview = kind + ":" + juce::String (++counter);
        writeCfg();
        settings.nano.preview = {};
    }

    void updateShowRows()
    {
        auto& n = settings.nano;
        for (auto* r : { introModeRow, introPreviewRow, introSecRow, outroModeRow, outroPreviewRow, outroSecRow }) r->setVisible (false);
        introTextRow->setVisible (n.intro && n.introMode == "TEXT");
    }

    void saveAll()
    {
        settings.save();
        writeCfg();
    }

    void writeCfg()
    {
        // Neue Einstellungen brauchen das passende Skript: ein aelteres installiertes Skript gleich mit erneuern
        if (Nano::installState() == Nano::InstallState::outdated) Nano::install();
        if (Nano::installState() != Nano::InstallState::missing) Nano::writeCfg (settings.nano);
        updateStatus();
    }

    void updateStatus()
    {
        status.setQuietly (Nano::installState() == Nano::InstallState::missing
                            ? de ("Die NanoKonfig ist noch nicht installiert (nanoKONTROL2 → Start). Einstellungen sind gespeichert.")
                            : de ("Gespeichert. FL lädt die Einstellungen beim nächsten Start."));
    }

    struct Holder : juce::Component
    {
        std::function<void()> onResize;
        void resized() override { if (onResize) onResize(); }
    };

    AppSettings& settings;
    NanoDevice device;
    NanoLive live;
    juce::ToggleButton liveSwitch;
    juce::Label liveTitle, liveInfo;
    Ui::Card* keyCard = nullptr;
    Ui::Row *modeRow = nullptr, *divRow = nullptr, *applyRow = nullptr, *applyRow_ = nullptr, *textRow = nullptr, *introTextRow = nullptr;
    juce::Array<Ui::Row*> advancedRows;
    juce::ComboBox mode, division, chase, fnBox;
    // Zahlenfeld:  [ - ] [ 12 ] [ + ]
    struct NumberField : juce::Component
    {
        NumberField()
        {
            for (auto* b : { &minus, &plus }) addAndMakeVisible (b);
            minus.setButtonText ("-"); plus.setButtonText ("+");
            minus.onClick = [this] { setValue (value - 1, true); };
            plus.onClick  = [this] { setValue (value + 1, true); };
            addAndMakeVisible (edit);
            edit.setJustification (juce::Justification::centred);
            edit.setInputRestrictions (3, "0123456789");
            edit.onReturnKey = edit.onFocusLost = [this] { setValue (edit.getText().getIntValue(), true); };
            setSize (200, 30);
        }
        void setRange (int lo, int hi) { low = lo; high = hi; setValue (value, false); }
        void setValue (int v, bool notify)
        {
            v = juce::jlimit (low, high, v);
            bool changed = v != value;
            value = v;
            edit.setText (juce::String (value), false);
            if (notify && changed && onChange) onChange();
        }
        int getValue() const { return value; }
        void resized() override
        {
            auto r = getLocalBounds().withSizeKeepingCentre (getWidth(), 30);
            minus.setBounds (r.removeFromLeft (44));
            plus.setBounds (r.removeFromRight (44));
            edit.setBounds (r.reduced (6, 0));
        }
        std::function<void()> onChange;
        juce::TextButton minus, plus;
        juce::TextEditor edit;
        int value = 1, low = 1, high = 999;
    };
    NumberField fnNumber;
    juce::ToggleButton patternMode;
    Ui::Row *fnRow = nullptr, *numRow = nullptr;
    Holder applyHolder;
    juce::TextButton rowBtn, allBtn, reset;
    juce::TextEditor text, introText;
    juce::ToggleButton intro, outro, showAll, autoChannels;
    juce::TextButton outroPreview, introPreview;
    juce::ComboBox introMode, outroMode;
    juce::Slider introSec, outroSec;
    Ui::Row *introModeRow = nullptr, *introSecRow = nullptr, *introPreviewRow = nullptr, *outroModeRow = nullptr, *outroSecRow = nullptr,
            *outroPreviewRow = nullptr, *autoChannelsRow = nullptr;
    juce::OwnedArray<juce::ToggleButton> toggles;
    juce::OwnedArray<juce::Slider> sliders;
    Ui::StatusLabel status;
    juce::String keyTitle;
    bool loading = false;

    // ---------- NANO CONTROL CENTER
    NanoUi::SegmentBar tabs { { "Start", "Tasten", "Licht", "Eigene Effekte", "Hilfe" } };
    int shownTab = tabOverview;
    std::map<Ui::Card*, int> cardTab;
    // Samples
    struct SampleTimer : juce::Timer { std::function<void()> tick; void timerCallback() override { if (tick) tick(); } ~SampleTimer() override { stopTimer(); } };
    NanoUi::SegmentBar sampleDevice { juce::StringArray() };
    NanoUi::Holder ownShowHolder, chaseHolder;
    juce::TextButton chasePrev, chaseNext;
    juce::Slider fxSpeed;
    juce::ToggleButton fxSwap;
    juce::ComboBox kickBox;
    juce::StringArray kickNames;
    Ui::Row* kickRow = nullptr;
    bool oldScript = false;                                // FL braucht nach einem Update einen Neustart
    Ui::Row *chaseRow = nullptr, *fxSpeedRow = nullptr, *fxSwapRow = nullptr;
    juce::ComboBox ownShowDevice;
    juce::TextButton sampleKeyBtn;
    Ui::Row* sampleKeyRow = nullptr;
    NanoUi::Holder sampleButtons;
    juce::TextButton rescanBtn, identBtn;
    juce::ToggleButton sampleShow;
    juce::ComboBox ownShow;
    NanoSamplesView samplesView;
    Ui::Row *sampleDeviceRow = nullptr, *sampleInfoRow = nullptr, *ownShowRow = nullptr;
    std::vector<int> samplePortList;
    int rescanCount = (int) (juce::Time::currentTimeMillis() / 1000 % 1000000), identCount = rescanCount;
    double bridgeAt = 0, rescanAt = -1e9;
    SampleTimer sampleTimer;
    // Uebersicht
    NanoUi::SegmentBar devicesBar { { "Automatisch", juce::String::fromUTF8 ("1 Gerät"), juce::String::fromUTF8 ("2 Geräte"), juce::String::fromUTF8 ("3 Geräte") } };
    juce::TextButton scriptBtn, toShowBtn, toStudioBtn, toPresetsBtn;
    Ui::Row *scriptRow = nullptr, *devicesRow = nullptr, *chaseSumRow = nullptr, *studioSumRow = nullptr, *presetSumRow = nullptr, *seqSumRow = nullptr;
    juce::TextButton toSeqBtn;
    // Eigene Effekte
    std::vector<Nano::Own::Effect> own;
    int ownIndex = -1;
    bool ownDirty = false, ownPreview = false, paintOn = true;
    Nano::Own::Strip ownStrip;
    juce::ComboBox ownBox, rateBox, dirBox;
    NanoUi::Holder ownPick, ownFrameTools, ownMove, ownRun;
    juce::TextButton ownNew, ownRename, ownDelete, frameAdd, frameCopy, frameClear, frameRemove, moveLeft, moveRight, moveUp, moveDown, moveInvert, studioPlay, ownUse;
    Ui::Card* ownCard = nullptr;
    Ui::Row *ownPickRow = nullptr, *ownStripRow = nullptr, *ownFrameRow = nullptr, *ownMoveRow = nullptr, *ownRateRow = nullptr, *ownDirRow = nullptr, *ownRunRow = nullptr;
    bool studioPlaying = true;
    int editFrame = 0;
    // Presets
    juce::ListBox presetList;
    NanoUi::Holder presetActions, ioHolder;
    juce::TextButton loadPresetBtn, overwritePresetBtn, renamePresetBtn, dupPresetBtn, deletePresetBtn, newPresetBtn, importBtn, exportBtn;
    Ui::Row* presetIoRow = nullptr;
    std::vector<Nano::Presets::Entry> presetEntries;
    juce::File presetDir;
    juce::String lastPresetMessage;
    std::unique_ptr<juce::FileChooser> chooser;
    // Sequencer
    NanoSeqGrid seqGrid;
    NanoUi::Holder seqTransport, seqTools, patternActions;
    juce::TextButton seqPlayBtn, seqPauseBtn, seqStopBtn, seqClearBtn, seqLeftBtn, seqRightBtn, seqRandomBtn, seqOnNano,
                     patLoadBtn, patSaveBtn, patDeleteBtn, patImportBtn, patExportBtn;
    juce::ComboBox seqRate, seqLen;
    juce::ToggleButton seqLoop, seqUseStopped, seqUsePlaying;
    Ui::Row* seqPlayRow = nullptr;
    juce::ListBox patternList;
    PatternModel patternModel;
    std::vector<Nano::Seq::Entry> patternEntries;
    juce::File patternDir;
    SeqClock seqClock;
    NanoUi::SegmentBar audioModeBar { { "Kick Flash", "Bass Pulse", "Drop", "Rave Strobe", "Spektrum", "Beat Sync" } };
    juce::Label audioModeInfo, audioStatus;
    juce::Slider audioGain;
    juce::ComboBox audioTrack, audioInputBox;
    juce::ToggleButton audioUseStopped, audioUsePlaying;
    juce::TextButton audioRunBtn;
    AudioMeter audioMeter;
    AudioClock audioClock;
    Nano::Audio::Input audioIn;
    juce::OwnedArray<juce::TextButton> profileBtns;
    juce::ComboBox ccControlBox, ccFnBox, midiInputBox;
    juce::TextButton ccLearnBtn, midiRunBtn, midiClearBtn, diagBtn, ledTestBtn;
    float ledTest[30] {};
    double ledTestStart = 0, ledTestUntil = 0;
    juce::String ledTestResult;
    juce::Slider ccNumber;
    juce::Label ccSummary, midiStatus, diagLabel;
    juce::TextEditor midiLog;
    Nano::Midi::Monitor midiMon;
    bool midiLoading = false;
    Nano::Audio::State audioState;
    Nano::Studio::Mask audioMaskNow = 0;
    double audioLevel = 0, audioLastTick = 0;
    SeqState seqState = SeqState::stopped;
    double seqPos = 0.0, seqLastTick = 0.0;
    NumberField seqBpm;
};
