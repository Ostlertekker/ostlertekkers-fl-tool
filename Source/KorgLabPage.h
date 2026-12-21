#pragma once
#include <JuceHeader.h>
#include "Theme.h"
#include "Text.h"
#include "Ui.h"
#include "NanoWidgets.h"
#include "KorgCore.h"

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
        tabs.onChange = [this] (int t) { showTab (t); };
        addAndMakeVisible (tabs);
        addAndMakeVisible (deviceBox);
        loadState();
        buildOverview(); buildDevice(); buildFirmware(); buildAnalysis(); buildInstall(); buildBackup(); buildDocs(); buildProjects();
        deviceBox.setSelectedItemIndex (deviceIndex, juce::dontSendNotification);
        refreshAll();
        showTab (tabOverview);
    }
    ~KorgLabPage() override { if (project.valid()) Korg::saveProject (project); }

    enum { tabOverview, tabDevice, tabFirmware, tabAnalysis, tabInstall, tabBackup, tabDocs, tabProjects };
    void showTab (int t)
    {
        tabs.setSelected (t, false);
        for (auto& [card, tab] : cardTab) card->setVisible (tab == t);
        refreshAll();
        relayout();
    }
    int currentTab() const { return tabs.getSelected(); }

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
        refreshAll(); relayout();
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
        project = p;
        for (int i = 0; i < (int) Korg::profiles().size(); ++i) if (Korg::profiles()[(size_t) i].id == p.device) deviceIndex = i;
        deviceBox.setSelectedItemIndex (deviceIndex, juce::dontSendNotification);
        saveState(); refreshAll(); relayout();
    }
    void toggleStep (int i)
    {
        if (! project.valid()) return;
        auto key = device().id + ":" + juce::String (i);
        if (project.checklist.contains (key)) project.checklist.removeString (key); else project.checklist.add (key);
        Korg::saveProject (project);
        refreshInstall();
    }
    juce::String reportText() const { return reportBox.getText(); }
    juce::String overviewText() const { juce::String s; for (auto& it : overviewList.getItems()) s << it.heading << ": " << it.text << "\n"; return s; }
    const KorgUi::FactList& installList() const { return installSteps; }
    const KorgUi::FactList& docsList() const { return docsFacts; }
    void setDocSearch (const juce::String& s) { docSearch.setText (s, juce::dontSendNotification); refreshDocs(); relayout(); }
    bool installPrepAllowed() const { return device().updateStatus == Korg::Status::verifiedOfficial && ! Korg::firmwareFor (device().id).empty(); }
    juce::String getLastMessage() const { return lastMessage; }

    void resized() override
    {
        deviceBox.setBounds (getWidth() - 22 - 300, 24, 300, 30);
        tabs.setBounds (36, 84, juce::jmin (820, getWidth() - 58), 32);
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
        auto& st = factCard ("Ausbaustand", de ("Was in dieser Version fertig ist – und was noch nicht."), stageList, tabOverview);
        juce::ignoreUnused (st);
        stageList.setItems ({
            { "Fertig", de ("Geräteprofile, Firmware-Zentrum mit Archiv und SHA-256, Analyse mit Hex-Ansicht und Dateivergleich, Installations-Assistent je Gerät, Sicherungen mit Prüfung, Dokumentation, Projekte."), {}, {}, Korg::Status::verifiedOfficial, false },
            { de ("Noch nicht eingebaut"), de ("Visual Customizer, Startbildschirm-Designer, Animation Studio, Grafik-Editor, Theme-Manager und Patch-Manager folgen in den nächsten Stufen. "
                                               "Für keine Electribe ist ein Firmware-Grafikformat belegt – Designs werden dann als Vorschau/Export gekennzeichnet, nicht als Geräte-Mod."), {}, {}, Korg::Status::unknown, false } });
    }
    void refreshOverview()
    {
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
        overviewList.setItems (it);
    }

    // ------------------------------------------------ Geraet
    void buildDevice() { factCard ("Geräteprofil", de ("Alle Angaben mit Quelle und Status. Unbelegtes ist als „Unbekannt“ markiert."), deviceFacts, tabDevice); }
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
        deviceFacts.setItems (it);
    }

    // ------------------------------------------------ Firmware
    void buildFirmware()
    {
        factCard ("Bekannte Versionen", de ("Nur Versionen mit Quelle. Prüfsummen hat KORG nicht veröffentlicht – daher leer."), firmwareFacts, tabFirmware);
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
            it.push_back ({ de ("Keine belegte Version"), de ("Für dieses Gerät wurde keine offizielle Firmware gefunden. Hier wird nichts erfunden – eigene Dateien kannst du trotzdem archivieren und analysieren."), {}, {}, Korg::Status::unknown });
        firmwareFacts.setItems (it);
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
        installSteps.setItems (it);
        for (int i = 0; i < checks.size(); ++i)
        {
            bool vis = i < (int) it.size();
            checks[i]->setButtonText (vis ? it[(size_t) i].heading : juce::String());
            checks[i]->setToggleState (project.valid() && project.checklist.contains (d.id + ":" + juce::String (i)), juce::dontSendNotification);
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
        docsFacts.setItems (it);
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

    void refreshAll()
    {
        refreshOverview(); refreshDevice(); refreshFirmware(); refreshInstall(); refreshBackup(); refreshDocs(); refreshProjects();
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

    NanoUi::SegmentBar tabs { juce::StringArray { juce::String::fromUTF8 ("Übersicht"), juce::String::fromUTF8 ("Gerät"), "Firmware", "Analyse", "Installation", "Sicherung", "Doku", "Projekte" } };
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
};
