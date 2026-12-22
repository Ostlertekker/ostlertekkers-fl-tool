#pragma once
#include <JuceHeader.h>
#include "Theme.h"
#include "Text.h"
#include "Ui.h"
#include "NanoWidgets.h"
#include "KorgCore.h"
#include "KorgDesign.h"
#include "KorgDesignUi.h"
#include <optional>

// KORG CUSTOM LAB - Seite im FL Tool (gleicher Aufbau wie die uebrigen Seiten: Titel, Reiter, Karten).
// Stufe 1/2/5/6: Geraete, Firmware-Zentrum, Analyse, Installations-Assistent, Sicherung/Recovery, Doku, Projekte.
namespace KorgUi
{
    // Liste von Eintraegen mit Status-Plakette und Quelle (klickbar)
    class FactList : public juce::Component
    {
    public:
        struct Item { juce::String heading, text, source, sourceTitle; Korg::Status status = Korg::Status::unknown; bool showStatus = true; };
        void setItems (std::vector<Item> it) { items = std::move (it); layoutCache = -1; repaint(); }
        int count() const { return (int) items.size(); }
        int idealHeight (int w) const
        {
            int h = 0;
            for (auto& it : items) h += itemHeight (it, w);
            return juce::jmax (24, h);
        }
        void paint (juce::Graphics& g) override
        {
            int y = 0;
            links.clear();
            if (items.empty())
            {
                g.setColour (Theme::dim); g.setFont (juce::FontOptions (12.5f));
                g.drawText (de ("Keine Einträge."), 0, 0, getWidth(), 24, juce::Justification::centredLeft);
            }
            for (auto& it : items)
            {
                int h = itemHeight (it, getWidth());
                auto r = juce::Rectangle<int> (0, y, getWidth(), h).reduced (0, 5);
                if (it.showStatus)
                {
                    auto lbl = Korg::statusLabel (it.status);
                    juce::GlyphArrangement ga; ga.addLineOfText (juce::FontOptions (10.5f, juce::Font::bold), lbl, 0, 0);
                    float pw = ga.getBoundingBox (0, -1, true).getWidth() + 16;
                    auto pill = juce::Rectangle<float> ((float) r.getRight() - pw, (float) r.getY(), pw, 18.0f);
                    g.setColour (Korg::statusColour (it.status).withAlpha (0.18f)); g.fillRoundedRectangle (pill, 9.0f);
                    g.setColour (Korg::statusColour (it.status)); g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
                    g.drawText (lbl, pill, juce::Justification::centred);
                }
                auto tr = r.withTrimmedRight (it.showStatus ? 130 : 0);
                if (it.heading.isNotEmpty())
                {
                    g.setColour (Theme::chrome); g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
                    g.drawText (it.heading, tr.removeFromTop (18), juce::Justification::centredLeft, true);
                }
                g.setColour (it.heading.isNotEmpty() ? Theme::dim : Theme::chrome); g.setFont (juce::FontOptions (12.5f));
                int th = textHeight (it.text, tr.getWidth());
                g.drawFittedText (it.text, tr.removeFromTop (th), juce::Justification::topLeft, 20, 1.0f);
                if (it.source.isNotEmpty())
                {
                    auto lr = tr.removeFromTop (17);
                    g.setColour (juce::Colour (0xff0a84ff)); g.setFont (juce::FontOptions (11.5f));
                    auto t = de ("Quelle: ") + (it.sourceTitle.isNotEmpty() ? it.sourceTitle : it.source);
                    g.drawText (t, lr, juce::Justification::centredLeft, true);
                    links.push_back ({ lr.withWidth (juce::jmin (lr.getWidth(), (int) (t.length() * 6.6f) + 10)), it.source });
                }
                y += h;
            }
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            for (auto& [r, url] : links)
                if (r.contains (e.getPosition()) && url.startsWith ("https://")) { juce::URL (url).launchInDefaultBrowser(); return; }
        }
        void mouseMove (const juce::MouseEvent& e) override
        {
            bool over = false; for (auto& l : links) over |= l.first.contains (e.getPosition());
            setMouseCursor (over ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        }
        const std::vector<Item>& getItems() const { return items; }
    private:
        static int textHeight (const juce::String& t, int w)
        {
            if (t.isEmpty()) return 0;
            juce::AttributedString as; as.append (t, juce::FontOptions (12.5f), Theme::chrome); as.setWordWrap (juce::AttributedString::byWord);
            juce::TextLayout tl; tl.createLayout (as, (float) juce::jmax (100, w));
            return (int) std::ceil (tl.getHeight()) + 2;
        }
        int itemHeight (const Item& it, int w) const
        {
            int tw = w - (it.showStatus ? 130 : 0);
            return 10 + (it.heading.isNotEmpty() ? 18 : 0) + textHeight (it.text, tw) + (it.source.isNotEmpty() ? 17 : 0);
        }
        std::vector<Item> items;
        std::vector<std::pair<juce::Rectangle<int>, juce::String>> links;
        int layoutCache = -1;
    };

    // Einfache Auswahlliste
    class SimpleList : public juce::Component, private juce::ListBoxModel
    {
    public:
        SimpleList() { box.setModel (this); box.setRowHeight (30); box.setColour (juce::ListBox::backgroundColourId, Theme::panel); addAndMakeVisible (box); }
        void setRows (juce::StringArray main, juce::StringArray sub = {}) { a = std::move (main); b = std::move (sub); box.updateContent(); box.repaint(); }
        int selected() const { return box.getSelectedRow(); }
        void select (int r) { box.selectRow (r); }
        std::function<void (int)> onSelect, onDouble;
        void resized() override { box.setBounds (getLocalBounds()); }
        int getNumRows() override { return a.size(); }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool sel) override
        {
            if (sel) { g.setColour (Theme::control); g.fillRoundedRectangle (2.0f, 1.0f, (float) w - 4, (float) h - 2, 6.0f); }
            g.setColour (Theme::chrome); g.setFont (juce::FontOptions (13.0f));
            g.drawText (a[row], 10, 0, w / 2, h, juce::Justification::centredLeft, true);
            g.setColour (Theme::dim); g.setFont (juce::FontOptions (11.5f));
            g.drawText (b[row], w / 2, 0, w / 2 - 10, h, juce::Justification::centredRight, true);
        }
        void selectedRowsChanged (int r) override { if (onSelect) onSelect (r); }
        void listBoxItemDoubleClicked (int r, const juce::MouseEvent&) override { if (onDouble) onDouble (r); }
        juce::ListBox box;
    private:
        juce::StringArray a, b;
    };

    // Abweichungs-Karte eines Dateivergleichs
    class DiffMap : public juce::Component
    {
    public:
        std::vector<float> map;
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat();
            g.setColour (Theme::control.darker (0.3f)); g.fillRoundedRectangle (r, 5.0f);
            if (map.empty()) return;
            float w = r.getWidth() / (float) map.size();
            for (size_t i = 0; i < map.size(); ++i)
                if (map[i] > 0)
                {
                    g.setColour (juce::Colour (0xffff9f0a).withAlpha (0.25f + 0.75f * map[i]));
                    g.fillRect (r.getX() + w * (float) i, r.getY() + 2, juce::jmax (1.0f, w), r.getHeight() - 4);
                }
        }
    };
}

class KorgLabPage : public Ui::Page
{
public:
    KorgLabPage()
        : Ui::Page ("KORG CUSTOM LAB", de ("Electribe-Geräte, Firmware, Analyse, Installation und Sicherungen – mit Quellen. Unabhängiges Tool, kein KORG-Produkt."))
    {
        for (auto& p : Korg::profiles()) deviceBox.addItem (p.name + "  (" + p.variant + ")", deviceBox.getNumItems() + 1);
        deviceBox.onChange = [this] { setDevice (deviceBox.getSelectedItemIndex()); };
        tabs.onChange = [this] (int i) { if (i >= 0 && i < (int) tabIds.size()) showTab (tabIds[(size_t) i]); };
        addAndMakeVisible (tabs);
        addAndMakeVisible (deviceBox);
        loadState();
        buildOverview(); buildDevice(); buildFirmware(); buildAnalysis(); buildInstall(); buildBackup(); buildDocs(); buildProjects(); buildLook(); buildPixel(); buildPatches();
        loadLook();
        deviceBox.setSelectedItemIndex (deviceIndex, juce::dontSendNotification);
        refreshAll();
        showTab (tabOverview);
    }
    ~KorgLabPage() override { poll.stopTimer(); for (auto* d : downloads) d->cancel(); downloads.clear(); stopPlayback(); saveLook(); if (project.valid()) Korg::saveProject (project); }

    enum { tabOverview, tabDevice, tabFirmware, tabAnalysis, tabInstall, tabBackup, tabDocs, tabProjects, tabLook, tabPixel, tabPatches };
    void showTab (int t)
    {
        updateTabs();
        if (std::find (tabIds.begin(), tabIds.end(), t) == tabIds.end()) t = tabOverview;
        current = t;
        tabs.setSelected ((int) (std::find (tabIds.begin(), tabIds.end(), t) - tabIds.begin()), false);
        for (auto& [card, tab] : cardTab) card->setVisible (tab == t);
        if (t != tabPixel) stopPlayback();
        if (checkCard != nullptr && ! project.valid()) checkCard->setVisible (false);   // Checkliste braucht ein Projekt
        refreshAll();
        relayout();
    }
    int currentTab() const { return current; }
    bool tabAvailable (int t) const { return std::find (tabIds.begin(), tabIds.end(), t) != tabIds.end(); }
    // Reiter aus den Geraete-Funktionen: Installation nur, wenn ein Ablauf belegt ist
    void updateTabs()
    {
        static const char* names[] = { "Übersicht", "Gerät", "Firmware", "Analyse", "Installation", "Sicherung", "Doku", "Projekte", "Look", "Pixel-Studio", "Patches" };
        std::vector<int> ids;
        for (int t = tabOverview; t <= tabPatches; ++t)
            if (t != tabInstall || device().offers ("install_guide")) ids.push_back (t);
        if (ids == tabIds) return;
        tabIds = ids;
        juce::StringArray n; for (int t : ids) n.add (juce::String::fromUTF8 (names[t]));
        tabs.setItems (n);
    }

    // ------------------------------------------------ fuer Tests und Schnellaktionen
    bool autoConfirm = false;                                  // Tests: Warnungen als bestaetigt behandeln
    const Korg::Profile& device() const { return Korg::profiles()[(size_t) deviceIndex]; }
    void setDevice (int i)
    {
        deviceIndex = juce::jlimit (0, (int) Korg::profiles().size() - 1, i);
        deviceBox.setSelectedItemIndex (deviceIndex, juce::dontSendNotification);
        if (project.valid() && project.device != device().id)
        {
            project.device = device().id; project.firmwareVersion = {};
            Korg::saveProject (project);                       // Autosave
        }
        saveState();
        showTab (current);
    }
    void importFirmwareFile (const juce::File& f)
    {
        safety (de ("Firmware importieren"), de ("Die Datei wird unverändert und schreibgeschützt ins Archiv von ") + device().name + de (" kopiert. Das Original bleibt, wo es ist."), [this, f]
        {
            Korg::ArchiveItem it;
            auto err = Korg::importFirmware (f, device(), &it);
            lastMessage = err.isEmpty() ? de ("Importiert: ") + f.getFileName() : de ("Import: ") + err;
            refreshAll(); relayout();
            if (err.isEmpty()) analyseFile (it.file);
        });
    }
    void analyseFile (const juce::File& f)
    {
        analysedFile = f;
        analysis = Korg::analyse (f, device().id);
        hexOffset = 0;
        compareInfo.clear(); diffMap.map.clear(); diffMap.repaint();
        refreshAnalysis();
        if (currentTab() != tabAnalysis) showTab (tabAnalysis);
    }
    void compareWith (const juce::File& other)
    {
        if (! analysedFile.existsAsFile()) return;
        auto c = Korg::compareFiles (analysedFile, other);
        diffMap.map = c.map; diffMap.repaint();
        compareInfo = c.identical() ? de ("Identisch mit ") + other.getFileName()
                    : juce::String (c.differing) + de (" von ") + juce::String (c.compared) + de (" Bytes unterschiedlich (")
                      + juce::String (100.0 * (double) c.differing / (double) juce::jmax ((juce::int64) 1, c.compared), 2) + Korg::u8 (" %)  ·  ")
                      + juce::String (c.sizeA) + " / " + juce::String (c.sizeB) + " Bytes";
        if (! c.firstDiffs.empty())
        {
            compareInfo << de ("\nErste Abweichungen bei: ");
            for (size_t i = 0; i < juce::jmin ((size_t) 8, c.firstDiffs.size()); ++i) compareInfo << "0x" << juce::String::toHexString (c.firstDiffs[i]).toUpperCase() << "  ";
        }
        compareLabel.setText (compareInfo, juce::dontSendNotification);
        Korg::log ("Vergleich: " + analysedFile.getFileName() + " <-> " + other.getFileName() + ": " + juce::String (c.differing) + " Bytes verschieden");
        relayout();
    }
    void backupFolderNow (const juce::File& folder)
    {
        safety (de ("Sicherung"), de ("Der Ordner wird nur gelesen und als ZIP mit Prüfsummen gesichert. Auf der Karte wird nichts verändert."), [this, folder]
        {
            Korg::Backup b;
            auto err = Korg::backupFolder (folder, device().name + " " + folder.getFileName(), &b);
            lastMessage = err.isEmpty() ? de ("Gesichert: ") + juce::String (b.files) + de (" Dateien") : de ("Sicherung: ") + err;
            refreshAll(); relayout();
        });
    }
    Korg::Project& currentProject() { return project; }
    void newProject (const juce::String& name)
    {
        auto p = Korg::createProject (name.trim().isEmpty() ? device().name + " Projekt" : name, device().id);
        if (p.valid()) openProject (p);
    }
    void openProject (const Korg::Project& p)
    {
        if (project.valid()) Korg::saveProject (project);
        saveLook();
        project = p;
        for (int i = 0; i < (int) Korg::profiles().size(); ++i) if (Korg::profiles()[(size_t) i].id == p.device) deviceIndex = i;
        deviceBox.setSelectedItemIndex (deviceIndex, juce::dontSendNotification);
        loadLook();
        saveState(); refreshAll(); relayout();
    }
    void toggleStep (int i)
    {
        if (! project.valid() || i < 0 || i >= (int) installSteps.getItems().size()) return;
        auto key = device().id + ":" + installSteps.getItems()[(size_t) i].heading;
        if (project.checklist.contains (key)) project.checklist.removeString (key); else project.checklist.add (key);
        Korg::saveProject (project);
        refreshInstall();
    }
    juce::String reportText() const { return reportBox.getText(); }
    void setAdvanced (bool on) { advanced = on; advancedToggle.setToggleState (on, juce::dontSendNotification); refreshAll(); relayout(); }
    // Normale Ansicht: nur Belegtes. Unbekanntes, Experimentelles und Nicht-Unterstuetztes nur unter "Erweiterte Infos".
    std::vector<KorgUi::FactList::Item> shown (std::vector<KorgUi::FactList::Item> in) const
    {
        if (advanced) return in;
        in.erase (std::remove_if (in.begin(), in.end(), [] (const KorgUi::FactList::Item& it)
                  { return it.status == Korg::Status::unknown && it.showStatus ? true
                         : it.status == Korg::Status::unsupported || it.status == Korg::Status::experimental; }), in.end());
        return in;
    }
    juce::String overviewText() const { juce::String s; for (auto& it : overviewList.getItems()) s << it.heading << ": " << it.text << "\n"; return s; }
    const KorgUi::FactList& installList() const { return installSteps; }
    const KorgUi::FactList& docsList() const { return docsFacts; }
    Korg::Design& getDesign() { return design; }
    Korg::LabTheme& getTheme() { return theme; }
    KorgUi::PixelCanvas& getCanvas() { return canvas; }
    KorgUi::DevicePreview& getPreview() { return preview; }
    juce::String getThemeName() const { return themeName; }
    void setDeviceLabel (const juce::String& t) { labelEdit.setText (t, juce::dontSendNotification); deviceLabel = t; lookChanged(); }
    void applyThemeByName (const juce::String& n)
    {
        for (auto& t : allThemes()) if (t.name == n) { theme = t.builtIn && t.name == juce::String::fromUTF8 ("Classic Electribe") ? Korg::originalTheme (device().id) : t; themeName = t.name; break; }
        lookChanged();
    }
    void setElementColour (int element, juce::Colour c)
    {
        juce::Colour* targets[] = { &theme.body, &theme.panel, &theme.display, &theme.led, &theme.knob, &theme.label };
        if (element < 0 || element >= KorgUi::DevicePreview::numElements) return;
        *targets[element] = c;
        if (element == KorgUi::DevicePreview::display) theme.displayText = c.contrasting (0.8f);
        if (! themeName.endsWith (de (" (geändert)"))) themeName << de (" (geändert)");
        lookChanged();
    }
    bool saveThemeAs (const juce::String& n)
    {
        auto t = theme; t.name = Korg::uniqueThemeName (n); t.builtIn = false;
        if (! Korg::saveTheme (t)) return false;
        theme = t; themeName = t.name; lookChanged(); return true;
    }
    void importImageFile (const juce::File& f)
    {
        juce::String err;
        auto img = Korg::loadImageFile (f, &err);
        if (! img.isValid()) { pixelMessage (err); return; }
        history.push (design);
        Korg::importImage (design, canvas.frame, img, (Korg::Fit) juce::jmax (0, fitBox.getSelectedItemIndex()), ditherToggle.getToggleState());
        pixelMessage (de ("Bild importiert: ") + f.getFileName() + (f.hasFileExtension ("gif") ? de (" (bei GIF nur das erste Bild)") : juce::String()));
        designChanged();
    }
    void importSequence (const juce::Array<juce::File>& files)
    {
        auto sorted = files; struct Cmp { static int compareElements (const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural (b.getFileName()); } } cmp;
        sorted.sort (cmp);
        history.push (design);
        int n = 0;
        for (auto& f : sorted)
        {
            if (design.numFrames() >= 256) break;
            auto img = Korg::loadImageFile (f);
            if (! img.isValid()) continue;
            int at = n == 0 ? canvas.frame : design.addFrame (canvas.frame, false);
            canvas.frame = at;
            Korg::importImage (design, at, img, (Korg::Fit) juce::jmax (0, fitBox.getSelectedItemIndex()), ditherToggle.getToggleState());
            ++n;
        }
        pixelMessage (juce::String (n) + de (" Bild(er) als Animation importiert"));
        designChanged();
    }
    int exportDesignTo (const juce::File& folder, int scale) { int n = Korg::exportDesign (design, folder, scale); pixelMessage (juce::String (n) + de (" Datei(en) exportiert nach ") + folder.getFullPathName()); return n; }
    Korg::Patch createPatchNow (const juce::String& desc, const juce::String& author)
    {
        auto p = Korg::createPatch (device().id, project.firmwareVersion, desc, author, theme, design);
        patchStatus.setText (de ("Patch angelegt: ") + p.id.substring (0, 8), juce::dontSendNotification);
        refreshPatches(); relayout();
        return p;
    }
    bool loadPatch (const Korg::Patch& p)
    {
        Korg::LabTheme t; Korg::Design d;
        if (! Korg::patchIntact (p) || ! Korg::LabTheme::fromJson (p.themeJson, t) || ! Korg::Design::fromJson (p.designJson, d)) return false;
        history.push (design);
        theme = t; themeName = t.name; design = d; canvas.frame = 0;
        for (int i = 0; i < (int) Korg::profiles().size(); ++i) if (Korg::profiles()[(size_t) i].id == p.device) setDevice (i);
        lookChanged(); designChanged();
        return true;
    }
    bool undo() { if (! history.doUndo (design)) return false; canvas.frame = juce::jmin (canvas.frame, design.numFrames() - 1); designChanged(); return true; }
    bool redo() { if (! history.doRedo (design)) return false; canvas.frame = juce::jmin (canvas.frame, design.numFrames() - 1); designChanged(); return true; }
    void startPlayback() { playMs = 0; player.owner = this; player.startTimerHz (30); }
    void stopPlayback() { player.stopTimer(); strip.playing = -1; preview.designFrame = canvas.frame; strip.repaint(); preview.repaint(); }
    bool isPlaying() const { return player.isTimerRunning(); }
    void advancePlayback (int ms)
    {
        playMs += ms;
        int f = design.frameAt (playMs);
        strip.playing = f; preview.designFrame = f; strip.repaint(); preview.repaint(); canvasPlay = f;
        if (! design.loop && playMs >= design.totalMs()) stopPlayback();
    }
    int playbackFrame() const { return canvasPlay; }
    void setDocSearch (const juce::String& s) { docSearch.setText (s, juce::dontSendNotification); refreshDocs(); relayout(); }
    bool installPrepAllowed() const { return device().updateStatus == Korg::Status::verifiedOfficial && ! Korg::firmwareFor (device().id).empty(); }
    juce::String getLastMessage() const { return lastMessage; }

    void resized() override
    {
        deviceBox.setBounds (getWidth() - 22 - 300, 24, 300, 30);
        tabs.setBounds (36, 84, juce::jmin (900, getWidth() - 58), 32);
        Ui::Page::resized();
        relayout();
    }

private:
    juce::Rectangle<int> contentArea() const override
    {
        auto r = getLocalBounds().withTrimmedTop (84 + 32 + 14).withTrimmedLeft (36).withTrimmedRight (22).withTrimmedBottom (30);
        return r.withWidth (juce::jmin (r.getWidth(), 820));
    }

    // ------------------------------------------------ Sicherheit
    void safety (const juce::String& what, const juce::String& detail, std::function<void()> go)
    {
        Korg::log ("Warnung bestaetigt angefragt: " + what);
        if (autoConfirm) { go(); return; }
        auto text = de ("WARNUNG – FORTGESCHRITTENE GERÄTE-ÄNDERUNG\n\n"
                        "Änderungen an Firmware oder Systemdaten können dein KORG-Gerät dauerhaft beschädigen. "
                        "Alles geschieht auf eigenes Risiko. KORG CUSTOM LAB ist ein unabhängiges Tool und kein offizielles KORG-Produkt. "
                        "Lege vorher immer eine Sicherung an.\n\n") + detail;
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, what, text, de ("Verstanden, weiter"), de ("Abbrechen"), this,
                                            juce::ModalCallbackFunction::create ([go, what] (int r) { if (r == 1) { Korg::log ("Bestaetigt: " + what); go(); } }));
    }
    void confirm (const juce::String& title, const juce::String& text, std::function<void()> yes)
    {
        if (autoConfirm) { yes(); return; }
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, title, text, "OK", de ("Abbrechen"), this,
                                            juce::ModalCallbackFunction::create ([yes] (int r) { if (r == 1) yes(); }));
    }
    void ask (const juce::String& title, const juce::String& initial, std::function<void (juce::String)> done)
    {
        auto* w = new juce::AlertWindow (title, {}, juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", initial);
        w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton (de ("Abbrechen"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([w, done] (int r) { if (r == 1) done (w->getTextEditorContents ("name").trim()); }), true);
    }
    void chooseFile (const juce::String& title, const juce::String& pattern, std::function<void (juce::File)> done, bool folder = false)
    {
        chooser = std::make_unique<juce::FileChooser> (title, juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads"), pattern);
        int flags = juce::FileBrowserComponent::openMode | (folder ? juce::FileBrowserComponent::canSelectDirectories : juce::FileBrowserComponent::canSelectFiles);
        chooser->launchAsync (flags, [done, folder] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (folder ? f.isDirectory() : f.existsAsFile()) done (f);
        });
    }
    juce::TextButton* button (const char* text, std::function<void()> click, bool hot = false)
    {
        auto* b = buttons.add (new juce::TextButton (de (text)));
        b->onClick = std::move (click);
        if (hot) b->getProperties().set ("hot", true);
        return b;
    }
    // Zeile mit mehreren Knoepfen nebeneinander
    struct ButtonRow : juce::Component
    {
        std::vector<juce::Component*> items;
        void add (juce::Component* c) { items.push_back (c); addAndMakeVisible (c); }
        void resized() override
        {
            auto r = getLocalBounds();
            int w = (r.getWidth() - 8 * ((int) items.size() - 1)) / juce::jmax (1, (int) items.size());
            for (auto* c : items) { c->setBounds (r.removeFromLeft (w).withSizeKeepingCentre (w, 30)); r.removeFromLeft (8); }
        }
    };
    ButtonRow* buttonRow (std::initializer_list<juce::Component*> cs) { auto* r = rows.add (new ButtonRow()); for (auto* c : cs) r->add (c); return r; }
    // Karte mit FactList, deren Hoehe dem Inhalt folgt
    struct FactHolder : juce::Component
    {
        explicit FactHolder (KorgUi::FactList& l) : list (l) { addAndMakeVisible (list); }
        KorgUi::FactList& list;
        void resized() override { list.setBounds (getLocalBounds()); }
    };
    Ui::Card& factCard (const char* title, const juce::String& hint, KorgUi::FactList& list, int tab, std::function<int()>* heightFn = nullptr)
    {
        auto& c = form.section (de (title), hint);
        auto* h = holders.add (new FactHolder (list));
        c.addCustom (h, 40);
        factCards.push_back ({ &c, &list });
        cardTab[&c] = tab;
        juce::ignoreUnused (heightFn);
        return c;
    }
    // Hoehe der FactList-Karten neu setzen (Card kennt nur feste Hoehen fuer addCustom)
    void relayout()
    {
        int w = juce::jmax (300, contentArea().getWidth() - 14) - 32;
        for (auto& [card, list] : factCards)
            if (auto* holder = list->getParentComponent())
                if (auto* row = dynamic_cast<Ui::Row*> (holder->getParentComponent()))
                    row->height = list->idealHeight (w) + 20;
        Ui::Page::relayout();
    }

    // ------------------------------------------------ Uebersicht
    void buildOverview()
    {
        auto& c = factCard ("Dashboard", de ("Gerät, Projekt, Firmware-Stand und Sicherungen auf einen Blick."), overviewList, tabOverview);
        juce::ignoreUnused (c);
        auto& q = form.section ("Schnellzugriff");
        cardTab[&q] = tabOverview;
        q.addCustom (buttonRow ({ button ("Neues Projekt", [this] { ask (de ("Neues Projekt"), device().name + " Projekt", [this] (juce::String n) { newProject (n); }); }, true),
                                  button ("Projekt öffnen", [this] { showTab (tabProjects); }),
                                  button ("Firmware importieren", [this] { chooseFile (de ("Firmware importieren"), "*", [this] (juce::File f) { importFirmwareFile (f); }); }) }), 50);
        q.addCustom (buttonRow ({ button ("Datei analysieren", [this] { chooseFile (de ("Datei analysieren"), "*", [this] (juce::File f) { analyseFile (f); }); }),
                                  button ("Installations-Assistent", [this] { showTab (tabInstall); }),
                                  button ("Recovery Center", [this] { showTab (tabBackup); }) }), 50);
        factCard ("Funktionen für dieses Gerät", de ("Nur was für genau dieses Modell belegt ist."), functionList, tabOverview);
        auto& st = factCard ("Ausbaustand", de ("Was in dieser Version fertig ist – und was noch nicht."), stageList, tabOverview);
        juce::ignoreUnused (st);
        stageItems = {
            { "Fertig", de ("Geräteprofile, Firmware-Zentrum mit Archiv und SHA-256, Analyse mit Hex-Ansicht und Dateivergleich, Installations-Assistent je Gerät, Sicherungen mit Prüfung, Dokumentation, Projekte, "
                            "Look (Geräte-Vorschau je Modell + Theme-Manager), Pixel-Studio (Startbildschirm, Grafik-Editor, Animation) und visuelle Patches."), {}, {}, Korg::Status::verifiedOfficial, false },
            { de ("Wichtig"), de ("Für keine Electribe ist ein Grafikformat der Firmware belegt. Designs, Themes und Patches sind virtuelle Vorschauen und Export-Dateien (PNG, JSON) – "
                                  "sie lassen sich nicht direkt auf ein Gerät installieren. Geräte-Export bleibt gesperrt, bis ein Format belegt ist."), {}, {}, Korg::Status::unsupported, false } };
    }
    void refreshOverview()
    {
        stageList.setItems (shown (stageItems));
        lookFacts.setItems (shown (lookItems));
        {   // Funktionen fuer genau dieses Geraet (aus dem Profil, nur verfuegbare)
            static const std::pair<const char*, const char*> fn[] = {
                { "download", "Firmware direkt von KORG herunterladen" }, { "analyse", "Firmware-Dateien ansehen und analysieren" },
                { "install_guide", "Installations-Assistent nach offizieller KORG-Anleitung" }, { "backup", "Karteninhalt sichern und prüfen" },
                { "visual_preview", "Look, Pixel-Grafiken und Animationen (Vorschau und Export)" }, { "visual_hardware", "Grafik auf das Gerät übertragen" },
                { "firmware_edit", "Firmware verändern" } };
            std::vector<KorgUi::FactList::Item> f;
            for (auto& [id, label] : fn)
            {
                auto st = device().functionStatus (id);
                Korg::Status s2 = st == "VERIFIED_AND_TESTED" || st == "VERIFIED_FORMAT_ONLY" ? Korg::Status::verifiedOfficial
                                : st == "EXPERIMENTAL" ? Korg::Status::experimental : st == "UNSUPPORTED" ? Korg::Status::unsupported : Korg::Status::unknown;
                f.push_back ({ juce::String::fromUTF8 (label), st == "VERIFIED_AND_TESTED" ? de ("Verfügbar und getestet") : st == "VERIFIED_FORMAT_ONLY" ? de ("Verfügbar – Dateiformat bekannt, Geräte-Installation nicht vom Tool getestet")
                               : st == "UNSUPPORTED" ? de ("Für dieses Gerät nicht möglich") : de ("Nicht ausreichend belegt"), {}, {}, s2 });
            }
            functionList.setItems (shown (f));
        }
        auto& d = device();
        auto fws = Korg::firmwareFor (d.id);
        juce::String newest;
        for (auto& f : fws) if (newest.isEmpty() || Korg::compareVersions (f.version, newest) > 0) newest = f.version;
        auto arch = Korg::archive (d);
        auto backups = Korg::listBackups();
        std::vector<KorgUi::FactList::Item> it;
        it.push_back ({ de ("Gerät"), d.officialName + Korg::u8 ("  ·  ") + d.generation, {}, {}, Korg::Status::verifiedOfficial, false });
        it.push_back ({ "Variante", d.variant + Korg::u8 ("  ·  ") + d.storage.text, d.storage.source, d.storage.sourceTitle, d.storage.status });
        it.push_back ({ "Projekt", project.valid() ? project.name + de ("  (zuletzt gespeichert ") + project.modified.formatted ("%d.%m.%Y %H:%M") + ")" : de ("Kein Projekt geöffnet"), {}, {}, Korg::Status::unknown, false });
        it.push_back ({ de ("Neueste Firmware"), newest.isEmpty() ? de ("Keine belegte Version") : newest + de (" (offiziell bei KORG)"), {}, {}, newest.isEmpty() ? Korg::Status::unknown : Korg::Status::verifiedOfficial });
        it.push_back ({ "Firmware-Archiv", arch.empty() ? de ("Noch keine Datei importiert") : juce::String ((int) arch.size()) + de (" Datei(en), neueste: ") + arch.front().original, {}, {}, Korg::Status::unknown, false });
        it.push_back ({ "Installations-Anleitung", d.updateSummary, {}, {}, d.updateStatus });
        it.push_back ({ "Sicherungen", backups.empty() ? de ("Noch keine Sicherung – vor jeder Änderung eine anlegen.") : juce::String ((int) backups.size()) + de (" Sicherung(en), letzte am ") + backups.front().time.formatted ("%d.%m.%Y %H:%M"), {}, {},
                       backups.empty() ? Korg::Status::experimental : Korg::Status::verifiedOfficial, false });
        if (lastMessage.isNotEmpty()) it.push_back ({ "Letzte Aktion", lastMessage, {}, {}, Korg::Status::unknown, false });
        overviewList.setItems (shown (it));
    }

    // ------------------------------------------------ Geraet
    void buildDevice()
    {
        auto& c = factCard ("Geräteprofil", de ("Belegte Angaben mit Quelle. Unbelegtes nur unter „Erweiterte Infos“."), deviceFacts, tabDevice);
        advancedToggle.onClick = [this] { setAdvanced (advancedToggle.getToggleState()); };
        c.add (de ("Erweiterte Infos"), de ("Auch unbelegte, experimentelle und nicht unterstützte Punkte zeigen"), &advancedToggle, 60);
    }
    void refreshDevice()
    {
        auto& d = device();
        std::vector<KorgUi::FactList::Item> it;
        it.push_back ({ de ("Hersteller / Modell"), d.manufacturer + Korg::u8 ("  ·  ") + d.modelId + Korg::u8 ("  ·  ") + d.generation, {}, {}, Korg::Status::verifiedOfficial, false });
        it.push_back ({ "Speichermedium", d.storage.text, d.storage.source, d.storage.sourceTitle, d.storage.status });
        for (auto& f : d.identify) it.push_back ({ "Erkennen", f.text, f.source, f.sourceTitle, f.status });
        for (auto& f : d.fileFormats) it.push_back ({ "Dateiformat", f.text, f.source, f.sourceTitle, f.status });
        it.push_back ({ "Update-Weg", d.updateSummary, {}, {}, d.updateStatus });
        it.push_back ({ "Recovery", d.recoverySummary, {}, {}, d.recoveryStatus });
        for (auto& f : d.limitations) it.push_back ({ de ("Hinweis"), f.text, f.source, f.sourceTitle, f.status });
        deviceFacts.setItems (shown (it));
    }


    // Eine Firmware-Version mit Direkt-Download
    struct FirmwareRow : juce::Component
    {
        FirmwareRow()
        {
            for (auto* b : { &dl, &view, &analyse, &keep }) { addChildComponent (*b); b->setSize (10, 30); }
            dl.getProperties().set ("hot", true);
            addChildComponent (bar);
            addChildComponent (cancel);
            cancel.setButtonText (de ("Abbrechen"));
            dl.setButtonText (de ("DIREKT HERUNTERLADEN"));
            view.setButtonText (de ("DATEI ANZEIGEN"));
            analyse.setButtonText (de ("ANALYSIEREN"));
            keep.setButtonText (de ("IM PROJEKT SPEICHERN"));
        }
        Korg::FirmwareInfo fw;
        juce::String status, statusDetail;
        bool downloaded = false, running = false, inProject = false;
        double progress = 0;
        juce::ProgressBar bar { progress };
        juce::TextButton dl, view, analyse, keep, cancel;
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().reduced (0, 4);
            g.setColour (Theme::chrome); g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
            g.drawText ("Version " + fw.version + (fw.date.isNotEmpty() ? Korg::u8 ("  ·  ") + fw.date.upToFirstOccurrenceOf (" ", false, false) : juce::String()), r.removeFromTop (18), juce::Justification::centredLeft);
            g.setColour (Theme::dim); g.setFont (juce::FontOptions (12.0f));
            g.drawText (fw.fileName + Korg::u8 ("  ·  ") + (fw.sizeKB >= 1024 ? juce::String (fw.sizeKB / 1024.0, 1) + " MB" : juce::String (fw.sizeKB, 1) + " KB")
                        + Korg::u8 ("  ·  Quelle: KORG (offizielle Download-Seite)"), r.removeFromTop (16), juce::Justification::centredLeft);
            g.setColour (downloaded ? juce::Colour (0xff30d158) : running ? juce::Colour (0xff0a84ff) : status.startsWith (de ("Fehler")) ? juce::Colour (0xffff453a) : Theme::dim);
            g.drawText (status + (statusDetail.isNotEmpty() ? Korg::u8 ("  ·  ") + statusDetail : juce::String()), r.removeFromTop (16), juce::Justification::centredLeft, true);
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (0, 4);
            r.removeFromTop (54);
            auto b = r.removeFromTop (30);
            if (running) { cancel.setBounds (b.removeFromRight (110)); b.removeFromRight (8); bar.setBounds (b); return; }
            std::vector<juce::Component*> vis;
            for (auto* c : { (juce::Component*) &dl, (juce::Component*) &view, (juce::Component*) &analyse, (juce::Component*) &keep }) if (c->isVisible()) vis.push_back (c);
            int w = vis.empty() ? 0 : (b.getWidth() - 8 * ((int) vis.size() - 1)) / (int) vis.size();
            for (auto* c : vis) { c->setBounds (b.removeFromLeft (w)); b.removeFromLeft (8); }
        }
        void update()
        {
            dl.setVisible (! running);
            dl.setButtonText (downloaded ? de ("ERNEUT LADEN") : de ("DIREKT HERUNTERLADEN"));
            dl.getProperties().set ("hot", ! downloaded);
            view.setVisible (downloaded && ! running); analyse.setVisible (downloaded && ! running); keep.setVisible (downloaded && ! running);
            keep.setButtonText (inProject ? de ("IM PROJEKT ✓") : de ("IM PROJEKT SPEICHERN"));
            bar.setVisible (running); cancel.setVisible (running);
            resized(); repaint();
        }
    };
    struct DownloadPoll : juce::Timer { KorgLabPage* owner = nullptr; void timerCallback() override { owner->pollDownloads(); } };

    // ------------------------------------------------ Firmware
    void buildFirmware()
    {
        auto& k = form.section ("Firmware von KORG", de ("Direkt aus dem Tool von der offiziellen KORG-Adresse. Mit dem Laden akzeptierst du die KORG-Lizenzvereinbarung."));
        cardTab[&k] = tabFirmware;
        korgCard = &k;
        for (int i = 0; i < 4; ++i)
        {
            auto* r = fwRows.add (new FirmwareRow());
            r->dl.onClick = [this, i] { startDownload (i); };
            r->cancel.onClick = [this, i] { if (auto* d = downloadFor (fwRows[i]->fw)) d->cancel(); };
            r->view.onClick = [this, i] { if (auto a = Korg::archived (device(), fwRows[i]->fw)) analyseFile (a->file); };
            r->analyse.onClick = [this, i] { if (auto a = Korg::archived (device(), fwRows[i]->fw)) analyseFile (a->file); };
            r->keep.onClick = [this, i] { keepInProject (i); };
            k.addCustom (r, 108);
        }
        licenseLink.setButtonText (de ("KORG-Lizenzvereinbarung und Download-Seite öffnen"));
        licenseLink.setColour (juce::HyperlinkButton::textColourId, juce::Colour (0xff0a84ff));
        licenseLink.setFont (juce::FontOptions (12.0f), false, juce::Justification::centredLeft);
        k.addCustom (&licenseLink, 36);
        poll.owner = this;
        hintCard = &factCard ("Hinweis", {}, firmwareFacts, tabFirmware);
        auto& a = form.section ("Lokales Archiv", de ("Firmware-Dateien, die du selbst besitzt. Werden nie überschrieben und nicht mitgeliefert."));
        cardTab[&a] = tabFirmware;
        a.addCustom (buttonRow ({ button ("Firmware importieren …", [this] { chooseFile (de ("Firmware importieren"), "*", [this] (juce::File f) { importFirmwareFile (f); }); }, true),
                                  button ("Archiv prüfen", [this]
                                  {
                                      juce::StringArray bad; int n = Korg::verifyArchive (device(), &bad);
                                      lastMessage = n == 0 ? de ("Archiv in Ordnung – alle Prüfsummen stimmen.") : juce::String (n) + de (" Datei(en) verändert: ") + bad.joinIntoString (", ");
                                      archiveStatus.setText (lastMessage, juce::dontSendNotification);
                                  }),
                                  button ("Ordner zeigen", [this] { Korg::firmwareDir (device()).revealToUser(); }) }), 50);
        a.addCustom (&archiveList, 180);
        archiveList.onDouble = [this] (int r) { auto ar = Korg::archive (device()); if (r >= 0 && r < (int) ar.size()) analyseFile (ar[(size_t) r].file); };
        a.addCustom (buttonRow ({ button ("Analysieren", [this] { auto ar = Korg::archive (device()); int r = archiveList.selected(); if (r >= 0 && r < (int) ar.size()) analyseFile (ar[(size_t) r].file); }),
                                  button ("Entfernen …", [this]
                                  {
                                      auto ar = Korg::archive (device()); int r = archiveList.selected();
                                      if (r < 0 || r >= (int) ar.size()) return;
                                      auto item = ar[(size_t) r];
                                      confirm (de ("Aus dem Archiv entfernen"), item.original + de (" kommt in den Papierkorb."), [this, item] { Korg::removeFromArchive (item); refreshAll(); relayout(); });
                                  }),
                                  button ("Metadaten exportieren …", [this]
                                  {
                                      chooser = std::make_unique<juce::FileChooser> (de ("Metadaten speichern"), juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile ("korg_firmware_" + device().id + ".json"), "*.json");
                                      chooser->launchAsync (juce::FileBrowserComponent::saveMode, [this] (const juce::FileChooser& fc) { if (fc.getResult() != juce::File()) Korg::writeAtomic (fc.getResult(), firmwareJson()); });
                                  }) }), 50);
        Ui::caption (archiveStatus, 12.0f);
        a.addCustom (&archiveStatus, 40);
    }
    Korg::Download* downloadFor (const Korg::FirmwareInfo& fw)
    {
        for (auto* d : downloads) if (d->firmware().device == fw.device && d->firmware().version == fw.version) return d;
        return nullptr;
    }
    void startDownload (int i)
    {
        auto fw = fwRows[i]->fw;
        auto go = [this, fw]
        {
            if (auto* old = downloadFor (fw)) { if (old->getState() == Korg::Download::State::running) return; downloads.removeObject (old); }
            auto* d = downloads.add (new Korg::Download (fw, device(), testUrlOverride));
            Korg::log ("Download gestartet: " + fw.fileName + " (" + fw.url + ")");
            d->begin();
            poll.startTimerHz (10);
            refreshFirmware(); relayout();
        };
        if (autoConfirm) { go(); return; }
        auto text = de ("Die Datei wird direkt von der offiziellen KORG-Adresse geladen und im Firmware-Archiv gespeichert.\n\n")
                  + de ("KORG-Lizenz: ") + fw.license + "\n" + de ("Vollständiger Text: ") + fw.source + "\n\n"
                  + de ("Mit „Akzeptieren und laden“ bestätigst du, dass du die KORG-Lizenzvereinbarung gelesen hast und akzeptierst.");
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::InfoIcon, fw.fileName, text, de ("Akzeptieren und laden"), de ("Abbrechen"), this,
                                            juce::ModalCallbackFunction::create ([go] (int r) { if (r == 1) go(); }));
    }
    void pollDownloads()
    {
        bool any = false;
        for (auto* d : downloads)
        {
            if (d->getState() == Korg::Download::State::running) { any = true; continue; }
            if (d->reported) continue;
            d->reported = true;
            lastMessage = d->firmware().fileName + ": " + d->message();
            if (d->getState() == Korg::Download::State::done) { auto it = d->result(); if (it.file.existsAsFile()) analyseFile (it.file); }
        }
        if (! any) poll.stopTimer();
        refreshFirmware(); refreshOverview();
        for (auto* r : fwRows) r->repaint();
        archiveStatus.setText (lastMessage, juce::dontSendNotification);
    }
    void keepInProject (int i)
    {
        auto a = Korg::archived (device(), fwRows[i]->fw);
        if (! a) return;
        if (! project.valid()) newProject (device().name + " Projekt");
        project.firmwareVersion = fwRows[i]->fw.version; project.firmwareSha = a->sha256; project.firmwareFile = a->file.getFileName();
        Korg::saveProject (project);
        lastMessage = de ("Im Projekt gespeichert (Verweis auf das Archiv, keine Kopie): ") + fwRows[i]->fw.fileName;
        refreshAll(); relayout();
    }
    juce::String firmwareJson() const
    {
        juce::Array<juce::var> arr;
        for (auto& f : Korg::firmwareFor (device().id))
        {
            auto o = std::make_unique<juce::DynamicObject>();
            o->setProperty ("version", f.version); o->setProperty ("date", f.date); o->setProperty ("file", f.fileName); o->setProperty ("sizeKB", f.sizeKB);
            o->setProperty ("source", f.source); o->setProperty ("status", Korg::statusLabel (f.status));
            arr.add (juce::var (o.release()));
        }
        for (auto& it : Korg::archive (device()))
        {
            auto o = std::make_unique<juce::DynamicObject>();
            o->setProperty ("archived", it.original); o->setProperty ("sha256", it.sha256); o->setProperty ("version", it.version);
            arr.add (juce::var (o.release()));
        }
        return juce::JSON::toString (juce::var (arr));
    }
    void refreshFirmware()
    {
        std::vector<KorgUi::FactList::Item> it;
        auto fws = Korg::firmwareFor (device().id);
        std::sort (fws.begin(), fws.end(), [] (auto& a, auto& b) { return Korg::compareVersions (a.version, b.version) > 0; });
        for (auto& f : fws)
            it.push_back ({ "Version " + f.version + (f.date.isNotEmpty() ? Korg::u8 ("  ·  ") + f.date : juce::String()),
                            f.fileName + Korg::u8 ("  ·  ") + juce::String (f.sizeKB >= 1024 ? f.sizeKB / 1024.0 : f.sizeKB, 1) + (f.sizeKB >= 1024 ? " MB" : " KB") + Korg::u8 ("  ·  ") + f.format
                                + (f.notes.isNotEmpty() ? "\n" + f.notes : juce::String()) + de ("\nSHA-256: nicht veröffentlicht"),
                            f.source, de ("KORG Download-Seite"), f.status });
        if (fws.empty())
            it.push_back ({ de ("Kein Firmware-Download"), de ("Für dieses Gerät wurde bei KORG kein Firmware-Download gefunden. Eigene Dateien kannst du trotzdem archivieren und analysieren."), {}, {}, Korg::Status::unknown });
        firmwareFacts.setItems (advanced ? it : std::vector<KorgUi::FactList::Item> {});
        if (hintCard != nullptr) hintCard->setVisible (current == tabFirmware && firmwareFacts.count() > 0);
        for (int i = 0; i < fwRows.size(); ++i)
        {
            auto* r = fwRows[i];
            bool vis = device().offers ("download") && i < (int) fws.size() && fws[(size_t) i].url.isNotEmpty();
            if (auto* row = r->getParentComponent()) row->setVisible (vis);
            if (! vis) continue;
            r->fw = fws[(size_t) i];
            auto a = Korg::archived (device(), r->fw);
            auto* d = downloadFor (r->fw);
            r->running = d != nullptr && d->getState() == Korg::Download::State::running;
            r->downloaded = a.has_value();
            r->inProject = a && project.valid() && project.firmwareSha == a->sha256;
            if (r->running) { r->status = de ("Lädt …"); r->statusDetail = juce::String ((double) d->bytesLoaded() / 1024.0, 0) + " KB"; }
            else if (a) { r->status = de ("Download abgeschlossen"); r->statusDetail = de ("lokal im Firmware-Archiv, SHA-256 ") + a->sha256.substring (0, 12) + Korg::u8 ("…"); }
            else if (d != nullptr && d->getState() != Korg::Download::State::done) { r->status = de ("Fehler: ") + d->message(); r->statusDetail.clear(); }
            else { r->status = de ("Noch nicht geladen"); r->statusDetail.clear(); }
            r->update();
        }
        if (! fws.empty()) licenseLink.setURL (juce::URL (fws.front().source));
        if (auto* lrow = licenseLink.getParentComponent()) lrow->setVisible (device().offers ("download") && ! fws.empty());
        if (korgCard != nullptr) korgCard->setVisible (current == tabFirmware && device().offers ("download") && ! fws.empty());
        juce::StringArray a, b;
        for (auto& x : Korg::archive (device())) { a.add (x.original); b.add ((x.version.isNotEmpty() ? "v" + x.version + Korg::u8 ("  ·  ") : juce::String()) + x.sha256.substring (0, 16) + Korg::u8 ("…  ·  ") + x.imported.formatted ("%d.%m.%Y")); }
        archiveList.setRows (a, b);
    }

    // ------------------------------------------------ Analyse
    void buildAnalysis()
    {
        auto& c = form.section ("Datei-Analyse", de ("Erkennung, Prüfsumme, ZIP-Inhalt, Textstellen, Hex-Ansicht. Unbekannte Daten werden nie als Bilder o. Ä. gedeutet."));
        cardTab[&c] = tabAnalysis;
        c.addCustom (buttonRow ({ button ("Datei wählen …", [this] { chooseFile (de ("Datei analysieren"), "*", [this] (juce::File f) { analyseFile (f); }); }, true),
                                  button ("Vergleichen mit …", [this] { if (analysedFile.existsAsFile()) chooseFile (de ("Zweite Datei"), "*", [this] (juce::File f) { compareWith (f); }); }),
                                  button ("Bericht speichern …", [this]
                                  {
                                      if (! analysedFile.existsAsFile()) return;
                                      chooser = std::make_unique<juce::FileChooser> (de ("Bericht speichern"), juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (analysedFile.getFileNameWithoutExtension() + "_Analyse.txt"), "*.txt");
                                      chooser->launchAsync (juce::FileBrowserComponent::saveMode, [this] (const juce::FileChooser& fc) { if (fc.getResult() != juce::File()) Korg::writeAtomic (fc.getResult(), analysis.report() + "\n" + compareInfo); });
                                  }) }), 50);
        for (auto* e : { &reportBox, &hexBox })
        {
            e->setMultiLine (true); e->setReadOnly (true); e->setScrollbarsShown (true);
            e->setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::plain));
            e->setColour (juce::TextEditor::backgroundColourId, Theme::bg); e->setColour (juce::TextEditor::textColourId, Theme::chrome);
            e->setColour (juce::TextEditor::outlineColourId, Theme::line);
        }
        c.addCustom (&reportBox, 230);
        auto& z = form.section ("Inhalt des Archivs", de ("Eintrag wählen: Text wird angezeigt, sonst die ersten Bytes. „Arbeitskopie öffnen“ entpackt nur diesen Eintrag – das Original bleibt unverändert."));
        cardTab[&z] = tabAnalysis;
        zipCard = &z;
        zipList.onSelect = [this] (int r) { zipPreview.setText (Korg::zipEntryPreview (analysedFile, r), false); };
        z.addCustom (&zipList, 150);
        zipPreview.setMultiLine (true); zipPreview.setReadOnly (true); zipPreview.setScrollbarsShown (true);
        zipPreview.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::plain));
        zipPreview.setColour (juce::TextEditor::backgroundColourId, Theme::bg);
        z.addCustom (&zipPreview, 200);
        z.addCustom (buttonRow ({ button ("Arbeitskopie öffnen", [this]
        {
            int r = zipList.selected();
            if (r < 0 || ! analysedFile.existsAsFile()) return;
            auto f = Korg::extractWorkCopy (analysedFile, r, analysis.sha256);
            if (f.existsAsFile()) { if (! testNoAutoOpen) f.startAsProcess(); lastMessage = de ("Arbeitskopie: ") + f.getFullPathName(); }
        }) }), 50);
        auto& h = form.section ("Hex-Ansicht");
        cardTab[&h] = tabAnalysis;
        h.addCustom (&hexBox, 260);
        h.addCustom (buttonRow ({ button ("◀ Zurück", [this] { hexOffset = juce::jmax ((juce::int64) 0, hexOffset - hexPage); refreshHex(); }),
                                  button ("Weiter ▶", [this] { if (hexOffset + hexPage < analysis.size) hexOffset += hexPage; refreshHex(); }),
                                  button ("Zum Anfang", [this] { hexOffset = 0; refreshHex(); }) }), 50);
        auto& v = form.section ("Vergleich", de ("Orange = abweichende Bereiche über die ganze Datei."));
        cardTab[&v] = tabAnalysis;
        v.addCustom (&diffMap, 28);
        compareLabel.setJustificationType (juce::Justification::topLeft);
        Ui::caption (compareLabel, 12.0f);
        v.addCustom (&compareLabel, 44);
    }
    void refreshAnalysis()
    {
        {
            juce::StringArray a, b;
            auto ents = analysedFile.existsAsFile() && analysis.kind == "ZIP-Archiv" ? Korg::zipEntries (analysedFile) : std::vector<Korg::ZipView> {};
            for (auto& e : ents) { a.add (e.name); b.add (juce::String (e.size) + " Bytes" + (e.safe ? juce::String() : de ("  ⚠ unsicherer Pfad"))); }
            zipList.setRows (a, b);
            zipPreview.setText (ents.empty() ? juce::String() : de ("Eintrag wählen …"), false);
            if (zipCard != nullptr) zipCard->setVisible (current == tabAnalysis && ! ents.empty());
        }
        reportBox.setText (analysedFile.existsAsFile() ? analysis.report() + (analysis.strings.isEmpty() ? juce::String() : de ("\nTextstellen:\n  ") + analysis.strings.joinIntoString ("\n  "))
                                                       : de ("Noch keine Datei gewählt."), false);
        refreshHex();
        compareLabel.setText (compareInfo.isEmpty() ? de ("Noch kein Vergleich.") : compareInfo, juce::dontSendNotification);
    }
    void refreshHex()
    {
        if (! analysedFile.existsAsFile()) { hexBox.setText ({}, false); return; }
        juce::FileInputStream in (analysedFile);
        juce::MemoryBlock m;
        if (in.openedOk()) { in.setPosition (hexOffset); in.readIntoMemoryBlock (m, (ssize_t) hexPage); }
        juce::String s;
        for (juce::int64 o = 0; o < (juce::int64) m.getSize(); o += 16)
        {
            auto line = Korg::hexLine (m, o);
            s << juce::String::toHexString (hexOffset + o).paddedLeft ('0', 8).toUpperCase() << line.substring (8) << "\n";
        }
        hexBox.setText (s, false);
    }

    // ------------------------------------------------ Installation
    void buildInstall()
    {
        factCard ("Installations-Assistent", de ("Eigener Ablauf je Gerät. Schritte ohne Beleg werden nicht erfunden. Das Lab startet nie selbst ein Update."), installSteps, tabInstall);
        auto& ch = form.section ("Checkliste", de ("Abhaken wird im Projekt gespeichert."));
        cardTab[&ch] = tabInstall;
        checkCard = &ch;
        for (int i = 0; i < 8; ++i)
        {
            auto* t = checks.add (new juce::ToggleButton());
            t->onClick = [this, i] { toggleStep (i); };
            ch.add ({}, {}, t, 0);
        }
        auto& g = form.section ("Vorbereitung", de ("Freigabe nur, wenn der Ablauf für genau dieses Gerät offiziell belegt ist."));
        cardTab[&g] = tabInstall;
        Ui::caption (prepStatus, 12.5f);
        prepStatus.setJustificationType (juce::Justification::topLeft);
        g.addCustom (&prepStatus, 60);
        g.addCustom (buttonRow ({ button ("Offizielle Download-Seite", [this]
                                  {
                                      auto fws = Korg::firmwareFor (device().id);
                                      if (! fws.empty()) juce::URL (fws.front().source).launchInDefaultBrowser();
                                  }) }), 50);
    }
    void refreshInstall()
    {
        auto& d = device();
        std::vector<KorgUi::FactList::Item> it;
        const char* fixed[] = { "1. Gerät erkennen", "2. Variante prüfen", "3. Aktuelle Version ablesen", "4. Ziel-Version wählen", "5. Kompatibilität" };
        it.push_back ({ de (fixed[0]), d.identify.empty() ? de ("Keine belegte Erkennung.") : d.identify.front().text, d.identify.empty() ? juce::String() : d.identify.front().source,
                        d.identify.empty() ? juce::String() : d.identify.front().sourceTitle, d.identify.empty() ? Korg::Status::unknown : d.identify.front().status });
        it.push_back ({ de (fixed[1]), d.variant + ": " + d.storage.text, d.storage.source, d.storage.sourceTitle, d.storage.status });
        it.push_back ({ de (fixed[2]), de ("Wie die installierte Version am Gerät angezeigt wird, steht in der offiziellen Anleitung – hier noch nicht hinterlegt."), {}, {}, Korg::Status::unknown });
        auto fws = Korg::firmwareFor (d.id);
        juce::String newest; for (auto& f : fws) if (newest.isEmpty() || Korg::compareVersions (f.version, newest) > 0) newest = f.version;
        it.push_back ({ de (fixed[3]), newest.isEmpty() ? de ("Keine belegte Version – Installation nicht möglich.") : de ("Neueste offizielle Version: ") + newest, {}, {}, newest.isEmpty() ? Korg::Status::unknown : Korg::Status::verifiedOfficial });
        it.push_back ({ de (fixed[4]), de ("Nur Dateien für ") + d.name + de (". Die Analyse warnt, wenn eine Datei zu einem anderen Gerät gehört."), {}, {}, Korg::Status::verifiedOfficial, false });
        it.push_back ({ de ("6. Daten sichern"), de ("Patterns/Samples auf die Karte speichern und den Karteninhalt im Reiter „Sicherung“ sichern."), {}, {}, Korg::Status::verifiedOfficial, false });
        int n = 7;
        for (auto& s : d.updateSteps) it.push_back ({ juce::String (n++) + ". " + s.title, s.text, s.source, s.sourceTitle, s.status });
        if (d.updateSteps.empty())
            it.push_back ({ juce::String (n++) + de (". Ablauf"), de ("Für dieses Gerät ist kein offizieller Update-Ablauf belegt. Bitte keine Dateien anderer Modelle verwenden."), {}, {}, Korg::Status::unknown });
        it.push_back ({ juce::String (n++) + de (". Danach prüfen"), de ("Version am Gerät erneut ablesen und mit der Ziel-Version vergleichen."), {}, {}, Korg::Status::unknown });
        it.push_back ({ juce::String (n++) + ". Recovery", d.recoverySummary, {}, {}, d.recoveryStatus });
        installSteps.setItems (shown (it));
        for (int i = 0; i < checks.size(); ++i)
        {
            auto& vi = installSteps.getItems();
            bool vis = i < (int) vi.size();
            checks[i]->setButtonText (vis ? vi[(size_t) i].heading : juce::String());
            auto& vis2 = installSteps.getItems();
            checks[i]->setToggleState (project.valid() && i < (int) vis2.size() && project.checklist.contains (d.id + ":" + vis2[(size_t) i].heading), juce::dontSendNotification);
            checks[i]->setEnabled (project.valid());
            if (auto* row = dynamic_cast<Ui::Row*> (checks[i]->getParentComponent())) row->setVisible (vis);
        }
        prepStatus.setText (installPrepAllowed()
                                ? de ("Ablauf offiziell belegt. Das Lab kopiert trotzdem nichts auf Karten: Lade die Datei bei KORG und folge der Anleitung im ZIP.") + (project.valid() ? juce::String() : de ("\nTipp: Projekt anlegen, damit die Checkliste gespeichert wird."))
                                : de ("GESPERRT: Für ") + d.name + de (" ist kein offizieller Update-Ablauf belegt. Ohne Beleg bereitet das Lab keine Installation vor."),
                            juce::dontSendNotification);
        prepStatus.setColour (juce::Label::textColourId, installPrepAllowed() ? Theme::chrome : juce::Colour (0xffff9f0a));
    }

    // ------------------------------------------------ Sicherung + Recovery
    void buildBackup()
    {
        auto& b = form.section ("Sicherungen", de ("Karteninhalt (Ordner) als ZIP mit SHA-256-Liste. Die Karte wird nur gelesen."));
        cardTab[&b] = tabBackup;
        b.addCustom (buttonRow ({ button ("Karten-Ordner sichern …", [this] { chooseFile (de ("Ordner der Speicherkarte wählen"), {}, [this] (juce::File f) { backupFolderNow (f); }, true); }, true),
                                  button ("Sicherung prüfen", [this]
                                  {
                                      auto bs = Korg::listBackups(); int r = backupList.selected();
                                      if (r < 0 || r >= (int) bs.size()) return;
                                      int ok = 0; auto err = Korg::verifyBackup (bs[(size_t) r].zip, &ok);
                                      lastMessage = err.isEmpty() ? juce::String (ok) + de (" Dateien geprüft – alles in Ordnung.") : err;
                                      backupStatus.setText (lastMessage, juce::dontSendNotification);
                                  }),
                                  button ("Ordner zeigen", [] { Korg::dir ("Backups").revealToUser(); }) }), 50);
        b.addCustom (&backupList, 150);
        Ui::caption (backupStatus, 12.0f);
        b.addCustom (&backupStatus, 40);
        factCard ("Recovery Center", de ("Vier verschiedene Dinge – nicht verwechseln."), recoveryFacts, tabBackup);
    }
    void refreshBackup()
    {
        juce::StringArray a, b;
        for (auto& x : Korg::listBackups()) { a.add (x.label); b.add (juce::String (x.files) + de (" Dateien  ·  ") + x.time.formatted ("%d.%m.%Y %H:%M")); }
        backupList.setRows (a, b);
        auto& d = device();
        recoveryFacts.setItems ({
            { "Nutzerdaten wiederherstellen", de ("Gesicherten Karteninhalt aus dem ZIP zurück auf die Karte kopieren und am Gerät laden. Die Sicherung vorher mit „Sicherung prüfen“ kontrollieren."), {}, {}, Korg::Status::verifiedOfficial, false },
            { "Projektdaten wiederherstellen", de ("Projekte liegen getrennt unter CUSTOM_LAB/Projects und lassen sich als .korglab exportieren/importieren."), {}, {}, Korg::Status::verifiedOfficial, false },
            { "Firmware wiederherstellen", d.updateStatus == Korg::Status::verifiedOfficial ? de ("Offizielle Firmware erneut nach KORG-Anleitung installieren (siehe Installations-Assistent).") : de ("Kein belegter Weg für dieses Gerät."), {}, {}, d.updateStatus },
            { de ("Gerät startet nicht mehr"), d.recoverySummary, {}, {}, d.recoveryStatus } });
    }

    // ------------------------------------------------ Doku
    void buildDocs()
    {
        auto& s = form.section ("Suche");
        cardTab[&s] = tabDocs;
        docSearch.setTextToShowWhenEmpty (de ("Suchen (z. B. SmartMedia, 2.02, SD) …"), Theme::dim);
        docSearch.onTextChange = [this] { refreshDocs(); relayout(); };
        s.addCustom (&docSearch, 30);
        factCard ("Dokumentation", de ("Alle Geräte, offline. Geprüft am 22.12.2026."), docsFacts, tabDocs);
    }
    void refreshDocs()
    {
        auto q = docSearch.getText().trim().toLowerCase();
        std::vector<KorgUi::FactList::Item> it;
        auto match = [&] (const juce::String& s) { return q.isEmpty() || s.toLowerCase().contains (q); };
        for (auto& p : Korg::profiles())
        {
            for (auto& d : p.docs) if (match (p.name + " " + d.title)) it.push_back ({ p.name, d.title, d.url, d.url, d.status });
            auto facts = p.fileFormats; facts.push_back (p.storage); for (auto& f : p.limitations) facts.push_back (f);
            for (auto& f : facts) if (f.text.isNotEmpty() && match (p.name + " " + f.text)) it.push_back ({ p.name, f.text, f.source, f.sourceTitle, f.status });
            if (match (p.name + " update " + p.updateSummary)) it.push_back ({ p.name + Korg::u8 (" – Update"), p.updateSummary, {}, {}, p.updateStatus });
        }
        for (auto& f : Korg::firmwareDb())
            if (auto* p = Korg::profile (f.device); p && match (p->name + " " + f.version + " " + f.fileName))
                it.push_back ({ p->name + Korg::u8 (" – Firmware ") + f.version, f.fileName + (f.notes.isNotEmpty() ? Korg::u8 ("  ·  ") + f.notes : juce::String()), f.source, de ("KORG Download-Seite"), f.status });
        docsFacts.setItems (shown (it));
    }

    // ------------------------------------------------ Projekte
    void buildProjects()
    {
        auto& p = form.section ("Projekte", de ("Ordner CUSTOM_LAB/Projects – Firmware liegt nie im Projekt, nur ein Verweis."));
        cardTab[&p] = tabProjects;
        p.addCustom (buttonRow ({ button ("Neues Projekt …", [this] { ask (de ("Neues Projekt"), device().name + " Projekt", [this] (juce::String n) { newProject (n); }); }, true),
                                  button ("Öffnen", [this] { auto ps = Korg::listProjects(); int r = projectList.selected(); if (r >= 0 && r < (int) ps.size()) openProject (ps[(size_t) r]); }),
                                  button ("Duplizieren", [this] { auto ps = Korg::listProjects(); int r = projectList.selected(); if (r >= 0 && r < (int) ps.size()) { Korg::duplicateProject (ps[(size_t) r]); refreshAll(); } }),
                                  button ("Umbenennen …", [this]
                                  {
                                      auto ps = Korg::listProjects(); int r = projectList.selected();
                                      if (r < 0 || r >= (int) ps.size()) return;
                                      auto pr = ps[(size_t) r];
                                      ask (de ("Umbenennen"), pr.name, [this, pr] (juce::String n) mutable
                                      {
                                          bool cur = project.valid() && project.folder == pr.folder;
                                          if (Korg::renameProject (pr, n) && cur) project = pr;
                                          refreshAll();
                                      });
                                  }) }), 50);
        projectList.onDouble = [this] (int r) { auto ps = Korg::listProjects(); if (r >= 0 && r < (int) ps.size()) openProject (ps[(size_t) r]); };
        p.addCustom (&projectList, 180);
        p.addCustom (buttonRow ({ button ("Exportieren …", [this]
                                  {
                                      auto ps = Korg::listProjects(); int r = projectList.selected();
                                      if (r < 0 || r >= (int) ps.size()) return;
                                      auto pr = ps[(size_t) r];
                                      chooser = std::make_unique<juce::FileChooser> (de ("Projekt exportieren"), juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (pr.name + ".korglab"), "*.korglab");
                                      chooser->launchAsync (juce::FileBrowserComponent::saveMode, [pr] (const juce::FileChooser& fc) { if (fc.getResult() != juce::File()) Korg::exportProject (pr, fc.getResult().withFileExtension ("korglab")); });
                                  }),
                                  button ("Importieren …", [this] { chooseFile (de ("Projekt importieren"), "*.korglab", [this] (juce::File f) { Korg::Project pr; lastMessage = Korg::importProject (f, &pr); if (lastMessage.isEmpty()) { lastMessage = de ("Importiert: ") + pr.name; } refreshAll(); }); }),
                                  button ("Löschen …", [this]
                                  {
                                      auto ps = Korg::listProjects(); int r = projectList.selected();
                                      if (r < 0 || r >= (int) ps.size()) return;
                                      auto pr = ps[(size_t) r];
                                      confirm (de ("Projekt löschen"), pr.name + de (" kommt in den Papierkorb."), [this, pr]
                                      {
                                          if (project.valid() && project.folder == pr.folder) project = {};
                                          Korg::deleteProject (pr); saveState(); refreshAll();
                                      });
                                  }) }), 50);
    }
    void refreshProjects()
    {
        juce::StringArray a, b;
        for (auto& p : Korg::listProjects())
        {
            auto* pr = Korg::profile (p.device);
            a.add ((project.valid() && project.folder == p.folder ? Korg::u8 ("● ") : juce::String()) + p.name);
            b.add ((pr ? pr->name : p.device) + Korg::u8 ("  ·  ") + p.modified.formatted ("%d.%m.%Y %H:%M"));
        }
        projectList.setRows (a, b);
    }


    // ================================================ LOOK: Visual Customizer + Theme-Manager
    std::vector<Korg::LabTheme> allThemes() const
    {
        auto r = Korg::builtInThemes();
        for (auto& t : Korg::userThemes()) r.push_back (t);
        return r;
    }
    void buildLook()
    {
        auto& c = form.section ("Visual Customizer", de ("Schematische Vorschau je Modell. Klick auf ein Element ändert seine Farbe. Am echten Gerät ändert sich nichts."));
        cardTab[&c] = tabLook;
        preview.onElementClicked = [this] (int e) { pickColour (e); };
        c.addCustom (&preview, 320);
        c.addCustom (buttonRow ({ button ("Vorher / Nachher", [this] { showOriginal = ! showOriginal; refreshLook(); }),
                                  button ("Original wiederherstellen", [this] { applyThemeByName (juce::String::fromUTF8 ("Classic Electribe")); }),
                                  button ("Vorschau als PNG …", [this]
                                  {
                                      chooser = std::make_unique<juce::FileChooser> (de ("Vorschau speichern"), juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (Korg::safeName (device().name) + "_Look.png"), "*.png");
                                      chooser->launchAsync (juce::FileBrowserComponent::saveMode, [this] (const juce::FileChooser& fc)
                                      {
                                          if (fc.getResult() == juce::File()) return;
                                          Korg::writePng (preview.createComponentSnapshot (preview.getLocalBounds(), true, 2.0f), fc.getResult().withFileExtension ("png"));
                                      });
                                  }) }), 50);
        labelEdit.setTextToShowWhenEmpty (de ("Eigene Beschriftung (leer = Modellname)"), Theme::dim);
        labelEdit.onTextChange = [this] { deviceLabel = labelEdit.getText().substring (0, 40); lookChanged(); };
        labelEdit.setSize (300, 28);
        c.add (de ("Beschriftung"), de ("Text auf der Vorschau"), &labelEdit, 300);
        factCard ("Was ist das?", de ("Vier Stufen – das Lab zeigt immer, welche gilt."), lookFacts, tabLook);
        lookItems = {
            { "1. Virtuelle Vorschau", de ("Alles in diesem Reiter: Farben, Beschriftung, Display-Inhalt."), {}, {}, Korg::Status::verifiedOfficial, false },
            { de ("2. Export-Ressource"), de ("PNG-Bilder, Theme- und Design-Dateien zum Teilen oder Weiterverwenden."), {}, {}, Korg::Status::verifiedOfficial, false },
            { de ("3. Hardware-kompatibel (verifiziert)"), de ("Gibt es für keine Electribe – kein Grafikformat der Firmware ist belegt."), {}, {}, Korg::Status::unsupported },
            { "4. Experimentell", de ("Community-Firmware wie NewTribe-SX (ESX-1) hat eigene Werkzeuge. Das Lab erzeugt dafür keine Dateien."), "https://github.com/vxdy/NewTribe-SX", "NewTribe-SX (GitHub)", Korg::Status::experimental } };
        auto& t = form.section ("Themes", de ("Beispiel-Themes und eigene. Gespeichert als .kltheme in CUSTOM_LAB/Themes – portabel."));
        cardTab[&t] = tabLook;
        themeList.onDouble = [this] (int r) { auto ts = allThemes(); if (r >= 0 && r < (int) ts.size()) applyThemeByName (ts[(size_t) r].name); };
        t.addCustom (&themeList, 190);
        t.addCustom (buttonRow ({ button ("Anwenden", [this] { auto ts = allThemes(); int r = themeList.selected(); if (r >= 0 && r < (int) ts.size()) applyThemeByName (ts[(size_t) r].name); }, true),
                                  button ("Als neues Theme …", [this] { ask (de ("Theme speichern"), themeName.upToFirstOccurrenceOf (de (" (geändert)"), false, false) + de (" eigene"), [this] (juce::String n) { if (n.isNotEmpty()) saveThemeAs (n); }); }),
                                  button ("Duplizieren", [this]
                                  {
                                      auto ts = allThemes(); int r = themeList.selected();
                                      if (r < 0 || r >= (int) ts.size()) return;
                                      auto x = ts[(size_t) r];
                                      if (x.name == juce::String::fromUTF8 ("Classic Electribe")) x = Korg::originalTheme (device().id);
                                      x.name = Korg::uniqueThemeName (x.name + " Kopie"); x.builtIn = false; Korg::saveTheme (x); refreshLook();
                                  }),
                                  button ("Umbenennen …", [this]
                                  {
                                      auto ts = allThemes(); int r = themeList.selected();
                                      if (r < 0 || r >= (int) ts.size() || ts[(size_t) r].builtIn) { lookMessage (de ("Beispiel-Themes lassen sich nicht umbenennen – erst duplizieren.")); return; }
                                      auto old = ts[(size_t) r].name;
                                      ask (de ("Umbenennen"), old, [this, old] (juce::String n) { if (n.isNotEmpty()) Korg::renameTheme (old, n); refreshLook(); });
                                  }) }), 50);
        t.addCustom (buttonRow ({ button ("Löschen …", [this]
                                  {
                                      auto ts = allThemes(); int r = themeList.selected();
                                      if (r < 0 || r >= (int) ts.size() || ts[(size_t) r].builtIn) { lookMessage (de ("Beispiel-Themes lassen sich nicht löschen.")); return; }
                                      auto n = ts[(size_t) r].name;
                                      confirm (de ("Theme löschen"), n + de (" kommt in den Papierkorb."), [this, n] { Korg::deleteTheme (n); refreshLook(); });
                                  }),
                                  button ("Importieren …", [this] { chooseFile (de ("Theme importieren"), "*.kltheme;*.json", [this] (juce::File f) { Korg::LabTheme x; auto e = Korg::importTheme (f, &x); lookMessage (e.isEmpty() ? de ("Importiert: ") + x.name : e); refreshLook(); }); }),
                                  button ("Exportieren …", [this]
                                  {
                                      auto x = theme; x.name = themeName.upToFirstOccurrenceOf (de (" (geändert)"), false, false);
                                      chooser = std::make_unique<juce::FileChooser> (de ("Theme exportieren"), juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (Korg::safeName (x.name) + ".kltheme"), "*.kltheme");
                                      chooser->launchAsync (juce::FileBrowserComponent::saveMode, [x] (const juce::FileChooser& fc) { if (fc.getResult() != juce::File()) Korg::writeAtomic (fc.getResult().withFileExtension ("kltheme"), x.toJson()); });
                                  }) }), 50);
        Ui::caption (lookStatus, 12.0f);
        t.addCustom (&lookStatus, 40);
    }
    void pickColour (int element)
    {
        if (showOriginal) { lookMessage (de ("In der Vorher-Ansicht wird nichts geändert.")); return; }
        juce::Colour cur[] = { theme.body, theme.panel, theme.display, theme.led, theme.knob, theme.label };
        auto* sel = new juce::ColourSelector (juce::ColourSelector::showColourspace | juce::ColourSelector::showSliders | juce::ColourSelector::showColourAtTop);
        sel->setName (de (KorgUi::DevicePreview::elementName (element)));
        sel->setCurrentColour (cur[juce::jlimit (0, 5, element)]);
        sel->setSize (300, 380);
        struct L : juce::ChangeListener { KorgLabPage* o; int e; void changeListenerCallback (juce::ChangeBroadcaster* b) override { o->setElementColour (e, static_cast<juce::ColourSelector*> (b)->getCurrentColour()); } };
        auto* l = new L(); l->o = this; l->e = element;
        sel->addChangeListener (l);
        struct Owner : juce::Component { std::unique_ptr<L> l; std::unique_ptr<juce::ColourSelector> s; void resized() override { s->setBounds (getLocalBounds()); } };
        auto* own = new Owner(); own->l.reset (l); own->s.reset (sel); own->addAndMakeVisible (sel); own->setSize (300, 380);
        auto area = preview.getScreenBounds();
        juce::CallOutBox::launchAsynchronously (std::unique_ptr<juce::Component> (own), area, nullptr);
    }
    void lookMessage (const juce::String& m) { lookStatus.setText (m, juce::dontSendNotification); }
    void lookChanged() { saveLook(); refreshLook(); }
    void refreshLook()
    {
        preview.device = device().id;
        preview.theme = showOriginal ? Korg::originalTheme (device().id) : theme;
        preview.customLabel = showOriginal ? juce::String() : deviceLabel;
        preview.design = showOriginal ? nullptr : &design;
        if (! isPlaying()) preview.designFrame = canvas.frame;
        preview.repaint();
        juce::StringArray a, b;
        for (auto& t : allThemes()) { a.add ((t.name == themeName.upToFirstOccurrenceOf (de (" (geändert)"), false, false) ? Korg::u8 ("● ") : juce::String()) + t.name); b.add (t.builtIn ? de ("Beispiel") : de ("Eigenes")); }
        themeList.setRows (a, b);
        if (lookStatus.getText().isEmpty() || lookStatus.getText().startsWith (de ("Aktiv")))
            lookMessage (de ("Aktiv: ") + themeName + (showOriginal ? de ("  ·  Ansicht: VORHER (Original)") : de ("  ·  Ansicht: NACHHER")));
    }

    // ================================================ PIXEL-STUDIO: Startbildschirm, Grafik, Animation
    void buildPixel()
    {
        auto& c = form.section ("Grafik-Editor (Vorschau & Export)", de ("Größe frei wählbar – die Display-Auflösung der Geräte ist nicht belegt. Ergebnis: Vorschau und PNG/Design-Dateien."));
        cardTab[&c] = tabPixel;
        for (auto sz : { "128 x 64", "128 x 32", "96 x 64", "64 x 32", "160 x 80", "240 x 128" }) sizeBox.addItem (sz, sizeBox.getNumItems() + 1);
        sizeBox.onChange = [this]
        {
            auto t = juce::StringArray::fromTokens (sizeBox.getText(), "x", "");
            int w = t[0].trim().getIntValue(), h = t[1].trim().getIntValue();
            if (w == design.width && h == design.height) return;
            confirm (de ("Größe ändern"), de ("Alle Bilder werden geleert. Rückgängig ist möglich."), [this, w, h]
            {
                history.push (design);
                auto keepPal = design.palette; design.reset (w, h); design.palette = keepPal; canvas.frame = 0; designChanged();
            });
        };
        sizeBox.setSize (160, 28);
        c.add (de ("Größe (Pixel)"), de ("frei gewählt, nicht geräte-belegt"), &sizeBox, 160);
        for (auto& pl : Korg::palettes()) paletteBox.addItem (Korg::u8 (pl.name), paletteBox.getNumItems() + 1);
        paletteBox.onChange = [this]
        {
            int i = paletteBox.getSelectedItemIndex();
            if (i < 0) return;
            history.push (design);
            std::vector<juce::Colour> pal; for (auto c2 : Korg::palettes()[(size_t) i].colours) pal.push_back (juce::Colour (c2));
            Korg::applyPalette (design, pal);
            paletteBar.selected = juce::jmin (paletteBar.selected, (int) pal.size() - 1); canvas.colour = (uint8_t) paletteBar.selected;
            designChanged();
        };
        paletteBox.setSize (220, 28);
        c.add ("Palette", de ("Doppelklick auf ein Farbfeld: Farbe ändern"), &paletteBox, 220);
        toolBar.onChange = [this] (int t) { canvas.tool = t; };
        c.addCustom (&toolBar, 52);
        canvas.design = &design; canvas.history = &history;
        canvas.onChange = [this] { designChanged (false); };
        canvas.onTextRequest = [this] (juce::Point<int> pt)
        {
            ask (de ("Text einfügen"), "OSTLERTEKKER", [this, pt] (juce::String txt)
            {
                if (txt.isEmpty()) return;
                history.push (design);
                design.text (canvas.frame, pt.x, pt.y, txt, (float) juce::jmax (8, design.height / 4), canvas.colour, true);
                designChanged();
            });
        };
        c.addCustom (&canvas, 380);
        paletteBar.design = &design;
        paletteBar.onSelect = [this] (int i) { canvas.colour = (uint8_t) i; };
        paletteBar.onEdit = [this] (int i)
        {
            auto* sel = new juce::ColourSelector (juce::ColourSelector::showColourspace | juce::ColourSelector::showSliders | juce::ColourSelector::showColourAtTop);
            sel->setCurrentColour (design.palette[(size_t) i]); sel->setSize (300, 360);
            struct L : juce::ChangeListener { KorgLabPage* o; int i; void changeListenerCallback (juce::ChangeBroadcaster* b) override
                { o->design.palette[(size_t) i] = static_cast<juce::ColourSelector*> (b)->getCurrentColour().withAlpha (1.0f); o->designChanged(); } };
            auto* l = new L(); l->o = this; l->i = i; sel->addChangeListener (l);
            struct Owner : juce::Component { std::unique_ptr<L> l; std::unique_ptr<juce::ColourSelector> s; void resized() override { s->setBounds (getLocalBounds()); } };
            auto* own = new Owner(); own->l.reset (l); own->s.reset (sel); own->addAndMakeVisible (sel); own->setSize (300, 360);
            juce::CallOutBox::launchAsynchronously (std::unique_ptr<juce::Component> (own), paletteBar.getScreenBounds(), nullptr);
        };
        c.addCustom (&paletteBar, 40);
        c.addCustom (buttonRow ({ button ("Rückgängig", [this] { undo(); }), button ("Wiederholen", [this] { redo(); }),
                                  button ("Bild leeren", [this] { history.push (design); design.clear (canvas.frame); designChanged(); }),
                                  button ("Invertieren", [this] { history.push (design); design.invert (canvas.frame); designChanged(); }) }), 50);

        auto& im = form.section ("Bild importieren", de ("PNG, BMP, JPEG oder GIF (nur erstes Bild). Wird auf Größe und Palette umgerechnet."));
        cardTab[&im] = tabPixel;
        for (auto f : { "Einpassen (Rand)", "Füllen (Zuschnitt)", "Strecken" }) fitBox.addItem (Korg::u8 (f), fitBox.getNumItems() + 1);
        fitBox.setSelectedItemIndex (0, juce::dontSendNotification); fitBox.setSize (200, 28);
        im.add (de ("Anpassen"), {}, &fitBox, 200);
        ditherToggle.setToggleState (true, juce::dontSendNotification);
        im.add ("Dithering", de ("Feine Verläufe mit wenigen Farben (Floyd-Steinberg)"), &ditherToggle, 60);
        im.addCustom (buttonRow ({ button ("Bild importieren …", [this] { chooseFile (de ("Bild importieren"), "*.png;*.bmp;*.gif;*.jpg;*.jpeg", [this] (juce::File f) { importImageFile (f); }); }, true),
                                   button ("PNG-Folge als Animation …", [this]
                                   {
                                       chooser = std::make_unique<juce::FileChooser> (de ("Bilder wählen"), juce::File::getSpecialLocation (juce::File::userDesktopDirectory), "*.png;*.bmp;*.gif;*.jpg");
                                       chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                                                             [this] (const juce::FileChooser& fc) { if (! fc.getResults().isEmpty()) importSequence (fc.getResults()); });
                                   }) }), 50);

        auto& an = form.section ("Animation", de ("Bilder anlegen, sortieren, Dauer je Bild, Schleife. Anzeige auch im Display der Look-Vorschau."));
        cardTab[&an] = tabPixel;
        strip.design = &design;
        strip.onSelect = [this] (int i) { stopPlayback(); canvas.frame = i; refreshPixel(); };
        an.addCustom (&strip, 100);
        an.addCustom (buttonRow ({ button ("+ Bild", [this] { history.push (design); if (design.numFrames() < 256) canvas.frame = design.addFrame (canvas.frame, false); designChanged(); }),
                                   button ("Duplizieren", [this] { history.push (design); if (design.numFrames() < 256) canvas.frame = design.addFrame (canvas.frame, true); designChanged(); }),
                                   button ("Löschen", [this] { history.push (design); if (design.removeFrame (canvas.frame)) canvas.frame = juce::jmin (canvas.frame, design.numFrames() - 1); designChanged(); }),
                                   button ("◀ nach vorn", [this] { history.push (design); if (design.moveFrame (canvas.frame, canvas.frame - 1)) --canvas.frame; designChanged(); }),
                                   button ("nach hinten ▶", [this] { history.push (design); if (design.moveFrame (canvas.frame, canvas.frame + 1)) ++canvas.frame; designChanged(); }) }), 50);
        durSlider.setRange (20, 2000, 10); durSlider.setTextValueSuffix (" ms");
        durSlider.setSliderStyle (juce::Slider::LinearHorizontal); durSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 22);
        durSlider.onDragStart = [this] { history.push (design); };
        durSlider.onValueChange = [this] { design.frames[(size_t) canvas.frame].durationMs = (int) durSlider.getValue(); designChanged (false); strip.repaint(); };
        durSlider.setSize (260, 28);
        an.add (de ("Dauer dieses Bildes"), {}, &durSlider, 260);
        loopToggle.onClick = [this] { design.loop = loopToggle.getToggleState(); designChanged (false); };
        an.add ("Schleife", {}, &loopToggle, 60);
        onionToggle.setToggleState (true, juce::dontSendNotification);
        onionToggle.onClick = [this] { canvas.onion = onionToggle.getToggleState(); canvas.repaint(); };
        an.add ("Zwiebelhaut", de ("Vorheriges Bild blass anzeigen"), &onionToggle, 60);
        an.addCustom (buttonRow ({ button ("▶ Abspielen", [this] { startPlayback(); }, true), button ("■ Stopp", [this] { stopPlayback(); }) }), 50);

        auto& ex = form.section ("Export", de ("PNG je Bild, Sprite-Sheet, .kldesign und LIESMICH. Kein Geräte-Export – kein Format belegt."));
        cardTab[&ex] = tabPixel;
        auto exportTo = [this] (int scale)
        {
            chooser = std::make_unique<juce::FileChooser> (de ("Ordner für den Export"), juce::File::getSpecialLocation (juce::File::userDesktopDirectory), "");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this, scale] (const juce::FileChooser& fc)
            {
                if (fc.getResult().isDirectory()) exportDesignTo (fc.getResult().getChildFile (Korg::safeName (design.name) + "_Export"), scale);
            });
        };
        ex.addCustom (buttonRow ({ button ("Exportieren (1:1) …", [exportTo] { exportTo (1); }, true), button ("Exportieren (4-fach) …", [exportTo] { exportTo (4); }),
                                   button ("Design laden …", [this] { chooseFile (de ("Design laden"), "*.kldesign", [this] (juce::File f)
                                   {
                                       Korg::Design d;
                                       if (f.getSize() < 32 * 1024 * 1024 && Korg::Design::fromJson (f.loadFileAsString(), d)) { history.push (design); design = d; canvas.frame = 0; designChanged(); pixelMessage (de ("Geladen: ") + f.getFileName()); }
                                       else pixelMessage (de ("Keine gültige .kldesign-Datei"));
                                   }); }) }), 50);
        Ui::caption (pixelStatus, 12.0f);
        ex.addCustom (&pixelStatus, 40);
    }
    void pixelMessage (const juce::String& m) { pixelStatus.setText (m, juce::dontSendNotification); }
    void designChanged (bool full = true)
    {
        canvas.frame = juce::jlimit (0, design.numFrames() - 1, canvas.frame);
        saveDesignSoon();
        if (full) refreshPixel();
        else { canvas.repaint(); strip.repaint(); }
        preview.designFrame = canvas.frame; preview.repaint();
    }
    void refreshPixel()
    {
        canvas.frame = juce::jlimit (0, design.numFrames() - 1, canvas.frame);
        sizeBox.setText (juce::String (design.width) + " x " + juce::String (design.height), juce::dontSendNotification);
        paletteBar.selected = juce::jmin (paletteBar.selected, (int) design.palette.size() - 1);
        toolBar.setSelected (canvas.tool, false);
        {
            int match = -1;
            for (int i = 0; i < (int) Korg::palettes().size() && match < 0; ++i)
            {
                auto& cs = Korg::palettes()[(size_t) i].colours;
                bool same = cs.size() == design.palette.size();
                for (size_t k = 0; same && k < cs.size(); ++k) same = juce::Colour (cs[k]) == design.palette[k];
                if (same) match = i;
            }
            if (match >= 0) paletteBox.setSelectedItemIndex (match, juce::dontSendNotification);
            else paletteBox.setText (de ("Eigene Farben"), juce::dontSendNotification);
        }
        durSlider.setValue (design.frames[(size_t) canvas.frame].durationMs, juce::dontSendNotification);
        loopToggle.setToggleState (design.loop, juce::dontSendNotification);
        strip.selected = canvas.frame;
        canvas.repaint(); paletteBar.repaint(); strip.repaint();
        if (pixelStatus.getText().isEmpty() || pixelStatus.getText().startsWith (de ("Bild ")))
            pixelMessage (de ("Bild ") + juce::String (canvas.frame + 1) + "/" + juce::String (design.numFrames()) + Korg::u8 ("  ·  ") + juce::String (design.width) + " x " + juce::String (design.height)
                          + Korg::u8 ("  ·  ") + juce::String ((int) design.palette.size()) + de (" Farben  ·  gesamt ") + juce::String (design.totalMs()) + " ms");
    }

    // ================================================ PATCHES (nur visuell)
    void buildPatches()
    {
        auto& n = form.section ("Neuer visueller Patch", de ("Bündelt aktuellen Look und Pixel-Design mit Prüfsumme. Verändert keine Firmware."));
        cardTab[&n] = tabPatches;
        patchDesc.setTextToShowWhenEmpty (de ("Beschreibung"), Theme::dim); patchDesc.setSize (360, 28);
        patchAuthor.setTextToShowWhenEmpty ("Autor", Theme::dim); patchAuthor.setText ("OSTLERTEKKER", juce::dontSendNotification); patchAuthor.setSize (240, 28);
        n.add ("Beschreibung", {}, &patchDesc, 360);
        n.add ("Autor", {}, &patchAuthor, 240);
        n.addCustom (buttonRow ({ button ("Patch anlegen", [this] { createPatchNow (patchDesc.getText(), patchAuthor.getText()); }, true) }), 50);
        auto& l = form.section ("Patches", de ("Gespeichert in CUSTOM_LAB/Patches als .klpatch"));
        cardTab[&l] = tabPatches;
        patchList.onSelect = [this] (int) { refreshPatchInfo(); relayout(); };
        l.addCustom (&patchList, 170);
        auto selectedPatch = [this] () -> std::optional<Korg::Patch> { auto ps = Korg::listPatches(); int r = patchList.selected(); if (r >= 0 && r < (int) ps.size()) return ps[(size_t) r]; return std::nullopt; };
        l.addCustom (buttonRow ({ button ("Laden", [this, selectedPatch] { if (auto p = selectedPatch()) patchStatus.setText (loadPatch (*p) ? de ("Geladen – siehe Look und Pixel-Studio") : de ("Patch beschädigt – nicht geladen"), juce::dontSendNotification); }, true),
                                  button ("Prüfen", [this, selectedPatch] { if (auto p = selectedPatch()) patchStatus.setText (Korg::patchIntact (*p) ? de ("Prüfsumme stimmt") : de ("Prüfsumme stimmt NICHT"), juce::dontSendNotification); }),
                                  button ("Exportieren …", [this, selectedPatch]
                                  {
                                      auto p = selectedPatch(); if (! p) return;
                                      chooser = std::make_unique<juce::FileChooser> (de ("Patch exportieren"), juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (p->file.getFileName()), "*.klpatch");
                                      auto src = p->file;
                                      chooser->launchAsync (juce::FileBrowserComponent::saveMode, [src] (const juce::FileChooser& fc) { if (fc.getResult() != juce::File()) src.copyFileTo (fc.getResult().withFileExtension ("klpatch")); });
                                  }),
                                  button ("Importieren …", [this] { chooseFile (de ("Patch importieren"), "*.klpatch", [this] (juce::File f) { Korg::Patch p; auto e = Korg::importPatch (f, &p); patchStatus.setText (e.isEmpty() ? de ("Importiert: ") + p.id.substring (0, 8) : e, juce::dontSendNotification); refreshPatches(); }); }),
                                  button ("Löschen …", [this, selectedPatch]
                                  {
                                      auto p = selectedPatch(); if (! p) return;
                                      auto f = p->file;
                                      confirm (de ("Patch löschen"), de ("Kommt in den Papierkorb."), [this, f] { f.moveToTrash() || f.deleteFile(); refreshPatches(); relayout(); });
                                  }) }), 50);
        Ui::caption (patchStatus, 12.0f);
        l.addCustom (&patchStatus, 40);
        factCard ("Patch-Details", {}, patchFacts, tabPatches);
    }
    void refreshPatches()
    {
        juce::StringArray a, b;
        for (auto& p : Korg::listPatches())
        {
            auto* pr = Korg::profile (p.device);
            a.add ((p.description.isNotEmpty() ? p.description : de ("Ohne Beschreibung")) + "  (" + p.id.substring (0, 8) + ")");
            b.add ((pr ? pr->name : p.device) + Korg::u8 ("  ·  ") + p.created.formatted ("%d.%m.%Y %H:%M"));
        }
        patchList.setRows (a, b);
        refreshPatchInfo();
    }
    void refreshPatchInfo()
    {
        auto ps = Korg::listPatches(); int r = patchList.selected();
        if (r < 0 || r >= (int) ps.size()) { patchFacts.setItems ({ { {}, de ("Patch in der Liste wählen."), {}, {}, Korg::Status::unknown, false } }); return; }
        auto& p = ps[(size_t) r];
        auto* pr = Korg::profile (p.device);
        patchFacts.setItems ({
            { "Patch-ID", p.id, {}, {}, Korg::Status::unknown, false },
            { de ("Zielgerät / Firmware"), (pr ? pr->name : p.device) + Korg::u8 ("  ·  ") + (p.firmware.isNotEmpty() ? p.firmware : de ("keine Angabe")), {}, {}, Korg::Status::unknown, false },
            { "Beschreibung / Autor", p.description + Korg::u8 ("  ·  ") + p.author, {}, {}, Korg::Status::unknown, false },
            { de ("Kategorie / Ressourcen"), p.category + de ("  ·  Theme + Pixel-Design (eingebettet)"), {}, {}, Korg::Status::unknown, false },
            { de ("Kompatibilität"), p.compatibility(), {}, {}, Korg::Status::unsupported },
            { de ("Integrität"), Korg::patchIntact (p) ? de ("SHA-256 stimmt: ") + p.sha256.substring (0, 16) + Korg::u8 ("…") : de ("Prüfsumme stimmt NICHT"), {}, {}, Korg::patchIntact (p) ? Korg::Status::verifiedOfficial : Korg::Status::unsupported },
            { de ("Verifizierung"), p.verification(), {}, {}, Korg::Status::unknown },
            { de ("Umkehrbarkeit"), p.reversibility(), {}, {}, Korg::Status::verifiedOfficial, false } });
    }

    // ================================================ Look/Design speichern (Projekt oder Ablage)
    juce::File lookFolder() const { return project.valid() ? project.folder : Korg::root().getChildFile ("Scratch"); }
    void saveLook()
    {
        if (! lookLoaded) return;
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty ("theme", theme.toJson()); o->setProperty ("themeName", themeName); o->setProperty ("label", deviceLabel);
        Korg::writeAtomic (lookFolder().getChildFile ("themes").getChildFile ("look.json"), juce::JSON::toString (juce::var (o.release())));
        saveDesignNow();
    }
    void saveDesignSoon() { saveDesignNow(); }
    void saveDesignNow() { if (lookLoaded) Korg::writeAtomic (lookFolder().getChildFile ("graphics").getChildFile ("design.kldesign"), design.toJson()); }
    void loadLook()
    {
        lookLoaded = false;
        auto v = juce::JSON::parse (lookFolder().getChildFile ("themes").getChildFile ("look.json").loadFileAsString());
        Korg::LabTheme t;
        if (Korg::LabTheme::fromJson (v["theme"].toString(), t)) { theme = t; themeName = v["themeName"].toString(); }
        else { theme = Korg::originalTheme (device().id); themeName = juce::String::fromUTF8 ("Classic Electribe"); }
        deviceLabel = v["label"].toString().substring (0, 40);
        labelEdit.setText (deviceLabel, juce::dontSendNotification);
        Korg::Design d;
        auto df = lookFolder().getChildFile ("graphics").getChildFile ("design.kldesign");
        if (df.getSize() < 32 * 1024 * 1024 && Korg::Design::fromJson (df.loadFileAsString(), d)) design = d;
        else
        {
            design = Korg::Design();
            design.text (0, 6, 18, "OSTLERTEKKER", 15.0f, 1, true);
            design.rect (0, 0, 0, design.width - 1, design.height - 1, 1, false);
        }
        history = {}; canvas.frame = 0;
        lookLoaded = true;
    }

    struct PlayTimer : juce::Timer
    {
        KorgLabPage* owner = nullptr;
        double last = 0;
        void timerCallback() override
        {
            auto now = juce::Time::getMillisecondCounterHiRes();
            int ms = last > 0 ? (int) (now - last) : 33; last = now;
            if (owner) owner->advancePlayback (ms);
        }
    };

    void refreshAll()
    {
        refreshOverview(); refreshDevice(); refreshFirmware(); refreshInstall(); refreshBackup(); refreshDocs(); refreshProjects(); refreshLook(); refreshPixel(); refreshPatches();
        archiveStatus.setText (lastMessage, juce::dontSendNotification);
        repaint();
    }

    // ------------------------------------------------ Zustand (Geraet + offenes Projekt)
    void loadState()
    {
        auto v = juce::JSON::parse (Korg::root().getChildFile ("lab_state.json").loadFileAsString());
        for (int i = 0; i < (int) Korg::profiles().size(); ++i) if (Korg::profiles()[(size_t) i].id == v["device"].toString()) deviceIndex = i;
        auto pf = v["project"].toString();
        if (pf.isNotEmpty() && juce::File::isAbsolutePath (pf))
            if (auto p = Korg::loadProject (juce::File (pf)); p.valid()) project = p;
    }
    void saveState()
    {
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty ("device", device().id);
        o->setProperty ("project", project.valid() ? project.folder.getFullPathName() : juce::String());
        Korg::writeAtomic (Korg::root().getChildFile ("lab_state.json"), juce::JSON::toString (juce::var (o.release())));
    }

    NanoUi::SegmentBar tabs { juce::StringArray { "-" } };
    std::vector<int> tabIds;
    int current = 0;
    bool advanced = false;                 // Erweiterte Infos: auch Unbelegtes, Experimentelles, Nicht-Unterstuetztes zeigen
    juce::ComboBox deviceBox;
    std::map<Ui::Card*, int> cardTab;
    std::vector<std::pair<Ui::Card*, KorgUi::FactList*>> factCards;
    juce::OwnedArray<FactHolder> holders;
    juce::OwnedArray<juce::TextButton> buttons;
    juce::OwnedArray<ButtonRow> rows;
    juce::OwnedArray<juce::ToggleButton> checks;
    Ui::Card* checkCard = nullptr;
    KorgUi::FactList overviewList, stageList, deviceFacts, firmwareFacts, installSteps, recoveryFacts, docsFacts;
    KorgUi::SimpleList archiveList, backupList, projectList;
    KorgUi::DiffMap diffMap;
    juce::TextEditor reportBox, hexBox, docSearch;
    juce::Label archiveStatus, backupStatus, prepStatus, compareLabel;
    std::unique_ptr<juce::FileChooser> chooser;
    int deviceIndex = 0;
    Korg::Project project;
    juce::File analysedFile;
    Korg::Analysis analysis;
    juce::String compareInfo, lastMessage;
    juce::int64 hexOffset = 0;
    static constexpr juce::int64 hexPage = 4096;
    // Look / Pixel / Patches
    Korg::Design design;
    Korg::History history;
    Korg::LabTheme theme = Korg::originalTheme ("esx1_sm");
    juce::String themeName { juce::String::fromUTF8 ("Classic Electribe") }, deviceLabel;
    bool showOriginal = false, lookLoaded = false;
    int playMs = 0, canvasPlay = 0;
    PlayTimer player;
    KorgUi::DevicePreview preview;
    KorgUi::PixelCanvas canvas;
    KorgUi::PaletteBar paletteBar;
    KorgUi::FrameStrip strip;
    NanoUi::SegmentBar toolBar { juce::StringArray { "Stift", "Radierer", juce::String::fromUTF8 ("Füllen"), "Linie", "Rechteck", juce::String::fromUTF8 ("Fläche"), "Text" } };
    juce::ComboBox sizeBox, paletteBox, fitBox;
    juce::ToggleButton ditherToggle, loopToggle, onionToggle;
    juce::Slider durSlider;
    juce::TextEditor labelEdit, patchDesc, patchAuthor;
    juce::Label lookStatus, pixelStatus, patchStatus;
    KorgUi::FactList lookFacts, patchFacts, functionList;
    std::vector<KorgUi::FactList::Item> stageItems, lookItems;
    juce::ToggleButton advancedToggle;
    juce::OwnedArray<FirmwareRow> fwRows;
    juce::OwnedArray<Korg::Download> downloads;
    DownloadPoll poll;
    juce::HyperlinkButton licenseLink;
    Ui::Card *korgCard = nullptr, *zipCard = nullptr, *hintCard = nullptr;
    KorgUi::SimpleList zipList;
    juce::TextEditor zipPreview;
public:
    juce::String testUrlOverride;          // Tests: lokaler Server statt KORG
    bool testNoAutoOpen = false;
    FirmwareRow& firmwareRow (int i) { return *fwRows[i]; }
    bool anyDownloadRunning() const { for (auto* d : downloads) if (d->getState() == Korg::Download::State::running) return true; return false; }
    void pumpDownloads() { pollDownloads(); }
    juce::StringArray zipNames() const { juce::StringArray n; for (auto& e : Korg::zipEntries (analysedFile)) n.add (e.name); return n; }
    juce::String zipPreviewOf (int i) { zipList.select (i); return zipPreview.getText(); }
private:
    KorgUi::SimpleList themeList, patchList;
};
