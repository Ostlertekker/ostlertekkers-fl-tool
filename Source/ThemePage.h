#pragma once
#include <JuceHeader.h>
#include "AppSettings.h"
#include "FLTheme.h"
#include "Theme.h"
#include "Text.h"
#include "ThemePreview.h"
#include "Media.h"
#include "Ui.h"
#include "ThemeGenerator.h"
#include "HoloColorPack.h"
#include "StartSound.h"
#include "NanoWidgets.h"
#include "FLBootLogo.h"

// Farbfeld: Klick oeffnet einen Farbwaehler
class ColourField : public juce::Component, private juce::ChangeListener
{
public:
    ColourField (const juce::String& title, juce::Colour& target, std::function<void()> changed)
        : name (title), colour (target), onChange (std::move (changed)) {}

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        auto sw = r.removeFromLeft (r.getHeight() * 1.6f).reduced (2.0f);
        g.setColour (colour);
        g.fillRoundedRectangle (sw, 3.0f);
        g.setColour (isMouseOver() ? Theme::chrome : Theme::line.brighter (0.4f));
        g.drawRoundedRectangle (sw, 3.0f, 1.0f);
        g.setColour (Theme::dim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (Lang::tr (name), r.withTrimmedLeft (6), juce::Justification::centredLeft, true);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

    void mouseUp (const juce::MouseEvent&) override
    {
        auto sel = std::make_unique<juce::ColourSelector> (juce::ColourSelector::showColourAtTop
                                                           | juce::ColourSelector::showSliders
                                                           | juce::ColourSelector::showColourspace);
        sel->setName (name);
        sel->setCurrentColour (colour);
        sel->setSize (300, 380);
        sel->setColour (juce::ColourSelector::backgroundColourId, Theme::solid (Theme::panel));
        sel->addChangeListener (this);
        juce::CallOutBox::launchAsynchronously (std::move (sel), getScreenBounds(), nullptr);
    }

private:
    void changeListenerCallback (juce::ChangeBroadcaster* source) override
    {
        if (auto* sel = dynamic_cast<juce::ColourSelector*> (source))
        {
            colour = sel->getCurrentColour().withAlpha (1.0f);
            repaint();
            if (onChange) onChange();
        }
    }

    juce::String name;
    juce::Colour& colour;
    std::function<void()> onChange;
};

// Inhalt der Einstellungsliste links (scrollbar)
class ThemeControls : public juce::Component
{
public:
    using F = ThemeFocus;

    ThemeControls (FLTheme& t, std::function<void()> changed, std::function<void (const ThemeFocus&)> focused)
        : theme (t), onChange (std::move (changed)), onFocus (std::move (focused))
    {
        addHeading ("GRUNDEINSTELLUNG (wie die Regler im FL-Theme-Editor)");
        addIntSlider ("Farbton (Hue)", theme.hue, -128, 128, { F::overview, F::none, 0, de ("Farbton (ganze Oberfläche)") });
        addIntSlider (de ("Sättigung (Saturation)"), theme.saturation, -128, 128, { F::overview, F::none, 0, de ("Sättigung (ganze Oberfläche)") });
        addIntSlider ("Helligkeit (Lightness)", theme.lightness, -128, 128, { F::overview, F::none, 0, de ("Helligkeit (ganze Oberfläche)") });
        addIntSlider ("Kontrast (Contrast)", theme.contrast, -128, 128, { F::overview, F::none, 0, "Kontrast zwischen den Bereichen" });
        addIntSlider (de ("Textstärke (Text)"), theme.text, -128, 128, { F::toolbar, F::text, 0, de ("Textstärke") });

        addHeading ("FARBEN");
        addColour ("Auswahl (Selection)", theme.selected, { F::mixer, F::selected, 0, de ("Auswahl – ausgewählter Mixer-Kanal / Track") });
        addColour ("Highlight / Buttons", theme.highlight, { F::toolbar, F::highlightButton, 0, "Highlight der Buttons" });
        addColour ("Mute-LEDs", theme.mute, { F::rack, F::mute, 0, "Mute-LEDs (stummer Kanal)" });
        addColour ("Option-LEDs", theme.option, { F::rack, F::option, 0, de ("Option-LEDs (aktive Kanäle)") });
        addColour ("Steps (gerade)", theme.stepEven, { F::rack, F::stepsEven, 0, "Steps 1-4 und 9-12" });
        addColour ("Steps (ungerade)", theme.stepOdd, { F::rack, F::stepsOdd, 0, "Steps 5-8 und 13-16" });
        addColour ("Textfarbe", theme.textColour, { F::toolbar, F::text, 0, "Textfarbe" });
        addColour ("Hintergrundfarbe", theme.backColour, { F::playlist, F::background, 0, "Hintergrundfarbe" });

        addHeading (de ("METER (leise → laut)"));
        for (int i = 0; i < 6; ++i)
            addColour ("Meter " + juce::String (i + 1), theme.meters[i],
                       { F::mixer, F::meter, i, "Meter-Farbe " + juce::String (i + 1) + (i == 0 ? " (leise)" : i == 5 ? " (laut)" : "") });

        addHeading (de ("WELLENFORM-FARBEN (in FL: General Settings → Colorful waveforms: Color map)"));
        for (int i = 0; i < 6; ++i)
            addColour (de ("Wellenform ") + juce::String (i + 1), theme.waveColours[i],
                       { F::waveform, F::wave, i, "Wellenform-Farbe " + juce::String (i + 1) });
        for (int i = 0; i < 6; ++i)
            addFloatSlider (de ("Position Wellenform ") + juce::String (i + 1), theme.waveSpots[i],
                            { F::waveform, F::wave, i, "Position von Wellenform-Farbe " + juce::String (i + 1) });

        addHeading ("RASTER");
        struct G { const char* label; FLTheme::Grid* grid; F::Scene scene; };
        for (auto& gr : { G { "Piano Roll", &theme.pianoRoll, F::pianoRoll }, G { "Playlist", &theme.playlist, F::playlist },
                          G { "Event-Editor", &theme.eventEditor, F::eventEditor } })
        {
            juce::String l (gr.label);
            ThemeFocus f { gr.scene, F::grid, 0, "Raster " + l };
            addColour (l + ": Rasterfarbe", gr.grid->back, f);
            addToggle (l + ": eigene Rasterfarbe benutzen", gr.grid->custom, f);
            addIntSlider (l + ": Raster-Kontrast", gr.grid->contrast, 0, 100, f);
        }

        addHeading ("OPTIONEN");
        addToggle ("Light Mode", theme.lightMode, { F::overview, F::none, 0, "Light Mode" });
        addToggle (de ("Audio- und Automation-Clips nutzen Notenfarben"), theme.clipsUseNoteColours,
                   { F::playlist, F::clips, 0, "Clip-Farben" });
        layout();
    }

    // Es ist immer nur ein Bereich zu sehen (Reihenfolge wie die Ueberschriften oben)
    static juce::StringArray groupNames() { return { "Regler", "Farben", "Meter", "Wellenform", "Raster", "Optionen" }; }
    void showGroup (int g) { group = juce::jlimit (0, headingTexts.size() - 1, g); layout(); repaint(); }
    int numGroups() const { return headingTexts.size(); }

    void refresh()
    {
        for (auto& r : refreshers) r();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (Theme::chrome);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        for (auto& h : headings) g.drawText (Lang::tr (h.first), h.second, juce::Justification::bottomLeft, true);
    }

    void resized() override { layout(); }

private:
    struct Item { juce::Component* comp; int height; bool halfWidth; int group; };

    void addHeading (const juce::String& t) { items.push_back ({ nullptr, 30, false, headingTexts.size() }); headingTexts.add (t); }

    // Meldet bei Hover / Klick / Ziehen, was bearbeitet wird
    struct FocusRelay : juce::MouseListener
    {
        FocusRelay (ThemeFocus f, std::function<void (const ThemeFocus&)>& cb) : focus (std::move (f)), callback (cb) {}
        void mouseEnter (const juce::MouseEvent&) override { if (callback) callback (focus); }
        void mouseDown (const juce::MouseEvent&) override  { if (callback) callback (focus); }
        ThemeFocus focus;
        std::function<void (const ThemeFocus&)>& callback;
    };

    void watch (juce::Component* c, const ThemeFocus& f)
    {
        auto* relay = relays.add (new FocusRelay (f, onFocus));
        c->addMouseListener (relay, true);
    }

    void touched (const ThemeFocus& f)
    {
        if (onFocus) onFocus (f);
        if (onChange) onChange();
    }

    void addIntSlider (const juce::String& label, int& value, int lo, int hi, ThemeFocus f)
    {
        auto* box = new SliderBox (label);
        owned.add (box);
        box->slider.setRange (lo, hi, 1);
        box->slider.setValue (value, juce::dontSendNotification);
        box->slider.onValueChange = [this, box, &value, f] { value = (int) box->slider.getValue(); touched (f); };
        watch (box, f);
        refreshers.push_back ([box, &value] { box->slider.setValue (value, juce::dontSendNotification); });
        add (box, 42, false);
    }

    void addFloatSlider (const juce::String& label, float& value, ThemeFocus f)
    {
        auto* box = new SliderBox (label);
        owned.add (box);
        box->slider.setRange (0.0, 1.0, 0.005);
        box->slider.setValue (value, juce::dontSendNotification);
        box->slider.onValueChange = [this, box, &value, f] { value = (float) box->slider.getValue(); touched (f); };
        watch (box, f);
        refreshers.push_back ([box, &value] { box->slider.setValue (value, juce::dontSendNotification); });
        add (box, 42, true);
    }

    void addColour (const juce::String& label, juce::Colour& c, ThemeFocus focus)
    {
        auto* f = new ColourField (label, c, [this, focus] { touched (focus); });
        owned.add (f);
        watch (f, focus);
        refreshers.push_back ([f] { f->repaint(); });
        add (f, 26, true);
    }

    void addToggle (const juce::String& label, bool& value, ThemeFocus f)
    {
        auto* t = new juce::ToggleButton (label);
        owned.add (t);
        t->setToggleState (value, juce::dontSendNotification);
        t->onClick = [this, t, &value, f] { value = t->getToggleState(); touched (f); };
        watch (t, f);
        refreshers.push_back ([t, &value] { t->setToggleState (value, juce::dontSendNotification); });
        add (t, 26, false);
    }

    void add (juce::Component* c, int h, bool half)
    {
        addAndMakeVisible (c);
        items.push_back ({ c, h, half, headingTexts.size() - 1 });
    }

    void layout()
    {
        headings.clear();
        int w = juce::jmax (300, getWidth() - 12);
        int y = 0, col = 0;
        for (auto& it : items)
        {
            if (it.comp != nullptr) it.comp->setVisible (it.group == group);
            if (it.group != group) continue;
            if (it.comp == nullptr)
            {
                if (col == 1) { y += 28; col = 0; }
                headings.push_back ({ headingTexts[it.group], { 0, y, w, it.height - 6 } });
                y += it.height;
                continue;
            }
            if (it.halfWidth)
            {
                int hw = (w - 12) / 2;
                it.comp->setBounds (col == 0 ? 0 : hw + 12, y, hw, it.height);
                if (col == 1) { y += it.height + 4; col = 0; } else col = 1;
            }
            else
            {
                if (col == 1) { y += it.height + 4; col = 0; }
                it.comp->setBounds (0, y, w, it.height);
                y += it.height + 4;
            }
        }
        if (col == 1) y += 30;
        setSize (getWidth(), y + 10);
    }

    struct SliderBox : juce::Component
    {
        explicit SliderBox (const juce::String& t)
        {
            label.setText (t, juce::dontSendNotification);
            label.setFont (juce::FontOptions (12.0f));
            label.setColour (juce::Label::textColourId, Theme::dim);
            slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 54, 18);
            addAndMakeVisible (label);
            addAndMakeVisible (slider);
        }
        void resized() override
        {
            auto r = getLocalBounds();
            label.setBounds (r.removeFromTop (16));
            slider.setBounds (r);
        }
        juce::Label label;
        juce::Slider slider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    };

    FLTheme& theme;
    std::function<void()> onChange;
    std::function<void (const ThemeFocus&)> onFocus;
    juce::OwnedArray<FocusRelay> relays;           // vor owned: wird nach den Komponenten geloescht
    juce::OwnedArray<juce::Component> owned;
    std::vector<Item> items;
    juce::StringArray headingTexts;
    int group = 0;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> headings;
    std::vector<std::function<void()>> refreshers;
};

// Farbfeld als Bedienelement in einer Zeile: Farbe + Hex-Wert, Klick oeffnet Farbwaehler
class SwatchButton : public juce::Component, private juce::ChangeListener
{
public:
    SwatchButton (std::function<juce::Colour()> getter, std::function<void (juce::Colour)> setter)
        : get (std::move (getter)), set (std::move (setter)) { setSize (150, 30); }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        if (Glass::on()) Glass::sheet (g, r, 6.0f, isMouseOver() ? 1.6f : 1.1f);
        else
        {
            g.setColour (isMouseOver() ? Theme::control.brighter (0.08f) : Theme::control);
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (Theme::line.brighter (0.1f));
            g.drawRoundedRectangle (r, 6.0f, 1.0f);
        }
        auto sw = r.reduced (5.0f).removeFromLeft (r.getHeight() - 10.0f);
        g.setColour (get());
        g.fillRoundedRectangle (sw, 4.0f);
        g.setColour (Theme::dim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText ("#" + get().toDisplayString (false), r.withTrimmedLeft (sw.getRight() + 4), juce::Justification::centredLeft);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); if (onHover) onHover(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

    void mouseUp (const juce::MouseEvent&) override
    {
        auto sel = std::make_unique<juce::ColourSelector> (juce::ColourSelector::showColourAtTop
                                                           | juce::ColourSelector::showSliders
                                                           | juce::ColourSelector::showColourspace);
        sel->setCurrentColour (get());
        sel->setSize (300, 380);
        sel->setColour (juce::ColourSelector::backgroundColourId, Theme::solid (Theme::panel));
        sel->addChangeListener (this);
        juce::CallOutBox::launchAsynchronously (std::move (sel), getScreenBounds(), nullptr);
    }

    std::function<void()> onHover;

private:
    void changeListenerCallback (juce::ChangeBroadcaster* source) override
    {
        if (auto* sel = dynamic_cast<juce::ColourSelector*> (source))
        {
            set (sel->getCurrentColour().withAlpha (1.0f));
            repaint();
        }
    }

    std::function<juce::Colour()> get;
    std::function<void (juce::Colour)> set;
};

// ================================================================ FL-DESIGN
class ThemePage : public Ui::Page, private juce::Timer
{
public:
    explicit ThemePage (AppSettings& s)
        : Ui::Page ("FL-Design", de ("Theme wählen, anpassen, in FL übernehmen.")),
          settings (s), preview (s.theme),
          controls (s.theme, [this] { changed(); }, [this] (const ThemeFocus& f) { preview.setFocus (f); })
    {
        auto& t = settings.theme;
        using F = ThemeFocus;

        tabs.onChange = [this] (int i) { showTab (i); };
        addAndMakeVisible (tabs);

        // --- Themes
        auto& tpl = section (tabThemes, "Theme-Pack", de ("Anklicken = übernehmen. Mit der Maus drüberfahren = animierte Vorschau."));
        tpl.plain = true;
        tpl.addCustom (&packBar, 32 + 12);
        packBar.onResize = [this] { packTabs.setBounds (packBar.getLocalBounds().removeFromTop (32)); };
        packBar.addAndMakeVisible (packTabs);
        packTabs.onChange = [this] (int g) { gallery.showGroup (g); updateAdvancedHeight(); viewport.setViewPosition (0, 0); };
        tpl.addCustom (&gallery, 300);
        galleryRow = dynamic_cast<Ui::Row*> (gallery.getParentComponent());
        auto& own = section (tabThemes, "Dein Theme");
        own.add ("Name", de ("So heißt das Theme in FL."), &nameEdit, 240);
        own.add ("Zufalls-Theme", de ("Würfelt ein komplett neues Theme: harmonische Farben, Effekt, Bootlogo."), &randomBtn, 140);
        own.add ("Vorhandenes Theme", de ("Eine .flstheme-Datei öffnen und weiter bearbeiten."), &loadBtn, 140);

        // --- Farben
        auto& col = section (tabColours, "Farben");
        accent = std::make_unique<SwatchButton> ([&t] { return t.selected; },
                                                 [this, &t] (juce::Colour c) { t.selected = t.mute = t.stepEven = c; changed(); });
        second = std::make_unique<SwatchButton> ([&t] { return t.highlight; },
                                                 [this, &t] (juce::Colour c) { t.highlight = t.option = t.stepOdd = c; changed(); });
        textCol = std::make_unique<SwatchButton> ([&t] { return t.textColour; },
                                                  [this, &t] (juce::Colour c) { t.textColour = c; changed(); });
        accent->onHover = [this] { preview.setFocus ({ F::rack, F::stepsEven, 0, "Akzentfarbe" }); };
        second->onHover = [this] { preview.setFocus ({ F::toolbar, F::highlightButton, 0, "Zweitfarbe" }); };
        textCol->onHover = [this] { preview.setFocus ({ F::toolbar, F::text, 0, "Textfarbe" }); };
        col.add ("Akzentfarbe", de ("Auswahl, Mute-LEDs und Steps"), accent.get(), 150);
        col.add ("Zweitfarbe", "Buttons, Option-LEDs und jeder zweite Step-Block", second.get(), 150);
        col.add ("Textfarbe", {}, textCol.get(), 150);
        col.add ("Helligkeit", {}, &lightness, 260);
        col.add ("Kontrast", {}, &contrast, 260);

        // --- Holo Color Pack (zugeklappt, bis man es braucht)
        auto& holoSec = section (tabColours, "Holo Color Pack");
        holoSec.add ("Fertige Farben", juce::String ((int) Holo::library().size()) + de (" Farben zum Suchen, Kombinieren und Zuweisen."), &holoBtn, 140);
        holoBtn.onClick = [this] { showHolo (! holoRow->isVisible()); };
        holoSec.addCustom (&holo, 600);
        holoRow = dynamic_cast<Ui::Row*> (holo.getParentComponent());
        holo.onHeightChanged = [this] { if (holoRow != nullptr) updateAdvancedHeight(); };
        gallery.onWidthChanged = holo.onWidthChanged = [this]
        {
            if (holoRow == nullptr || inHeightUpdate) return;
            bool off = galleryRow->height != gallery.heightFor (gallery.getWidth()) || holoRow->height != holo.heightFor (holo.getWidth()) + 20;
            if (off) { inHeightUpdate = true; updateAdvancedHeight(); inHeightUpdate = false; }
        };

        // --- Hintergrund
        auto& bg = section (tabBackground, "Hintergrund in FL", de ("12 animierte Effekte, die es nur im FL Tool gibt"));
        bgBox.addItemList ({ "Logo auf dunklem Grund", "Logo auf Schwarz", "Logo leuchtend", "Eigenes Bild",
                             "Nur Farbe", "Video oder GIF", "Link" }, 1);
        bgBox.addSeparator();
        for (int i = 1; i <= HoloFx::effectCount; ++i)
            bgBox.addItem (juce::String::fromUTF8 ("★ ") + HoloFx::nameOf (HoloFx::byIndex (i)), FLTheme::firstEffectSource + i);
        bg.add ("Art", {}, &bgBox, 240);
        fxSpeedRow = bg.add ("Tempo", de ("Wie schnell sich der Effekt bewegt."), &fxSpeed, 260);
        fxColRow = bg.add ("In Theme-Farben", de ("Der Effekt läuft in deinen Theme-Farben statt in seinen eigenen."), &fxColours, 44);
        bgFileRow = bg.add ("Datei", {}, &bgFile, 300);
        bgLinkRow = bg.add ("Link", Media::supportedLinksText(), &bgLink, 0);
        bgNoteRow = bg.add ("Hinweis", {}, nullptr, 0);

        // --- FL-Start: Bootlogo
        auto& spl = section (tabBoot, "FL-Bootlogo", de ("Animiertes Startlogo direkt in FL Studio"));
        spl.add ("Eigenes FL-Bootlogo", de ("Ersetzt das FL-Studio-Logo beim Start. Der Startbildschirm vom FL Tool wird dann übersprungen, damit du dein Bootlogo siehst."), &splashOn, 44);
        splashRow = spl.add ("Eigenes Bild", de ("PNG, JPG oder GIF. Der Hintergrund wird automatisch entfernt."), &splashFile, 300);
        cutRow = spl.add (de ("Bildhintergrund entfernen"), de ("An: Nur das Motiv. Aus: Das ganze Bild."), &cutBtn, 44);
        bootSrcRow = spl.add ("Motiv", {}, &bootSrc, 240);
        bootTextRow = spl.add ("Text", de ("Wird in Chrom-Schrift gesetzt. Leer = Name des Themes."), &bootText, 240);
        bootStyleRow = spl.add ("Animation", {}, &bootStyle, 240);
        bootBackRow = spl.add ("Effekt dahinter", de ("Der animierte Hintergrund-Effekt läuft hinter dem Logo mit."), &bootBack, 44);
        splashNote = spl.add ("Hinweis", de ("Nach „In FL übernehmen“ erscheint dein Bootlogo beim nächsten FL-Start. Das FL Tool schaltet das Startbild in FL dafür selbst ein."), nullptr, 0);

        // --- FL-Start: Bootsound
        auto& snd = section (tabBoot, "Bootsound", de ("Läuft beim Start von FL – auch wenn der Startbildschirm übersprungen wird"));
        soundBox.addItemList (StartSound::builtInNames(), 1);
        soundBox.addItem ("Eigene Datei", AppSettings::soundChoiceFile + 1);
        soundBox.addItem ("Aus", AppSettings::soundChoiceOff + 1);
        snd.add ("Sound", {}, &soundBox, 240);
        soundFileRow = snd.add ("Datei", "WAV, AIFF, FLAC, OGG oder MP3", &soundFile, 300);
        soundPlayRow = snd.add (de ("Probehören"), {}, &soundPlay, 140);

        // --- Mehr: alle Einzelheiten, ein Bereich zur Zeit
        auto& adv = section (tabMore, "Feineinstellung", de ("Alles, was der Theme-Editor von FL kann."));
        adv.addCustom (&groupTabs, 32 + 20);
        groupTabs.onChange = [this] (int g) { controls.showGroup (g); updateAdvancedHeight(); };
        advancedRow = dynamic_cast<Ui::Row*> (adv.addCustom (&controls, 400)->getParentComponent());
        auto& prj = section (tabMore, "Projektvorlagen");
        prj.add ("Projekt als Vorlage", de ("Ein .flp-Projekt hinzufügen. In FL unter File → New from template."), &templateBtn, 140);

        // --- rechte Spalte
        install.setButtonText (de ("In FL übernehmen"));
        install.getProperties().set ("hot", true);
        Ui::caption (hint, 12.5f);
        Ui::caption (status, 12.5f, Theme::chrome);
        addAndMakeVisible (preview);
        addAndMakeVisible (bootPreview);
        addAndMakeVisible (install);
        addAndMakeVisible (hint);
        addAndMakeVisible (status);

        // --- Verhalten
        randomBtn.setButtonText (juce::String::fromUTF8 ("Würfeln"));
        randomBtn.onClick = [this] { applyTheme (ThemeGen::random (juce::Time::currentTimeMillis())); gallery.setSelected (-1); };
        nameEdit.setInputRestrictions (40);
        nameEdit.onTextChange = [this] { settings.theme.name = nameEdit.getText(); changed (false); };
        loadBtn.setButtonText (de ("Öffnen …"));
        loadBtn.onClick = [this] { loadTheme(); };
        for (auto* sl : { &lightness, &contrast })
        {
            sl->setSliderStyle (juce::Slider::LinearHorizontal);
            sl->setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
            sl->setRange (-128, 128, 1);
        }
        lightness.onValueChange = [this] { settings.theme.lightness = (int) lightness.getValue(); preview.setFocus ({ ThemeFocus::overview, ThemeFocus::none, 0, "Helligkeit" }); controls.refresh(); changed(); };
        contrast.onValueChange = [this] { settings.theme.contrast = (int) contrast.getValue(); preview.setFocus ({ ThemeFocus::overview, ThemeFocus::none, 0, "Kontrast" }); controls.refresh(); changed(); };

        bgBox.onChange = [this]
        {
            settings.theme.backgroundSource = juce::jlimit (0, FLTheme::lastSource, bgBox.getSelectedId() - 1);
            preview.setFocus ({ ThemeFocus::playlist, ThemeFocus::background, 0, "Hintergrund in FL" });
            if (settings.theme.backgroundSource == 3 && ! settings.theme.backgroundImage.existsAsFile()) pickBackground();
            if (settings.theme.backgroundSource == 5 && ! juce::File (settings.theme.backgroundMediaFile).existsAsFile()) pickBackground();
            refreshAll();
            changed();
        };
        bgFile.button.onClick = [this] { pickBackground(); };
        bgLink.setTextToShowWhenEmpty ("https://", Theme::dim);
        bgLink.onTextChange = [this] { settings.theme.backgroundLink = bgLink.getText().trim(); Media::markLink (bgLink); changed(); };

        fxSpeed.setSliderStyle (juce::Slider::LinearHorizontal);
        fxSpeed.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
        fxSpeed.setRange (0.25, 3.0, 0.05);
        fxSpeed.setTextValueSuffix ("x");
        fxSpeed.onValueChange = [this] { settings.theme.fxSpeed = (float) fxSpeed.getValue(); changed(); };
        fxColours.onClick = [this] { settings.theme.fxThemeColours = fxColours.getToggleState(); changed(); };
        bootSrc.addItemList ({ "OSTLERTEKKER-Logo", "Eigener Text", "Eigenes Bild" }, 1);
        bootSrc.onChange = [this]
        {
            settings.theme.bootSource = bootSrc.getSelectedId() - 1;
            if (settings.theme.bootSource == 2 && ! settings.theme.flSplashImage.existsAsFile()) pickSplash();
            refreshAll(); changed (false);
        };
        bootText.setInputRestrictions (24);
        bootText.setTextToShowWhenEmpty ("z. B. OSTLERTEKKER", Theme::dim);
        bootText.onTextChange = [this] { settings.theme.bootText = bootText.getText(); changed (false); };
        bootStyle.addItemList (FLTheme::bootStyleNames(), 1);
        bootStyle.onChange = [this] { settings.theme.bootStyle = bootStyle.getSelectedId() - 1; changed (false); };
        bootBack.onClick = [this] { settings.theme.bootBackdrop = bootBack.getToggleState(); changed (false); };
        soundBox.onChange = [this]
        {
            int k = soundBox.getSelectedId() - 1;
            settings.setSoundChoice (k);
            settings.save();
            if (k == AppSettings::soundChoiceFile && ! settings.sound.existsAsFile()) pickSound();
            refreshAll();
        };
        soundFile.button.onClick = [this] { pickSound(); };
        soundPlay.setButtonText (juce::String::fromUTF8 ("▶ Anhören"));
        soundPlay.onClick = [this]
        {
            tester.prepare (settings.sound, settings.volume, settings.builtInSound);
            tester.play();
        };

        splashOn.onClick = [this]
        {
            settings.theme.flSplashOn = splashOn.getToggleState();
            if (settings.theme.flSplashOn && settings.theme.bootSource == 2 && ! settings.theme.flSplashImage.existsAsFile()) pickSplash();
            refreshAll(); changed (false);
        };
        cutBtn.onClick = [this] { settings.theme.bootCutout = cutBtn.getToggleState(); changed (false); };
        bootPreview.onReady = [this] { showCutState(); };
        splashFile.button.onClick = [this] { pickSplash(); };
        install.onClick = [this] { installNow(); };
        templateBtn.setButtonText (de ("Hinzufügen …"));
        templateBtn.onClick = [this] { installTemplate(); };

        // Gewaehltes Theme gleich im richtigen Bereich zeigen
        int current = -1;
        for (int i = 0; i < gallery.count() && current < 0; ++i) if (FLTheme::preset (i).name == t.name) current = i;
        gallery.setSelected (current);
        packTabs.setSelected (current < 0 ? 0 : gallery.groupOf (current), false);
        gallery.showGroup (packTabs.getSelected());
        showHolo (false);
        showTab (tabThemes);
    }

    enum Tab { tabThemes, tabColours, tabBackground, tabBoot, tabMore };

    void showTab (int i)
    {
        tabs.setSelected (i, false);
        for (auto& [card, tab] : cards) card->setVisible (tab == i);
        preview.setVisible (i != tabBoot);                                  // rechts immer nur die Vorschau, die gerade zaehlt
        bootPreview.setVisible (i == tabBoot);
        preview.setFocus ({ i == tabBackground ? ThemeFocus::playlist : ThemeFocus::overview, ThemeFocus::none, 0, i == tabBackground ? "Hintergrund in FL" : "" });
        refreshAll();
        viewport.setViewPosition (0, 0);
    }
    int numTabs() const { return tabs.getNumItems(); }
    void showHolo (bool open)
    {
        holoRow->setVisible (open);
        holoBtn.setButtonText (open ? "Ausblenden" : "Anzeigen");
        updateAdvancedHeight();
    }

    void resized() override
    {
        Ui::Page::resized();
        tabs.setBounds (contentArea().withY (88).withHeight (32).withTrimmedRight (14));
        auto right = getLocalBounds().withTrimmedTop (88).withTrimmedBottom (24).removeFromRight (rightWidth()).withTrimmedRight (32);
        auto pic = right.removeFromTop ((int) (right.getWidth() * 0.6f));
        preview.setBounds (pic);
        bootPreview.setBounds (pic);
        right.removeFromTop (12);
        install.setBounds (right.removeFromTop (46));
        right.removeFromTop (10);
        hint.setBounds (right.removeFromTop (50));
        status.setBounds (right.removeFromTop (44));
    }

    void reload() { refreshAll(); preview.refreshBackground(); }

private:
    Ui::Card& section (int tab, const juce::String& title, const juce::String& hint = {}) { auto& c = form.section (title, hint); cards[&c] = tab; return c; }

    // Vorschau-Spalte waechst und schrumpft mit dem Fenster
    int rightWidth() const { return juce::jlimit (330, 500, (int) (getWidth() * 0.42f)); }

    juce::Rectangle<int> contentArea() const override
    {
        return getLocalBounds().withTrimmedTop (134).withTrimmedLeft (36).withTrimmedRight (rightWidth() + 6).withTrimmedBottom (30);
    }

    void refreshAll()
    {
        auto& t = settings.theme;
        nameEdit.setText (t.name, false);
        lightness.setValue (t.lightness, juce::dontSendNotification);
        contrast.setValue (t.contrast, juce::dontSendNotification);
        bgBox.setSelectedId (t.backgroundSource + 1, juce::dontSendNotification);
        int src = t.backgroundSource;
        bgFileRow->setVisible (src == 3 || src == 5);
        bgLinkRow->setVisible (src == 6);
        if (src == 3) bgFile.name.setText (t.backgroundImage.existsAsFile() ? t.backgroundImage.getFileName() : "Kein Bild", juce::dontSendNotification);
        if (src == 5) bgFile.name.setText (juce::File (t.backgroundMediaFile).existsAsFile() ? juce::File (t.backgroundMediaFile).getFileName()
                                                                                             : "Keine Datei", juce::dontSendNotification);
        bgLink.setText (t.backgroundLink, false);
        Media::markLink (bgLink);
        bgNoteRow->setVisible (src >= 5);
        fxSpeedRow->setVisible (t.effect() != HoloFx::Effect::none);
        fxColRow->setVisible (t.effect() != HoloFx::Effect::none);
        fxSpeed.setValue (t.fxSpeed, juce::dontSendNotification);
        fxColours.setToggleState (t.fxThemeColours, juce::dontSendNotification);
        bool fx = settings.theme.effect() != HoloFx::Effect::none;
        juce::ignoreUnused (fx);
       #if JUCE_MAC
        bgNoteRow->setDescription (de ("FL Studio für Mac kann keine bewegten Hintergründe anzeigen (mit FL 2026 geprüft). "
                                       "Dort erscheint ein Standbild des Effekts – unter Windows läuft er animiert in FL."));
       #else
        bgNoteRow->setDescription (de ("Läuft animiert direkt in FL. Nach „In FL übernehmen“ in FL einmal das Theme wählen (Options → Theme settings)."));
       #endif
        hint.setText (de ("Danach in FL: Options → Theme settings → Theme anklicken → Accept.\n"
                          "Nach Änderungen dort einmal neu anklicken."), juce::dontSendNotification);
        accent->repaint(); second->repaint(); textCol->repaint();
        controls.refresh();
        splashOn.setToggleState (t.flSplashOn, juce::dontSendNotification);
        const bool ownPicture = t.flSplashOn && t.bootSource == 2 && t.flSplashImage.existsAsFile();
        cutRow->setVisible (ownPicture);
        cutBtn.setToggleState (t.bootCutout, juce::dontSendNotification);
        splashNote->setVisible (t.flSplashOn);
        for (auto* r : { bootSrcRow, bootStyleRow, bootBackRow }) r->setVisible (t.flSplashOn);
        bootTextRow->setVisible (t.flSplashOn && t.bootSource == 1);
        bootSrc.setSelectedId (t.bootSource + 1, juce::dontSendNotification);
        bootText.setText (t.bootText, false);
        bootStyle.setSelectedId (t.bootStyle + 1, juce::dontSendNotification);
        bootBack.setToggleState (t.bootBackdrop, juce::dontSendNotification);
        int sk = settings.soundChoice();
        soundBox.setSelectedId (sk + 1, juce::dontSendNotification);
        soundFileRow->setVisible (sk == AppSettings::soundChoiceFile);
        soundPlayRow->setVisible (sk != AppSettings::soundChoiceOff);
        soundFile.name.setText (settings.sound.existsAsFile() ? settings.sound.getFileName() : juce::String ("Keine Datei"), juce::dontSendNotification);
        bootPreview.update (t);
        splashFile.name.setText (t.flSplashImage.existsAsFile() ? t.flSplashImage.getFileName() : juce::String ("Kein Bild"), juce::dontSendNotification);
        preview.refreshBackground();
        updateAdvancedHeight();
    }

    // Unter dem Schalter steht, was mit dem Bild passiert ist (sobald die Vorschau fertig ist)
    void showCutState()
    {
        const auto& t = settings.theme;
        if (t.usesOwnFLSplash() && t.bootSource == 2) cutRow->setDescription (CharmImage::describe (t.bootPicture().mode, Lang::english()));
    }

    void updateAdvancedHeight()
    {
        int w = juce::jmax (300, contentArea().getWidth() - 14 - 32);
        // Hoehe aus der echten Breite (die Zeile zieht innen Rand ab), sonst aus der geschaetzten
        if (advancedRow == nullptr) return;
        int gw = gallery.getWidth() > 0 ? gallery.getWidth() : w;
        int hw = holo.getWidth() > 0 ? holo.getWidth() : w;
        galleryRow->height = gallery.heightFor (gw);
        if (holoRow != nullptr) holoRow->height = holo.heightFor (hw) + 20;
        controls.setSize (w, controls.getHeight());
        advancedRow->height = controls.getHeight() + 20;
        relayout();
    }

    void changed (bool background = true)
    {
        presetDirty = true;
        pendingBoot = true;
        pendingBackground = pendingBackground || background;
        accent->repaint(); second->repaint(); textCol->repaint();
        preview.repaint();
        startTimer (250);
    }

    void timerCallback() override
    {
        stopTimer();
        if (pendingBackground) preview.refreshBackground();
        if (pendingBoot) bootPreview.update (settings.theme);
        pendingBoot = false;
        pendingBackground = false;
        settings.save();
    }

    void installNow()
    {
        settings.save();
        auto result = settings.theme.install (mainSize());
        auto boot = FLBootLogo::Outcome::unchanged;
        if (result.wasOk()) { boot = FLBootLogo::applyNow (settings.theme, settings.splashBoxByUs); settings.save(); }
        status.setColour (juce::Label::textColourId, result.wasOk() ? Theme::ok : Theme::warn);
        status.setText (result.wasOk() ? de ("✓ „") + settings.theme.name + de ("“ ist jetzt in FL verfügbar.")
                            + (FLLocator::simpleThemes() && (settings.theme.hasMovingBackground() || settings.theme.usesOwnFLSplash())
                                   ? " " + de ("Für ältere FL-Versionen mit stehendem Bild und FL-Startbild.") : juce::String())
                            + (boot == FLBootLogo::Outcome::flRunning && settings.theme.usesOwnFLSplash()
                                   ? " " + de ("FL läuft gerade: Beende FL und starte es danach über das FL Tool, dann kommt dein Bootlogo.") : juce::String()) : result.getErrorMessage(),
                        juce::dontSendNotification);
    }

    static juce::Point<int> mainSize()
    {
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            return { juce::roundToInt (d->totalArea.getWidth() * d->scale), juce::roundToInt (d->totalArea.getHeight() * d->scale) };
        return { 1920, 1080 };
    }

    void pickBackground()
    {
        bool video = settings.theme.backgroundSource == 5;
        chooser = std::make_unique<juce::FileChooser> (video ? de ("Video oder GIF wählen") : de ("Bild wählen"),
                     juce::File::getSpecialLocation (video ? juce::File::userMoviesDirectory : juce::File::userPicturesDirectory),
                     video ? "*.mp4;*.mov;*.m4v;*.webm;*.gif" : "*.png;*.jpg;*.jpeg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this, video] (const juce::FileChooser& fc)
            {
                if (! fc.getResult().existsAsFile()) return;
                if (video) settings.theme.backgroundMediaFile = fc.getResult().getFullPathName();
                else       settings.theme.backgroundImage = fc.getResult();
                refreshAll();
                changed();
            });
    }

public:
    void useBootImage (const juce::File& f)
    {
        auto& t = settings.theme;
        t.flSplashImage = FLBootLogo::keepCopy (f);
        t.flSplashOn = true; t.bootSource = 2; t.bootCutout = true;
        refreshAll();
        changed (false);
    }
private:
    void pickSplash()
    {
        chooser = std::make_unique<juce::FileChooser> (de ("Startbild wählen"), juce::File::getSpecialLocation (juce::File::userPicturesDirectory),
                                                       "*.png;*.jpg;*.jpeg;*.gif");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this] (const juce::FileChooser& fc)
            {
                if (fc.getResult().existsAsFile())
                {
                    if (! juce::ImageFileFormat::loadFrom (fc.getResult()).isValid())
                    {
                        status.setColour (juce::Label::textColourId, Theme::warn);
                        status.setText (de ("Dieses Bild kann nicht gelesen werden."), juce::dontSendNotification);
                        return;
                    }
                    useBootImage (fc.getResult());
                }
                else if (! settings.theme.flSplashImage.existsAsFile()) settings.theme.flSplashOn = false;
                refreshAll();
                changed (false);
            });
    }

    void loadTheme()
    {
        chooser = std::make_unique<juce::FileChooser> (de ("Theme öffnen"), FLTheme::themeFolder(), "*.flstheme");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (! f.existsAsFile()) return;
                settings.theme.fromFileText (f.loadFileAsString());
                settings.theme.name = f.getFileNameWithoutExtension();
                gallery.setSelected (-1);
                refreshAll();
                changed();
            });
    }

    void applyTheme (const FLTheme& fresh)
    {
        ThemeGen::applyKeepingFiles (settings.theme, fresh);
        refreshAll();
        changed();
    }

    void pickSound()
    {
        chooser = std::make_unique<juce::FileChooser> (de ("Bootsound wählen"), juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                       "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this] (const juce::FileChooser& fc)
            {
                if (fc.getResult().existsAsFile()) { settings.sound = fc.getResult(); settings.soundOn = true; settings.save(); }
                else if (! settings.sound.existsAsFile()) settings.setSoundChoice (settings.builtInSound);
                refreshAll();
            });
    }

public:
    // Test-Zugriff
    ThemeGen::Gallery& getGallery() { return gallery; }
    ThemeGen::BootPreview& getBootPreview() { return bootPreview; }
    HoloColorPack& getHolo() { return holo; }
    void testPick (int i) { gallery.setSelected (i); applyTheme (FLTheme::preset (i)); }
    void testRandom (juce::int64 seed) { applyTheme (ThemeGen::random (seed)); }
private:

    void installTemplate()
    {
        chooser = std::make_unique<juce::FileChooser> (de ("Projekt wählen"),
                     juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.flp");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this] (const juce::FileChooser& fc)
            {
                auto src = fc.getResult();
                if (! src.existsAsFile()) return;
                auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                               .getChildFile ("Image-Line/FL Studio/Projects/Templates").getChildFile (src.getFileNameWithoutExtension());
                dir.createDirectory();
                bool ok = src.copyFileTo (dir.getChildFile (src.getFileName()));
                status.setColour (juce::Label::textColourId, ok ? Theme::ok : Theme::warn);
                status.setText (ok ? de ("✓ Vorlage „") + src.getFileNameWithoutExtension() + de ("“ hinzugefügt.")
                                   : de ("Konnte die Vorlage nicht kopieren."), juce::dontSendNotification);
            });
    }

    AppSettings& settings;
    NanoUi::SegmentBar tabs { { "Themes", "Farben", "Hintergrund", "FL-Start", "Mehr" } }, packTabs { ThemeGen::Gallery::groupNames() },
                       groupTabs { ThemeControls::groupNames() };
    NanoUi::Holder packBar;
    std::map<Ui::Card*, int> cards;
    juce::TextButton holoBtn;
    ThemePreview preview;
    ThemeGen::Gallery gallery { [this] (int i) { applyTheme (FLTheme::preset (i)); } };
    ThemeGen::BootPreview bootPreview;
    HoloColorPack holo { settings.theme, *settings.file, [this] { refreshAll(); changed(); } };
    Ui::Row* holoRow = nullptr;
    bool inHeightUpdate = false;
    StartSound tester;
    ThemeControls controls;
    juce::ComboBox bgBox, bootSrc, bootStyle, soundBox;
    juce::Slider fxSpeed;
    juce::ToggleButton fxColours, bootBack;
    juce::TextEditor bootText;
    juce::TextButton randomBtn, soundPlay;
    Ui::FilePickRow soundFile;
    Ui::Row *galleryRow = nullptr, *fxSpeedRow = nullptr, *fxColRow = nullptr, *bootSrcRow = nullptr, *bootTextRow = nullptr, *bootStyleRow = nullptr,
            *bootBackRow = nullptr, *soundFileRow = nullptr, *soundPlayRow = nullptr;
    juce::TextEditor nameEdit, bgLink;
    juce::TextButton loadBtn, install, templateBtn;
    std::unique_ptr<SwatchButton> accent, second, textCol;
    juce::Slider lightness, contrast;
    Ui::FilePickRow bgFile, splashFile;
    juce::ToggleButton splashOn, cutBtn;
    juce::Label hint, status;
    Ui::Row *bgFileRow = nullptr, *bgLinkRow = nullptr, *bgNoteRow = nullptr, *advancedRow = nullptr, *splashRow = nullptr, *cutRow = nullptr, *splashNote = nullptr;
    bool pendingBackground = false, presetDirty = false, pendingBoot = false;
    std::unique_ptr<juce::FileChooser> chooser;
};
