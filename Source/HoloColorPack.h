#pragma once
#include <JuceHeader.h>
#include "HoloColors.h"
#include "FLTheme.h"
#include "Theme.h"
#include "Text.h"

// Holo Color Pack im FL-Design: Farben suchen, filtern, Favoriten, kopieren (HEX/RGB), einer Theme-Stelle
// zuweisen, eigene Kombination bauen und als Theme-Farben uebernehmen, Export als JSON / HEX / TXT.
class HoloColorPack : public juce::Component
{
public:
    // Wohin eine Farbe im Theme gehen kann
    enum Target { tAccent, tSecond, tText, tMeter0, tWave0 = tMeter0 + 6, tNote0 = tWave0 + 6, tGrid = tNote0 + 16, tCount };

    HoloColorPack (FLTheme& t, juce::PropertiesFile& p, std::function<void()> changedFn)
        : theme (t), props (p), onThemeChanged (std::move (changedFn))
    {
        loadLists();
        search.setTextToShowWhenEmpty (de ("Suchen … (Name oder #HEX)"), Theme::dim);
        search.onTextChange = [this] { refilter(); };
        filter.addItem ("Alle Farben", 1);
        filter.addItem ("Favoriten", 2);
        filter.addItem ("Meine Kombination", 3);
        filter.addSeparator();
        for (int i = 0; i < Holo::categories().size(); ++i) filter.addItem (Holo::categories()[i], 10 + i);
        filter.setSelectedId (1, juce::dontSendNotification);
        filter.onChange = [this] { refilter(); };

        copyHex.setButtonText ("HEX kopieren");
        copyRgb.setButtonText ("RGB kopieren");
        fav.setButtonText (juce::String::fromUTF8 ("☆ Favorit"));
        addCombo.setButtonText ("+ Kombination");
        assignBtn.setButtonText ("Zuweisen");
        comboToTheme.setButtonText (juce::String::fromUTF8 ("Kombination ins Theme"));
        clearCombo.setButtonText ("Kombination leeren");
        exportBtn.setButtonText (juce::String::fromUTF8 ("Exportieren …"));
        copyHex.onClick = [this] { if (sel >= 0) { juce::SystemClipboard::copyTextToClipboard (Holo::hexOf (Holo::library()[(size_t) sel])); flash ("HEX kopiert"); } };
        copyRgb.onClick = [this] { if (sel >= 0) { juce::SystemClipboard::copyTextToClipboard (Holo::rgbOf (Holo::library()[(size_t) sel])); flash ("RGB kopiert"); } };
        fav.onClick = [this] { toggleFavourite (sel); };
        addCombo.onClick = [this] { addToCombination (sel); };
        assignBtn.onClick = [this] { assign (sel, targetBox.getSelectedId() - 1); };
        comboToTheme.onClick = [this] { applyCombination(); };
        clearCombo.onClick = [this] { combination.clear(); saveLists(); refilter(); };
        exportBtn.onClick = [this] { exportMenu(); };

        targetBox.addItem ("Akzentfarbe", tAccent + 1);
        targetBox.addItem ("Zweitfarbe", tSecond + 1);
        targetBox.addItem ("Textfarbe", tText + 1);
        for (int i = 0; i < 6; ++i) targetBox.addItem ("Meter " + juce::String (i + 1), tMeter0 + i + 1);
        for (int i = 0; i < 6; ++i) targetBox.addItem ("Waveform " + juce::String (i + 1), tWave0 + i + 1);
        for (int i = 0; i < 16; ++i) targetBox.addItem ("Notenfarbe " + juce::String (i + 1), tNote0 + i + 1);
        targetBox.addItem ("Raster-Hintergrund", tGrid + 1);
        targetBox.setSelectedId (tAccent + 1, juce::dontSendNotification);

        for (auto* c : std::initializer_list<juce::Component*> { &search, &filter, &copyHex, &copyRgb, &fav, &addCombo, &targetBox, &assignBtn,
                                                                  &comboToTheme, &clearCombo, &exportBtn })
            addAndMakeVisible (c);
        refilter();
        select (0);
    }

    std::function<void()> onWidthChanged;
    int lastWidth = -1;
    static constexpr int tile = 62, gap = 8, labelH = 26, topH = 34, detailH = 150;

    int heightFor (int w) const
    {
        int cols = juce::jmax (1, (w + gap) / (tile + gap));
        int rows = (int) (shown.size() + (size_t) cols - 1) / cols;
        return topH + 10 + detailH + 12 + juce::jmax (1, rows) * (tile + labelH + gap) + 40 + 34;
    }
    std::function<void()> onHeightChanged;

    void resized() override
    {
        if (getWidth() != lastWidth)
        {
            lastWidth = getWidth();
            if (onWidthChanged) juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<HoloColorPack> (this)] { if (sp && sp->onWidthChanged) sp->onWidthChanged(); });
        }
        auto r = getLocalBounds();
        auto top = r.removeFromTop (topH);
        filter.setBounds (top.removeFromRight (210));
        top.removeFromRight (8);
        search.setBounds (top);
        r.removeFromTop (10);
        detail = r.removeFromTop (detailH);
        auto buttons = detail.reduced (12, 10).withTrimmedLeft (100 + 14).withTrimmedTop (42);
        auto rowA = buttons.removeFromTop (26);
        int half = (rowA.getWidth() - 8) / 2;
        copyHex.setBounds (rowA.removeFromLeft (half)); rowA.removeFromLeft (8); copyRgb.setBounds (rowA);
        buttons.removeFromTop (6);
        auto rowB = buttons.removeFromTop (26);
        fav.setBounds (rowB.removeFromLeft (half)); rowB.removeFromLeft (8); addCombo.setBounds (rowB);
        buttons.removeFromTop (6);
        auto rowC = buttons.removeFromTop (26);
        targetBox.setBounds (rowC.removeFromLeft (half)); rowC.removeFromLeft (8); assignBtn.setBounds (rowC);
        r.removeFromTop (12);
        auto bottom = r.removeFromBottom (30);
        exportBtn.setBounds (bottom.removeFromRight (juce::jmin (130, bottom.getWidth() / 4))); bottom.removeFromRight (8);
        clearCombo.setBounds (bottom.removeFromRight (juce::jmin (150, bottom.getWidth() * 2 / 5))); bottom.removeFromRight (8);
        comboToTheme.setBounds (bottom.removeFromRight (juce::jmin (230, bottom.getWidth())));
        r.removeFromBottom (4);
        comboArea = r.removeFromBottom (30);                // eigene Zeile: war in schmalen Fenstern nicht zu sehen
        grid = r.withTrimmedBottom (8);
    }

    void paint (juce::Graphics& g) override
    {
        // Detailkarte
        g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawRoundedRectangle (detail.toFloat().reduced (0.5f), 12.0f, 1.0f);
        if (sel >= 0)
        {
            const auto& d = Holo::library()[(size_t) sel];
            auto sw = detail.reduced (12).removeFromLeft (100).toFloat();
            paintSwatch (g, sw, Holo::colourOf (d), 10.0f);
            auto t = detail.reduced (12, 10).withTrimmedLeft (100 + 14);
            g.setColour (Theme::chrome); g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
            g.drawText (d.name, t.removeFromTop (20), juce::Justification::centredLeft);
            g.setColour (Theme::dim); g.setFont (juce::FontOptions (12.0f));
            g.drawText (Holo::hexOf (d) + "    RGB " + Holo::rgbOf (d) + "    " + Lang::tr (Holo::categoryOf (d)), t.removeFromTop (18), juce::Justification::centredLeft);
        }
        if (status.isNotEmpty() && juce::Time::getMillisecondCounter() < statusUntil)
        {
            g.setColour (juce::Colour (0xff30d158)); g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (status, detail.reduced (14, 10), juce::Justification::topRight);
        }

        // Kacheln
        for (size_t k = 0; k < shown.size(); ++k)
        {
            int i = shown[k];
            const auto& d = Holo::library()[(size_t) i];
            auto r = tileRect ((int) k).toFloat();
            auto sw = r.removeFromTop ((float) tile);
            paintSwatch (g, sw, Holo::colourOf (d), 9.0f);
            if (i == sel) { g.setColour (juce::Colours::white); g.drawRoundedRectangle (sw.reduced (1.0f), 9.0f, 2.5f); }
            if (isFavourite (i)) { g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (12.0f)); g.drawText (juce::String::fromUTF8 ("★"), sw.reduced (4).toNearestInt(), juce::Justification::topRight); }
            g.setColour (Theme::chrome.withAlpha (0.85f)); g.setFont (juce::FontOptions (9.5f));
            g.drawFittedText (d.name, r.toNearestInt(), juce::Justification::centredTop, 2, 0.8f);
        }
        if (shown.empty())
        {
            g.setColour (Theme::dim); g.setFont (juce::FontOptions (13.0f));
            g.drawText (filter.getSelectedId() == 2 ? juce::String::fromUTF8 ("Noch keine Favoriten – Farbe wählen und ☆ drücken.")
                        : filter.getSelectedId() == 3 ? juce::String::fromUTF8 ("Noch keine Kombination – Farbe wählen und „+ Kombination“.")
                        : juce::String::fromUTF8 ("Keine Farbe gefunden."), grid.withHeight (60), juce::Justification::centred);
        }
        // Kombination
        auto ca = comboArea.toFloat();
        g.setColour (Theme::dim); g.setFont (juce::FontOptions (11.0f));
        g.drawText (Lang::tr ("Kombination:"), ca.removeFromLeft (84), juce::Justification::centredLeft);
        for (size_t k = 0; k < combination.size(); ++k)
            paintSwatch (g, juce::Rectangle<float> (ca.getX() + k * 26.0f, ca.getY() + 3, 22, 22), Holo::colourOf (Holo::library()[(size_t) combination[k]]), 5.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (size_t k = 0; k < shown.size(); ++k)
            if (tileRect ((int) k).contains (e.getPosition()))
            {
                select (shown[k]);
                if (e.getNumberOfClicks() > 1) assign (sel, targetBox.getSelectedId() - 1);    // Doppelklick = gleich zuweisen
                return;
            }
        auto ca = comboArea.withTrimmedLeft (84);
        for (size_t k = 0; k < combination.size(); ++k)
            if (juce::Rectangle<int> (ca.getX() + (int) k * 26, ca.getY() + 3, 22, 22).contains (e.getPosition()))
            {
                combination.erase (combination.begin() + (long) k);                              // Klick auf Farbe in der Kombination = entfernen
                saveLists(); refilter();
                return;
            }
    }

    // ---------- Aktionen (auch fuer Tests)
    void select (int i)
    {
        sel = i;
        fav.setButtonText (isFavourite (i) ? juce::String::fromUTF8 ("★ Favorit") : juce::String::fromUTF8 ("☆ Favorit"));
        repaint();
    }
    int selected() const { return sel; }
    const std::vector<int>& visible() const { return shown; }
    const std::vector<int>& getCombination() const { return combination; }
    void setSearch (const juce::String& s) { search.setText (s, false); refilter(); }
    void setFilter (int id) { filter.setSelectedId (id, juce::sendNotificationSync); }

    void toggleFavourite (int i)
    {
        if (i < 0) return;
        auto it = std::find (favourites.begin(), favourites.end(), i);
        if (it != favourites.end()) favourites.erase (it); else favourites.push_back (i);
        saveLists(); select (i); refilter();
    }
    bool isFavourite (int i) const { return std::find (favourites.begin(), favourites.end(), i) != favourites.end(); }

    void addToCombination (int i)
    {
        if (i < 0 || combination.size() >= 12 || std::find (combination.begin(), combination.end(), i) != combination.end()) return;
        combination.push_back (i);
        saveLists(); refilter(); flash ("Zur Kombination");
    }

    void assign (int i, int target)
    {
        if (i < 0 || target < 0 || target >= tCount) return;
        auto c = Holo::colourOf (Holo::library()[(size_t) i]);
        if (target == tAccent) theme.selected = theme.mute = theme.stepEven = c;
        else if (target == tSecond) theme.highlight = theme.option = theme.stepOdd = c;
        else if (target == tText) theme.textColour = c;
        else if (target < tWave0) theme.meters[target - tMeter0] = c;
        else if (target < tNote0) theme.waveColours[target - tWave0] = c;
        else if (target < tGrid) { fillNotesIfNeeded(); theme.noteColours[target - tNote0] = c; theme.useNoteColours = true; }
        else for (auto* gr : { &theme.pianoRoll, &theme.playlist, &theme.eventEditor }) { gr->back = c; gr->custom = true; }
        flash ("Zugewiesen");
        if (onThemeChanged) onThemeChanged();
    }

    // Kombination auf das Theme verteilen: 1. Akzent, 2. Zweitfarbe, Meter/Waves als Verlauf, Notenfarben reihum
    void applyCombination()
    {
        if (combination.size() < 2) { flash ("Mindestens 2 Farben"); return; }
        auto col = [this] (size_t k) { return Holo::colourOf (Holo::library()[(size_t) combination[k % combination.size()]]); };
        auto along = [&] (float x)
        {
            float p = x * (float) (combination.size() - 1);
            size_t a = (size_t) std::floor (p);
            return col (a).interpolatedWith (col (juce::jmin (a + 1, combination.size() - 1)), p - (float) a);
        };
        theme.selected = theme.mute = theme.stepEven = col (0);
        theme.highlight = theme.option = theme.stepOdd = col (1);
        for (int k = 0; k < 6; ++k) { theme.meters[k] = along (k / 5.0f); theme.waveColours[k] = along (k / 5.0f); }
        for (int k = 0; k < 16; ++k) theme.noteColours[k] = col ((size_t) k);
        theme.useNoteColours = true;
        flash ("Kombination im Theme");
        if (onThemeChanged) onThemeChanged();
    }

    // Export: das, was gerade gezeigt wird (Alle / Favoriten / Kombination / Kategorie)
    juce::String exportText (int format) const
    {
        auto title = filter.getText().isNotEmpty() ? filter.getText() : juce::String ("Alle Farben");
        return format == 0 ? Holo::toJson (shown, title) : format == 1 ? Holo::toHexList (shown) : Holo::toText (shown, title);
    }

private:
    void paintSwatch (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float radius)
    {
        // Farbe mit leichtem Holo-Schimmer oben (nur in der Vorschau, die Farbe selbst bleibt exakt)
        g.setColour (c); g.fillRoundedRectangle (r, radius);
        juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.22f), r.getX(), r.getY(), juce::Colours::transparentWhite, r.getX(), r.getCentreY(), false);
        g.setGradientFill (sheen); g.fillRoundedRectangle (r.withHeight (r.getHeight() * 0.5f), radius);
        g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    }

    juce::Rectangle<int> tileRect (int k) const
    {
        int cols = juce::jmax (1, (grid.getWidth() + gap) / (tile + gap));
        return { grid.getX() + (k % cols) * (tile + gap), grid.getY() + (k / cols) * (tile + labelH + gap), tile, tile + labelH };
    }

    void refilter()
    {
        shown.clear();
        int id = filter.getSelectedId();
        auto q = search.getText().trim().toLowerCase().removeCharacters ("#");
        auto matches = [&] (int i)
        {
            if (q.isEmpty()) return true;
            const auto& d = Holo::library()[(size_t) i];
            return juce::String (d.name).toLowerCase().contains (q) || Holo::hexOf (d).toLowerCase().contains (q);
        };
        if (id == 2) { for (int i : favourites) if (matches (i)) shown.push_back (i); }
        else if (id == 3) { for (int i : combination) if (matches (i)) shown.push_back (i); }
        else
            for (int i = 0; i < (int) Holo::library().size(); ++i)
                if ((id < 10 || Holo::library()[(size_t) i].category == id - 10) && matches (i)) shown.push_back (i);
        if (onHeightChanged) onHeightChanged();
        repaint();
    }

    void fillNotesIfNeeded()
    {
        if (theme.useNoteColours) return;
        for (int k = 0; k < 16; ++k) theme.noteColours[k] = juce::Colour::fromHSV ((float) k / 16.0f, 0.55f, 0.95f, 1.0f);   // Start: Regenbogen
    }

    void flash (const juce::String& s) { status = s; statusUntil = juce::Time::getMillisecondCounter() + 1500; repaint(); juce::Timer::callAfterDelay (1600, [sp = juce::Component::SafePointer<HoloColorPack> (this)] { if (sp) sp->repaint(); }); }

    static juce::String join (const std::vector<int>& v) { juce::StringArray s; for (int i : v) s.add (Holo::library()[(size_t) i].name); return s.joinIntoString ("|"); }
    static std::vector<int> split (const juce::String& t)
    {
        std::vector<int> v;
        for (auto& n : juce::StringArray::fromTokens (t, "|", "")) if (int i = Holo::indexOf (n); i >= 0) v.push_back (i);
        return v;
    }
    void loadLists() { favourites = split (props.getValue ("holo.favourites")); combination = split (props.getValue ("holo.combination")); }
    void saveLists() { props.setValue ("holo.favourites", join (favourites)); props.setValue ("holo.combination", join (combination)); props.saveIfNeeded(); }

    void exportMenu()
    {
        juce::PopupMenu m;
        m.addItem (1, "Als JSON speichern");
        m.addItem (2, "Als HEX-Liste speichern");
        m.addItem (3, "Als Text (Name, HEX, RGB) speichern");
        m.addSeparator();
        m.addItem (4, "HEX-Liste in die Zwischenablage");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&exportBtn), [this] (int r)
        {
            if (r == 4) { juce::SystemClipboard::copyTextToClipboard (exportText (1)); flash ("HEX-Liste kopiert"); return; }
            if (r < 1 || r > 3) return;
            auto ext = r == 1 ? ".json" : r == 2 ? "_hex.txt" : ".txt";
            auto start = juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile ("Holo Color Pack" + juce::String (ext));
            chooser = std::make_unique<juce::FileChooser> ("Farben exportieren", start, r == 1 ? "*.json" : "*.txt");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                [this, r] (const juce::FileChooser& fc)
                {
                    auto f = fc.getResult();
                    if (f == juce::File()) return;
                    if (f.replaceWithText (exportText (r - 1), false, false, "\n")) flash ("Gespeichert");
                });
        });
    }

    FLTheme& theme;
    juce::PropertiesFile& props;
    std::function<void()> onThemeChanged;
    juce::TextEditor search;
    juce::ComboBox filter, targetBox;
    juce::TextButton copyHex, copyRgb, fav, addCombo, assignBtn, comboToTheme, clearCombo, exportBtn;
    std::vector<int> shown, favourites, combination;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> detail, grid, comboArea;
    juce::String status;
    juce::uint32 statusUntil = 0;
    int sel = -1;
};
