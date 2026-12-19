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
        : Ui::Page ("nanoKONTROL2", de ("Licht-Einstellungen für die OstlerTekkers NanoKonfig. Gilt ab dem nächsten FL-Start.")),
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
        auto& key = form.section ("Taste", {});
        keyCard = &key;
        modeRow = key.add ("Licht", {}, &mode, 280);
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

        // --- Lichtshow
        auto& show = form.section ("Lichtshow");
        chase.addItemList ({ de ("Gaming (Regen, Snake, Auge …)"), "Laufschrift", de ("Lichtsäule"), "Aus" }, 1);
        show.add ("Lauflicht", "Wenn keine Taste aktiv ist.", &chase, 280);
        textRow = show.add ("Laufschrift", "Buchstaben, Zahlen, Leerzeichen . - ! ?", &text, 280);
        show.add ("Intro beim FL-Start", {}, &intro, 44);
        introTextRow = show.add ("Intro-Text", {}, &introText, 280);
        show.add ("Lichtshow beim Beenden", {}, &outro, 44);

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
        outro.onClick = [this] { store(); };
        for (auto* t : toggles) t->onClick = [this] { store(); };
        showAll.onClick = [this] { refresh(); };
        reset.onClick = [this] { settings.nano = Nano::Settings(); settings.save(); writeCfg(); refresh(); };

        refresh();
    }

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
        device.setBounds (getLocalBounds().withTrimmedTop (92).withHeight (deviceHeight).reduced (32, 0));
        Ui::Page::resized();
    }

private:
    static constexpr int deviceHeight = 230;

    juce::Rectangle<int> contentArea() const override
    {
        return getLocalBounds().withTrimmedTop (92 + deviceHeight + 14).withTrimmedLeft (32).withTrimmedRight (18).withTrimmedBottom (8);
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

    static juce::String buttonName (int i)
    {
        const char* t[] = { "CYCLE", "REW", "FF", "STOP", "PLAY", "RECORD" };
        if (i >= 24) return t[i - 24];
        const char* rows[] = { "S", "M", "R" };
        return juce::String (rows[i / 8]) + juce::String (i % 8 + 1);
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
        modeRow->titleLabel.setText (keyTitle + ": Licht", juce::dontSendNotification);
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
        bool flagValues[] = { n.chaseWhenStopped, n.chaseWhenPlaying, n.stoppedLit, n.smooth, n.autoSetup };
        for (int i = 0; i < 5; ++i) toggles[i]->setToggleState (flagValues[i], juce::dontSendNotification);
        double values[] = { (double) n.ledEarlyMs, (double) n.fadeBeats, (double) n.gamingBeats, (double) n.eyeSeconds, n.chaseBeats };
        for (int i = 0; i < 5; ++i) sliders[i]->setValue (values[i], juce::dontSendNotification);
        textRow->setVisible (chase.getSelectedId() == 2);
        introTextRow->setVisible (n.intro);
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
        if (item.hasDivision && division.getSelectedId() != 3) v << ":" << divCodes[division.getSelectedId() - 1];
        modeRef (device.getSelected()) = v;
        device.showButton (device.getSelected());
        saveAll();
        refreshButton();
    }

    void applyTo (bool rowOnly)
    {
        int i = device.getSelected();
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
        bool* flagPtrs[] = { &n.chaseWhenStopped, &n.chaseWhenPlaying, &n.stoppedLit, &n.smooth, &n.autoSetup };
        for (int i = 0; i < 5; ++i) *flagPtrs[i] = toggles[i]->getToggleState();
        n.ledEarlyMs = (int) sliders[0]->getValue();
        n.fadeBeats = (int) sliders[1]->getValue();
        n.gamingBeats = (int) sliders[2]->getValue();
        n.eyeSeconds = (int) sliders[3]->getValue();
        n.chaseBeats = sliders[4]->getValue();
        saveAll();
        textRow->setVisible (chase.getSelectedId() == 2);
        introTextRow->setVisible (n.intro);
        relayout();
    }

    void saveAll()
    {
        settings.save();
        writeCfg();
    }

    void writeCfg()
    {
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
    juce::ComboBox mode, division, chase;
    Holder applyHolder;
    juce::TextButton rowBtn, allBtn, reset;
    juce::TextEditor text, introText;
    juce::ToggleButton intro, outro, showAll;
    juce::OwnedArray<juce::ToggleButton> toggles;
    juce::OwnedArray<juce::Slider> sliders;
    juce::Label status;
    juce::String keyTitle;
    bool loading = false;
};
