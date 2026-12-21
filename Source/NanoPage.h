#pragma once
#include <JuceHeader.h>
#include "AppSettings.h"
#include "Theme.h"
#include "Text.h"
#include "Ui.h"
#include "NanoDevice.h"
#include "NanoLive.h"

// nanoKONTROL2: Taste am Geraet anklicken, rechts daneben einstellen. Alles andere sind wenige,
// klar benannte Optionen. Feinheiten liegen unter "Erweitert".
class NanoPage : public Ui::Page
{
public:
    explicit NanoPage (AppSettings& s)
        : Ui::Page ("nanoKONTROL2", de ("Licht und Funktion jeder Taste. Änderungen gelten sofort – auch wenn FL offen ist.")),
          settings (s), device (s.nano)
    {
        addAndMakeVisible (device);
        device.onSelect = [this] (int) { refreshButton(); };

        // --- echtes Geraet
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
        chase.addItemList ({ de ("Gaming (Regen, Snake, Auge …)"), "Laufschrift", de ("Lichtsäule"), "Aus" }, 1);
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

        refresh();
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
        Ui::Page::resized();
    }

private:
    static constexpr int deviceHeight = 230;

    juce::Rectangle<int> contentArea() const override
    {
        return getLocalBounds().withTrimmedTop (84 + deviceHeight + 10).withTrimmedLeft (36).withTrimmedRight (22).withTrimmedBottom (30);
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
        chase.setSelectedId (c == "GAMING" ? 1 : (c == "TEXT" || c == "BWK") ? 2 : c == "LICHT" ? 3 : 4, juce::dontSendNotification);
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
        const char* codes[] = { "GAMING", "TEXT", "LICHT", "" };
        n.chase = codes[juce::jlimit (0, 3, chase.getSelectedId() - 1)];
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
};
