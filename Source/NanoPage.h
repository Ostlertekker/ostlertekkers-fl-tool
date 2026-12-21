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

// nanoKONTROL2: Taste am Geraet anklicken, rechts daneben einstellen. Alles andere sind wenige,
// klar benannte Optionen. Feinheiten liegen unter "Erweitert".
class NanoPage : public Ui::Page, private juce::ListBoxModel
{
public:
    explicit NanoPage (AppSettings& s)
        : Ui::Page ("Nano Control Center", de ("nanoKONTROL2: Tasten, Licht, eigene Effekte und Presets. Änderungen gelten sofort – auch wenn FL offen ist.")),
          settings (s), device (s.nano)
    {
        addAndMakeVisible (device);
        device.onSelect = [this] (int) { if (tabs.getSelected() != tabKeys) showTab (tabKeys); refreshButton(); };

        // --- echtes Geraet
        buildOverview();                       // Uebersicht ganz oben
        auto& hw = form.section (de ("Echtes Gerät"));
        liveRow = hw.add ("Live auf der nano zeigen", {}, &liveSwitch, 44);
        liveSwitch.onClick = [this] { settings.nanoLive = liveSwitch.getToggleState(); settings.save(); updateLive(); };
        live.getLevels = [this] { return device.hardwareLevels(); };
        live.onStatusChange = [this] { liveRow->setDescription (live.statusText()); relayout(); };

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

        // --- Pattern-Modus
        auto& pat = form.section ("Pattern-Modus");
        pat.add (de ("Pattern + / – mit TRACK"), de ("Zum Live-Spielen: TRACK ◀ = vorheriges, TRACK ▶ = nächstes Pattern. Leere Patterns werden übersprungen."),
                 &patternMode, 44);
        patternMode.onClick = [this] { settings.nano.patternMode = patternMode.getToggleState(); saveAll(); refreshButton(); };
        auto& sync = form.section ("Beat-Sync", de ("LEDs blinken mit den Instrumenten, sobald FL spielt"));
        autoChannelsRow = sync.add (de ("Kanäle automatisch"), de ("Tasten ohne „Link to controller“ blinken mit dem Kanal derselben Nummer im Channel Rack (Spalte 1 = Kanal 1) – Kick, Snare, Hats einzeln im Takt."), &autoChannels, 44);
        autoChannels.onClick = [this] { settings.nano.autoChannels = autoChannels.getToggleState(); saveAll(); };

        // --- Lichtshow
        auto& show = form.section ("Lichtshow");
        chase.addItemList ({ de ("Gaming (Regen, Snake, Auge …)"), "Laufschrift", de ("Lichtsäule"), "Lichtstudio (eigener Effekt)", "Aus", "Sequencer (16 Schritte)" }, 1);
        show.add ("Lauflicht", "Wenn keine Taste aktiv ist.", &chase, 280);
        textRow = show.add ("Laufschrift", "Buchstaben, Zahlen, Leerzeichen . - ! ?", &text, 280);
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
        auto& adv = form.section ("Erweitert");
        adv.add ("Alle Einstellungen zeigen", {}, &showAll, 44);
        const char* toggleNames[] = { "Lauflicht auch bei Stop", "Lauflicht auch beim Spielen", "Aktive Tasten leuchten bei Stop",
                                      "Gleichmäßige Bewegung", "nano beim FL-Start automatisch einstellen" };
        for (auto* n : toggleNames)
            advancedRows.add (adv.add (de (n), {}, toggles.add (new juce::ToggleButton()), 44));
        struct Spec { const char* name; const char* desc; double lo, hi, step; };
        Spec specs[] = { { "LEDs früher", "Millisekunden. Erhöhen, wenn die LEDs dem Ton hinterherhinken.", 0, 200, 1 },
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
        form.addFooter (&status, 24);

        // --- Verhalten
        for (auto& m : modeItems) mode.addItem (de (m.label), (int) (&m - modeItems) + 1);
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

        chase.onChange = [this] { store(); device.showChase(); };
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
        reset.onClick = [this] { settings.nano = Nano::Settings(); settings.save(); writeCfg(); refresh(); };

        buildStudio();
        buildSequencer();
        buildPresets();
        // Bereiche den Reitern zuordnen
        cardTab[&hw] = tabOverview;
        cardTab[&key] = tabKeys; cardTab[&pat] = tabKeys; cardTab[&sync] = tabKeys;
        cardTab[&show] = tabShow; cardTab[&adv] = tabShow;
        addAndMakeVisible (tabs);
        tabs.onChange = [this] (int t) { showTab (t); };

        refresh();
        showTab (tabOverview);
    }

    // ================================================================== Reiter
    enum { tabOverview, tabKeys, tabShow, tabStudio, tabSeq, tabPresets };
    void showTab (int t)
    {
        tabs.setSelected (t, false);
        for (auto& [card, tab] : cardTab) card->setVisible (tab == t);
        if (t != tabSeq && seqState != SeqState::stopped) seqStop();
        if (t == tabKeys) device.select (device.getSelected());
        else if (t == tabStudio) updateStudioDevice();
        else if (t == tabSeq) updateSeqDevice();
        else device.showChase();
        if (t == tabOverview) refreshOverview();
        if (t == tabPresets) refreshPresetList();
        if (t == tabStudio) refreshStudio();
        if (t == tabSeq) refreshSeq();
        relayout();
    }
    int currentTab() const { return tabs.getSelected(); }

    // ================================================================== Uebersicht
    void buildOverview()
    {
        auto& st = form.section (de ("Übersicht"), de ("Alles zum nanoKONTROL2 an einem Ort."));
        cardTab[&st] = tabOverview;
        scriptRow = st.add ("Skript in FL Studio", {}, &scriptBtn, 160);
        scriptBtn.onClick = [this] { Nano::install(); writeCfg(); refreshOverview(); };
        chaseSumRow = st.add ("Lauflicht", {}, &toShowBtn, 160);
        toShowBtn.setButtonText (de ("Lichtshow öffnen"));
        toShowBtn.onClick = [this] { showTab (tabShow); };
        studioSumRow = st.add ("Lichtstudio", {}, &toStudioBtn, 160);
        toStudioBtn.setButtonText (de ("Lichtstudio öffnen"));
        toStudioBtn.onClick = [this] { showTab (tabStudio); };
        seqSumRow = st.add ("Sequencer", {}, &toSeqBtn, 160);
        toSeqBtn.setButtonText (de ("Sequencer öffnen"));
        toSeqBtn.onClick = [this] { showTab (tabSeq); };
        presetSumRow = st.add ("Aktives Preset", {}, &toPresetsBtn, 160);
        toPresetsBtn.setButtonText ("Presets");
        toPresetsBtn.onClick = [this] { showTab (tabPresets); };
    }

    void refreshOverview()
    {
        auto state = Nano::installState();
        scriptBtn.setButtonText (state == Nano::InstallState::missing ? "Installieren" : state == Nano::InstallState::outdated ? "Aktualisieren" : "Neu installieren");
        scriptRow->setDescription (state == Nano::InstallState::missing ? de ("Noch nicht installiert – ohne Skript steuert FL die LEDs nicht.")
                                   : state == Nano::InstallState::outdated ? de ("Eine ältere Version ist installiert.")
                                   : de ("Installiert und aktuell. In FL unter MIDI-Einstellungen beim nanoKONTROL2 „OstlerTekkers NanoKonfig“ wählen."));
        chaseSumRow->setDescription (settings.nano.chase.isNotEmpty()
                                         ? chaseName() + "  ·  " + (settings.nano.chaseWhenStopped ? de ("bei Stop") : de ("nicht bei Stop"))
                                               + ", " + (settings.nano.chaseWhenPlaying ? de ("beim Spielen") : de ("nicht beim Spielen"))
                                         : de ("Aus"));
        studioSumRow->setDescription (studioSummary());
        {
            auto& q = settings.nano.seq;
            int used = 0; for (int i = 0; i < q.length; ++i) used += q.steps[(size_t) i] != 0 ? 1 : 0;
            bool isSeq = settings.nano.chase.equalsIgnoreCase ("SEQ");
            seqSumRow->setDescription (juce::String (q.length) + " Schritte, " + juce::String (used) + de (" mit Licht  ·  ")
                                       + (q.loop ? "Schleife" : "einmal") + "  —  "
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
        if (c == "STUDIO") return "Lichtstudio";
        if (c == "SEQ") return "Sequencer";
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
        return fx + "  ·  " + (sc.fx == "CUSTOM" ? juce::String ((int) sc.frames.size()) + (sc.frames.size() == 1 ? " Bild" : " Bilder") : juce::String (n) + " LEDs")
               + "  ·  " + rate + "  ·  " + dir + "  —  " + where;
    }

    // ================================================================== Lichtstudio
    void buildStudio()
    {
        auto& fxCard = form.section ("Lichtstudio", de ("Eigener Lichteffekt aus den 30 LEDs. Die nano kann pro LED nur an oder aus."));
        cardTab[&fxCard] = tabStudio;
        for (auto& e : Nano::Studio::effects()) fxBox.addItem (de (e.label), (int) (&e - &Nano::Studio::effects()[0]) + 1);
        for (auto& r : Nano::Studio::rates()) rateBox.addItem (r.label, (int) (&r - &Nano::Studio::rates()[0]) + 1);
        for (auto& d : Nano::Studio::directions()) dirBox.addItem (de (d.label), (int) (&d - &Nano::Studio::directions()[0]) + 1);
        fxCard.add ("Effekt", {}, &fxBox, 280);
        fxCard.add ("Tempo", de ("Länge eines Schritts – läuft im Takt von FL."), &rateBox, 280);
        dirRow = fxCard.add ("Richtung", {}, &dirBox, 280);
        studioPlayHolder.addAndMakeVisible (studioPlay);
        studioPlayHolder.addAndMakeVisible (studioOnNano);
        studioPlayHolder.setSize (300, 30);
        studioPlayHolder.onResize = [this] { NanoUi::spread (studioPlayHolder.getLocalBounds(), { &studioPlay, &studioOnNano }); };
        studioOnNano.setButtonText (de ("Auf der nano"));
        fxCard.add ("Vorschau", de ("„Auf der nano“: läuft FL, zeigt die nano den Effekt 8 Sekunden. Ohne FL: in der Übersicht „Live auf der nano zeigen“ einschalten."),
                    &studioPlayHolder, 300);
        fxBox.onChange = rateBox.onChange = dirBox.onChange = [this] { storeStudio(); };
        studioPlay.onClick = [this] { studioPlaying = ! studioPlaying; updateStudioDevice(); refreshStudio(); };
        studioOnNano.onClick = [this] { studioPlaying = true; updateStudioDevice(); refreshStudio(); previewOnDevice ("STUDIO"); };

        // LEDs auswaehlen
        auto& ledCard = form.section ("LEDs", de ("Tippe oben auf die LEDs, die mitmachen sollen – oder nimm eine Gruppe."));
        cardTab[&ledCard] = tabStudio;
        ledCardPtr = &ledCard;
        ledCard.addCustom (&groupFlow, 62);
        selHolder.addAndMakeVisible (saveGroupBtn);
        selHolder.addAndMakeVisible (deleteGroupBtn);
        selHolder.setSize (300, 30);
        selHolder.onResize = [this] { NanoUi::spread (selHolder.getLocalBounds(), { &saveGroupBtn, &deleteGroupBtn }); };
        saveGroupBtn.setButtonText (de ("Als Gruppe speichern …"));
        deleteGroupBtn.setButtonText (de ("Gruppe löschen …"));
        selRow = ledCard.add ("Auswahl", {}, &selHolder, 300);
        saveGroupBtn.onClick = [this] { askText (de ("Gruppe speichern"), de ("Name der Gruppe"), "Gruppe", [this] (juce::String name) { addGroup (name); }); };
        deleteGroupBtn.onClick = [this] { chooseGroupToDelete(); };
        rebuildGroups();

        // Eigenes Muster
        auto& frameCard = form.section ("Eigenes Muster", de ("Bild für Bild: tippe oben auf LEDs, um sie im Bild an- oder auszuschalten."));
        cardTab[&frameCard] = tabStudio;
        frameCardPtr = &frameCard;
        frameNav.addAndMakeVisible (prevFrame); frameNav.addAndMakeVisible (frameLabel); frameNav.addAndMakeVisible (nextFrame);
        prevFrame.setButtonText (juce::String::fromUTF8 ("‹")); nextFrame.setButtonText (juce::String::fromUTF8 ("›"));
        frameLabel.setJustificationType (juce::Justification::centred);
        frameLabel.setColour (juce::Label::textColourId, Theme::chrome);
        frameNav.setSize (300, 30);
        frameNav.onResize = [this]
        {
            auto r = frameNav.getLocalBounds();
            prevFrame.setBounds (r.removeFromLeft (44)); nextFrame.setBounds (r.removeFromRight (44)); frameLabel.setBounds (r);
        };
        frameCard.add ("Bild", {}, &frameNav, 300);
        frameActions.addAndMakeVisible (addFrameBtn); frameActions.addAndMakeVisible (copyFrameBtn);
        frameActions.addAndMakeVisible (deleteFrameBtn); frameActions.addAndMakeVisible (clearFrameBtn);
        addFrameBtn.setButtonText ("+ Bild"); copyFrameBtn.setButtonText ("Kopieren");
        deleteFrameBtn.setButtonText (de ("Löschen")); clearFrameBtn.setButtonText ("Leeren");
        frameActions.setSize (420, 30);
        frameActions.onResize = [this] { NanoUi::spread (frameActions.getLocalBounds(), { &addFrameBtn, &copyFrameBtn, &deleteFrameBtn, &clearFrameBtn }, 6); };
        frameCard.add ("Bearbeiten", de ("Höchstens 64 Bilder."), &frameActions, 420);
        prevFrame.onClick = [this] { stepFrame (-1); };
        nextFrame.onClick = [this] { stepFrame (1); };
        addFrameBtn.onClick = [this] { addFrame (false); };
        copyFrameBtn.onClick = [this] { addFrame (true); };
        deleteFrameBtn.onClick = [this] { deleteFrame(); };
        clearFrameBtn.onClick = [this] { auto& f = settings.nano.studio.frames; if (editFrame < (int) f.size()) f[(size_t) editFrame] = 0; studioPlaying = false; storeStudio(); };

        // Verwenden
        auto& useCard = form.section ("Verwenden", de ("Ersetzt das Lauflicht aus „Lichtshow“."));
        cardTab[&useCard] = tabStudio;
        useCard.add ("Bei Stop zeigen", de ("Wenn FL nicht spielt."), &useStopped, 44);
        useCard.add ("Beim Spielen zeigen", de ("Im Takt des Songs, solange keine Taste aktiv ist."), &usePlaying, 44);
        useStopped.onClick = usePlaying.onClick = [this] { storeUse(); };

        device.onStudioClick = [this] (int i) { if (tabs.getSelected() == tabSeq) seqLedClicked (i); else studioLedClicked (i); };
    }

    void refreshStudio()
    {
        loading = true;
        auto& sc = settings.nano.studio;
        for (int k = 0; k < (int) Nano::Studio::effects().size(); ++k) if (sc.fx == Nano::Studio::effects()[(size_t) k].code) fxBox.setSelectedId (k + 1, juce::dontSendNotification);
        for (int k = 0; k < (int) Nano::Studio::directions().size(); ++k) if (sc.dir == Nano::Studio::directions()[(size_t) k].code) dirBox.setSelectedId (k + 1, juce::dontSendNotification);
        int best = 1; double bd = 1e9;
        for (int k = 0; k < (int) Nano::Studio::rates().size(); ++k)
            if (std::abs (Nano::Studio::rates()[(size_t) k].beats - sc.rate) < bd) { bd = std::abs (Nano::Studio::rates()[(size_t) k].beats - sc.rate); best = k + 1; }
        rateBox.setSelectedId (best, juce::dontSendNotification);
        bool custom = sc.fx == "CUSTOM";
        bool studioTab = tabs.getSelected() == tabStudio;
        ledCardPtr->setVisible (studioTab && ! custom);
        frameCardPtr->setVisible (studioTab && custom);
        bool noDir = sc.fx == "RANDOM" || sc.fx == "ALL" || sc.fx == "STROBE" || sc.fx == "HEART";
        dirRow->setVisible (! noDir);
        studioPlay.setButtonText (studioPlaying ? juce::String::fromUTF8 ("■  Stopp") : juce::String::fromUTF8 ("▶  Abspielen"));
        int n = 0; for (int i = 0; i < 30; ++i) n += Nano::Studio::has (sc.leds, i) ? 1 : 0;
        selRow->setDescription (juce::String (n) + de (" von 30 LEDs ausgewählt"));
        int frames = (int) sc.frames.size();
        editFrame = juce::jlimit (0, juce::jmax (0, frames - 1), editFrame);
        frameLabel.setText (frames == 0 ? de ("Noch kein Bild") : "Bild " + juce::String (editFrame + 1) + " von " + juce::String (frames), juce::dontSendNotification);
        prevFrame.setEnabled (frames > 1); nextFrame.setEnabled (frames > 1);
        copyFrameBtn.setEnabled (frames > 0 && frames < Nano::Studio::kMaxFrames);
        addFrameBtn.setEnabled (frames < Nano::Studio::kMaxFrames);
        deleteFrameBtn.setEnabled (frames > 0); clearFrameBtn.setEnabled (frames > 0);
        bool isStudio = settings.nano.chase.equalsIgnoreCase ("STUDIO");
        useStopped.setToggleState (isStudio && settings.nano.chaseWhenStopped, juce::dontSendNotification);
        usePlaying.setToggleState (isStudio && settings.nano.chaseWhenPlaying, juce::dontSendNotification);
        deleteGroupBtn.setEnabled (! userGroups().empty());
        loading = false;
        relayout();
    }

    void updateStudioDevice()
    {
        auto& sc = settings.nano.studio;
        bool custom = sc.fx == "CUSTOM";
        device.showStudio (&sc, custom && ! studioPlaying ? editFrame : -1, studioPlaying);
        device.studioMarked = [this] (int i) { return settings.nano.studio.fx != "CUSTOM" && Nano::Studio::has (settings.nano.studio.leds, i); };
        juce::String fx; for (auto& e : Nano::Studio::effects()) if (sc.fx == e.code) fx = de (e.label);
        device.studioCaption = custom && ! studioPlaying
                                   ? (sc.frames.empty() ? de ("Eigenes Muster: tippe auf LEDs, um das erste Bild zu malen")
                                                        : de ("Bild ") + juce::String (editFrame + 1) + de (" – tippe auf LEDs zum An-/Ausschalten"))
                                   : studioPlaying ? de ("Lichtstudio: ") + fx + de ("  (Vorschau bei 150 BPM)")
                                                   : de ("Lichtstudio: tippe auf LEDs, um sie aus- oder abzuwählen");
    }

    void storeStudio()
    {
        if (loading) return;
        auto& sc = settings.nano.studio;
        sc.fx = Nano::Studio::effects()[(size_t) juce::jlimit (0, (int) Nano::Studio::effects().size() - 1, fxBox.getSelectedId() - 1)].code;
        sc.rate = Nano::Studio::rates()[(size_t) juce::jlimit (0, (int) Nano::Studio::rates().size() - 1, rateBox.getSelectedId() - 1)].beats;
        sc.dir = Nano::Studio::directions()[(size_t) juce::jlimit (0, (int) Nano::Studio::directions().size() - 1, dirBox.getSelectedId() - 1)].code;
        sc.clamp();
        saveAll();
        updateStudioDevice();
        refreshStudio();
    }

    void storeUse()
    {
        if (loading) return;
        auto& n = settings.nano;
        bool st = useStopped.getToggleState(), pl = usePlaying.getToggleState();
        if (st || pl) { n.chase = "STUDIO"; n.chaseWhenStopped = st; n.chaseWhenPlaying = pl; }
        else if (n.chase.equalsIgnoreCase ("STUDIO")) { n.chase = "GAMING"; n.chaseWhenStopped = true; n.chaseWhenPlaying = false; }
        saveAll();
        refresh();
        refreshStudio();
    }

    void setStudioUse (bool stopped, bool playing)
    {
        useStopped.setToggleState (stopped, juce::dontSendNotification);
        usePlaying.setToggleState (playing, juce::dontSendNotification);
        storeUse();
    }

    // LED oben angeklickt
    void studioLedClicked (int i)
    {
        auto& sc = settings.nano.studio;
        if (sc.fx == "CUSTOM")
        {
            if (sc.frames.empty()) { sc.frames.push_back (0); editFrame = 0; }
            studioPlaying = false;
            sc.frames[(size_t) editFrame] ^= 1u << i;
        }
        else sc.leds ^= 1u << i;
        saveAll();
        updateStudioDevice();
        refreshStudio();
    }

    void stepFrame (int d)
    {
        int n = (int) settings.nano.studio.frames.size();
        if (n == 0) return;
        editFrame = (editFrame + d + n) % n;
        studioPlaying = false;
        updateStudioDevice(); refreshStudio();
    }
    void addFrame (bool copy)
    {
        auto& f = settings.nano.studio.frames;
        if ((int) f.size() >= Nano::Studio::kMaxFrames) return;
        Nano::Studio::Mask m = copy && editFrame < (int) f.size() ? f[(size_t) editFrame] : 0;
        int at = f.empty() ? 0 : editFrame + 1;
        f.insert (f.begin() + at, m);
        editFrame = at;
        studioPlaying = false;
        saveAll(); updateStudioDevice(); refreshStudio();
    }
    void deleteFrame()
    {
        auto& f = settings.nano.studio.frames;
        if (f.empty()) return;
        f.erase (f.begin() + juce::jlimit (0, (int) f.size() - 1, editFrame));
        editFrame = juce::jmax (0, editFrame - 1);
        studioPlaying = false;
        saveAll(); updateStudioDevice(); refreshStudio();
    }

    // ---------- Gruppen (eingebaut + eigene, gespeichert in den Einstellungen)
    std::vector<Nano::Studio::Group> userGroups() const
    {
        std::vector<Nano::Studio::Group> g;
        for (auto& line : juce::StringArray::fromLines (settings.file->getValue ("nano.groups")))
        {
            auto name = line.upToLastOccurrenceOf ("=", false, false).trim();
            Nano::Studio::Mask m;
            if (name.isNotEmpty() && Nano::Studio::maskFromString (line.fromLastOccurrenceOf ("=", false, false).trim(), m)) g.push_back ({ name, m });
        }
        return g;
    }
    void setUserGroups (const std::vector<Nano::Studio::Group>& g)
    {
        juce::StringArray lines;
        for (auto& x : g) lines.add (x.name.removeCharacters ("=\n\r") + "=" + Nano::Studio::maskToString (x.leds));
        settings.file->setValue ("nano.groups", lines.joinIntoString ("\n"));
        settings.file->saveIfNeeded();
    }
    void addGroup (const juce::String& rawName)
    {
        auto name = rawName.removeCharacters ("=\n\r").trim().substring (0, 24);
        if (name.isEmpty()) return;
        auto g = userGroups();
        g.erase (std::remove_if (g.begin(), g.end(), [&] (auto& x) { return x.name == name; }), g.end());
        if (g.size() >= 8) g.erase (g.begin());                          // hoechstens 8 eigene Gruppen
        g.push_back ({ name, settings.nano.studio.leds });
        setUserGroups (g);
        rebuildGroups();
        refreshStudio();
    }
    void removeGroup (const juce::String& name)
    {
        auto g = userGroups();
        g.erase (std::remove_if (g.begin(), g.end(), [&] (auto& x) { return x.name == name; }), g.end());
        setUserGroups (g);
        rebuildGroups();
        refreshStudio();
    }
    void selectGroup (Nano::Studio::Mask m)
    {
        settings.nano.studio.leds = m;
        saveAll(); updateStudioDevice(); refreshStudio();
    }
    void rebuildGroups()
    {
        groupFlow.clear();
        auto all = Nano::Studio::builtInGroups();
        for (auto& g : userGroups()) all.push_back (g);
        for (auto& g : all)
        {
            auto& b = groupFlow.add (g.name);
            auto m = g.leds;
            b.onClick = [this, m] { selectGroup (m); };
        }
        groupFlow.resized();
    }
    void chooseGroupToDelete()
    {
        auto g = userGroups();
        if (g.empty()) return;
        juce::PopupMenu menu;
        for (int i = 0; i < (int) g.size(); ++i) menu.addItem (i + 1, g[(size_t) i].name);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (deleteGroupBtn), [this, g] (int r)
        {
            if (r > 0) removeGroup (g[(size_t) r - 1].name);
        });
    }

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
                          : de ("Simulation – nur hier im Tool. Für das echte Gerät in der Übersicht „Live auf der nano zeigen“ einschalten.");
        juce::String state = seqState == SeqState::playing ? de ("Läuft") : seqState == SeqState::paused ? de ("Pausiert") : de ("Gestoppt");
        seqPlayRow->setDescription (state + "  ·  " + mode);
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
    void selectPatternRow (int i) { patternList.selectRow (i); }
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
    void selectPresetRow (int i) { presetList.selectRow (i); updatePresetButtons(); }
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
        w->enterModalState (true, juce::ModalCallbackFunction::create ([w, done] (int r)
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

    void visibilityChanged() override { updateLive(); }
    void parentHierarchyChanged() override { updateLive(); }

    void updateLive()
    {
        bool shouldRun = settings.nanoLive && isShowing();
        live.setActive (shouldRun);
        liveSwitch.setToggleState (settings.nanoLive, juce::dontSendNotification);
        liveRow->setDescription (settings.nanoLive ? live.statusText()
                                                   : de ("Aus. Die LEDs am Gerät bleiben unverändert."));
        relayout();
    }

    void resized() override
    {
        device.setBounds (getLocalBounds().withTrimmedTop (84).withHeight (deviceHeight).reduced (32, 0));
        tabs.setBounds (36, 84 + deviceHeight + 8, juce::jmin (620, getWidth() - 58), 32);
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
        { "S", "Im Rhythmus des verknüpften Samples", true,  false },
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
        applyRow->setVisible (true);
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
            mode.setItemEnabled (k + 1, ! modeItems[k].transportOnly || canT);
        int id = 1;
        for (int k = 0; k < (int) std::size (modeItems); ++k) if (code == modeItems[k].code) id = k + 1;
        mode.setSelectedId (id, juce::dontSendNotification);
        int d = 3;
        for (int k = 0; k < 6; ++k) if (div == divCodes[k]) d = k + 1;
        division.setSelectedId (d, juce::dontSendNotification);
        divRow->setVisible (modeItems[id - 1].hasDivision);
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
        chase.setSelectedId (c == "GAMING" ? 1 : (c == "TEXT" || c == "BWK") ? 2 : c == "LICHT" ? 3 : c == "STUDIO" ? 4 : c == "SEQ" ? 6 : 5, juce::dontSendNotification);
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
        textRow->setVisible (chase.getSelectedId() == 2);
        updateShowRows();
        for (auto* r : advancedRows) r->setVisible (showAll.getToggleState());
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
        const char* codes[] = { "GAMING", "TEXT", "LICHT", "STUDIO", "", "SEQ" };
        n.chase = codes[juce::jlimit (0, 5, chase.getSelectedId() - 1)];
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
        textRow->setVisible (chase.getSelectedId() == 2);
        updateShowRows();
        relayout();
    }

    // Laeuft FL, steuert das Skript die LEDs: dann zeigt das Skript die Lichtshow (liest die Einstellungen jede Sekunde neu)
    void previewOnDevice (const juce::String& kind)
    {
        static int counter = 0;
        settings.nano.preview = kind + ":" + juce::String (++counter);
        writeCfg();
        settings.nano.preview = {};
    }

    void updateShowRows()
    {
        auto& n = settings.nano;
        for (auto* r : { introModeRow, introPreviewRow }) r->setVisible (n.intro);
        introSecRow->setVisible (n.intro && n.introMode != "TEXT");
        introTextRow->setVisible (n.intro && n.introMode == "TEXT");
        for (auto* r : { outroModeRow, outroPreviewRow }) r->setVisible (n.outro);
        outroSecRow->setVisible (n.outro && n.outroMode != "TV");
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
        status.setText (Nano::installState() == Nano::InstallState::missing
                            ? de ("Die NanoKonfig ist noch nicht installiert (Übersicht → NanoKonfig). Einstellungen sind gespeichert.")
                            : de ("Gespeichert. FL lädt die Einstellungen beim nächsten Start."), juce::dontSendNotification);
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
    Ui::Row* liveRow = nullptr;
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
    juce::Label status;
    juce::String keyTitle;
    bool loading = false;

    // ---------- NANO CONTROL CENTER
    NanoUi::SegmentBar tabs { { de ("Übersicht"), "Tasten", "Lichtshow", "Lichtstudio", "Sequencer", "Presets" } };
    std::map<Ui::Card*, int> cardTab;
    // Uebersicht
    juce::TextButton scriptBtn, toShowBtn, toStudioBtn, toPresetsBtn;
    Ui::Row *scriptRow = nullptr, *chaseSumRow = nullptr, *studioSumRow = nullptr, *presetSumRow = nullptr, *seqSumRow = nullptr;
    juce::TextButton toSeqBtn;
    // Lichtstudio
    juce::ComboBox fxBox, rateBox, dirBox;
    NanoUi::Holder studioPlayHolder, selHolder, frameNav, frameActions;
    juce::TextButton studioPlay, studioOnNano, saveGroupBtn, deleteGroupBtn, prevFrame, nextFrame, addFrameBtn, copyFrameBtn, deleteFrameBtn, clearFrameBtn;
    juce::Label frameLabel;
    NanoUi::ButtonFlow groupFlow { 7 };
    juce::ToggleButton useStopped, usePlaying;
    Ui::Row *dirRow = nullptr, *selRow = nullptr;
    Ui::Card *ledCardPtr = nullptr, *frameCardPtr = nullptr;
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
    SeqState seqState = SeqState::stopped;
    double seqPos = 0.0, seqLastTick = 0.0;
    NumberField seqBpm;
};
