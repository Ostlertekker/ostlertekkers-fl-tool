#pragma once
#include <JuceHeader.h>
#include "Ui.h"
#include "AppSettings.h"
#include "FLMidiSetup.h"
#include "KickBuilderPage.h"
#include "Background.h"
#include "MidiPorts.h"
#include "NanoWidgets.h"
#include "Platform.h"
#ifndef OTFL_NOVASTAGE
 #define OTFL_NOVASTAGE 0
#endif
#if OTFL_NOVASTAGE
 #include "NovaData.h"
 #include "NovaSuite.h"
#endif

// NovaStage (von AKSSIR): FL-Skripte einrichten und den virtuellen MIDI-Port anlegen, den die Runtime ohne Controller braucht.
// Die Skripte liegen im privaten Repo und stecken als ZIP im Programm.
namespace NovaStage
{
    inline const char* portName = "Nova Stage Runtime";

    struct Script { const char* folder; const char* title; const char* hint; };
    static const Script runtimeScript { "Nova Stage Runtime", "Runtime", "Läuft in FL mit und meldet Melo, BPM und Restzeit an NovaStage. Geht auch ohne Controller." };
    static const Script linkPadsScript { "APC Mini MK2 Link Pads", "Link Pads", "Pads frei mit FL verknüpfen (Link to controller)." };
    static const char* const akssirLink = "https://beacons.ai/akssir?utm_source=ig&utm_medium=social&utm_content=link_in_bio";

    enum class State { missing, outdated, current };

    // Dateien eines Skripts aus dem ZIP: Name -> Inhalt
    inline std::map<juce::String, juce::MemoryBlock> filesOf (juce::ZipFile& zip, const juce::String& folder)
    {
        std::map<juce::String, juce::MemoryBlock> out;
        for (int i = 0; i < zip.getNumEntries(); ++i)
        {
            auto name = zip.getEntry (i)->filename.replaceCharacter ('\\', '/');
            if (! name.startsWith (folder + "/") || name.endsWithChar ('/')) continue;
            auto rel = name.substring (folder.length() + 1);
            if (rel.contains ("..") || rel.containsChar ('/')) continue;
            if (std::unique_ptr<juce::InputStream> in { zip.createStreamForEntry (i) }) in->readIntoMemoryBlock (out[rel]);
        }
        return out;
    }
    inline State stateOf (juce::ZipFile& zip, const juce::String& folder, const juce::File& hardware)
    {
        auto dir = hardware.getChildFile (folder);
        bool any = false, all = true;
        for (auto& [name, data] : filesOf (zip, folder))
        {
            juce::MemoryBlock old; auto f = dir.getChildFile (name);
            if (f.existsAsFile() && f.loadFileAsData (old)) { any = true; all = all && old == data; } else all = false;
        }
        return ! any ? State::missing : all ? State::current : State::outdated;
    }
    // Vorhandene, andere Dateien wandern nach "Sicherungen/FL-Skripte/<Ordner> <Zeit>" (ausserhalb von FL, sonst zeigt FL sie doppelt)
    inline juce::Result install (juce::ZipFile& zip, const juce::String& folder, const juce::File& hardware, const juce::File& backups)
    {
        auto files = filesOf (zip, folder);
        if (files.empty()) return juce::Result::fail (de ("Skript fehlt im Programm."));
        auto dir = hardware.getChildFile (folder);
        if (auto r = dir.createDirectory(); r.failed()) return r;
        auto backup = backups.getChildFile (folder + " " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S")).getNonexistentSibling();
        for (auto& [name, data] : files)
        {
            auto f = dir.getChildFile (name); juce::MemoryBlock old;
            if (f.existsAsFile() && f.loadFileAsData (old) && old != data)
            {
                if (backup.createDirectory().failed() || ! f.copyFileTo (backup.getChildFile (name)))
                    return juce::Result::fail (de ("Sicherung ging nicht, deshalb wurde nichts ersetzt."));
            }
        }
        for (auto& [name, data] : files)
            if (! dir.getChildFile (name).replaceWithData (data.getData(), data.getSize()))
                return juce::Result::fail (de ("Datei konnte nicht geschrieben werden: ") + name);
        return juce::Result::ok();
    }

    inline juce::File hardwareDir() { return FLMidiSetup::flUserDataFolder().getChildFile ("FL Studio/Settings/Hardware"); }

    // Eine Zeile "Skript installieren": Zustand, Rueckfrage, Sicherung
   #if OTFL_NOVASTAGE
    class ScriptRow
    {
    public:
        ScriptRow (Ui::Card& card, const Script& x, AppSettings& s, std::function<void (const juce::String&)> sayText) : script (x), settings (s), say (std::move (sayText))
        {
            button.setSize (150, 28); card.add (de (x.title), de (x.hint), &button, 150);
            button.onClick = [this] { ask(); }; refresh();
        }
        void refresh()
        {
            const auto st = stateOf (zip, script.folder, hardwareDir());
            button.setButtonText (st == State::current ? de ("Installiert") : st == State::outdated ? de ("Ersetzen …") : de ("Installieren")); button.setEnabled (st != State::current); state = st;
        }
        State state = State::missing;
        juce::TextButton button;
    private:
        void ask()
        {
            if (stateOf (zip, script.folder, hardwareDir()) != State::outdated) { run(); return; }
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, de ("Skript ersetzen"),
                de ("In FL liegt schon ein anderes Skript in diesem Ordner. Es wird gesichert und dann ersetzt."), de ("Ersetzen"), de ("Abbrechen"), nullptr,
                juce::ModalCallbackFunction::create ([this, safe = juce::Component::SafePointer<juce::TextButton> (&button)] (int ok) { if (ok != 0 && safe != nullptr) run(); }));
        }
        void run()
        {
            const bool replaced = stateOf (zip, script.folder, hardwareDir()) == State::outdated;
            auto r = install (zip, script.folder, hardwareDir(), settings.file->getFile().getSiblingFile ("Sicherungen").getChildFile ("FL-Skripte"));
            say (r.wasOk() && replaced ? de ("Ersetzt, das alte Skript ist gesichert. Läuft FL gerade, bitte einmal neu starten.") : r.wasOk() ? de ("Installiert. In FL unter Options → MIDI Settings beim Gerät als „Controller type“ wählen.") : r.getErrorMessage()); refresh();
        }
        Script script; AppSettings& settings; std::function<void (const juce::String&)> say;
        juce::MemoryInputStream data { NovaData::skripte_zip, (size_t) NovaData::skripte_zipSize, false };
        juce::ZipFile zip { data };
    };
   #endif

    class SetupPage : public Ui::Page, private juce::Timer
    {
    public:
        explicit SetupPage (AppSettings& s, MidiPorts::Manager& m)
            : Ui::Page (OTFL_NOVASTAGE ? de ("Einrichten") : juce::String ("NovaStage"), de ("Live spielen mit einem Pattern: das Skript für FL Studio und der passende MIDI-Port.")), settings (s), ports (m)
        {
           #if OTFL_NOVASTAGE
            auto& st = form.section ("Status", de ("Alles grün: NovaStage und FL Studio arbeiten zusammen."));
            st.addCustom (&status3, StatusList::rowHeight * 3 + 12);
            auto& sc = form.section (de ("Skript für FL Studio"), de ("Danach in FL unter MIDI Settings auswählen."));
            runtime = std::make_unique<ScriptRow> (sc, runtimeScript, settings, [this] (const juce::String& t) { say (t); });
           #endif
            auto& mp = form.section (de ("MIDI-Ports"), de ("Ein Kabel im Rechner: Was ein Programm an den Port schickt, kommt am gleichnamigen Eingang an."));
            addHolder.addAndMakeVisible (nameEdit); addHolder.addAndMakeVisible (addBtn);
            addHolder.setSize (330, 28);
            addHolder.onResize = [this] { auto r = addHolder.getLocalBounds(); addBtn.setBounds (r.removeFromRight (100)); r.removeFromRight (8); nameEdit.setBounds (r); };
            nameEdit.setText (portName, false); nameEdit.setJustification (juce::Justification::centredLeft);
            addBtn.setButtonText (de ("Anlegen"));
            addBtn.onClick = [this] { addPort(); };
            nameEdit.onReturnKey = [this] { addPort(); };
            addRow = mp.add (de ("Neuer Port"), {}, &addHolder, 330);
            mp.addCustom (&portList, 150);
            portList.page = this;
           #if JUCE_WINDOWS
            midiToolsBtn.setButtonText (de ("Bei Microsoft laden"));
            midiToolsBtn.onClick = [] { juce::URL ("https://aka.ms/midi").launchInDefaultBrowser(); };
            toolsRow = mp.add (de ("Windows MIDI Services"), de ("Geht ab Windows 11 Version 25H2. Dafür fehlen noch Microsofts MIDI-Werkzeuge (zurzeit eine Vorschau)."), &midiToolsBtn, 170);
           #endif
            auto& cr = form.section ("Credits");
            siteBtn.setButtonText (de ("Zu AKSSIR"));
            siteBtn.onClick = [] { juce::URL (akssirLink).launchInDefaultBrowser(); };
            cr.add ("NovaStage", de ("Idee, Skripte und Programm von AKSSIR. Mit Erlaubnis im FL Tool."), &siteBtn, 150);
            form.addFooter (&status, 40); floatMessages (status);
            Ui::caption (status, 12.0f);
            ports.onChange = [this] { settings.midiPorts = ports.toString(); settings.save(); refresh(); };
            ports.onTick = [this] { if (isShowing()) portList.repaint(); };
            refresh();
           #if OTFL_NOVASTAGE
            startTimer (1000);
           #endif
        }
        ~SetupPage() override { stopTimer(); ports.onChange = nullptr; ports.onTick = nullptr; }

        void refresh()
        {
           #if OTFL_NOVASTAGE
            runtime->refresh();
           #endif
           #if JUCE_WINDOWS
            toolsRow->setVisible (! ports.system().available());
           #endif
            addBtn.setEnabled (ports.system().available() && ! ports.busy());
            addRow->setDescription (ports.system().forwards() ? de ("Ohne Controller braucht die Runtime den Port „Nova Stage Runtime“.") : de ("Der Port bleibt auch bestehen, wenn das FL Tool zu ist."));
            portList.rebuild();
            updateStatus();
            relayout();
        }
        void addPort()
        {
            const auto name = MidiPorts::Manager::cleanName (nameEdit.getText());
            if (name.equalsIgnoreCase (portName)) settings.novaPort = true;
            if (ports.system().slow()) say (de ("Port wird angelegt …"));
            ports.addAsync (name, [safe = juce::Component::SafePointer<SetupPage> (this)] (bool ok, const juce::String& err)
            {
                if (safe != nullptr) safe->say (ok ? de ("Port angelegt. In FL unter Options → MIDI Settings einschalten (vorher ggf. „Rescan“).") : err);
            });
        }
        void removePort (const juce::String& name)
        {
            juce::String e;
            if (name.equalsIgnoreCase (portName)) settings.novaPort = false;                // nicht von selbst wieder anlegen
            if (! ports.remove (name, e) && e.isNotEmpty()) say (e);
        }
        // Drei Zeilen: Port, Skript, Verbindung. Jede sagt auch, was zu tun ist
        void updateStatus()
        {
           #if OTFL_NOVASTAGE
            auto& sys = ports.system(); const juce::String name (portName); auto* p = ports.find (name); const int copies = sys.copies (name);
            const bool there = (p != nullptr && p->active()) || sys.visible (name);
            status3.set (0, de ("MIDI-Port"), ports.busy() ? StatusList::wait : copies > 1 ? StatusList::warn : there ? StatusList::ok : StatusList::warn,
                ports.busy() ? de ("Wird gerade angelegt …")
                : copies > 1 ? de ("Den Port gibt es doppelt. Bitte das andere Programm mit diesem Port schließen (z. B. loopMIDI).")
                : p != nullptr && p->external() ? sys.slow() ? de ("War schon da und wird mitbenutzt.") : de ("Kommt von einem anderen Programm. Schließt du es, springt das FL Tool ein.")
                : there ? de ("„Nova Stage Runtime“ ist bereit.")
                : ! sys.available() ? de ("Dieses Windows kann keinen Port anlegen. Mit angeschlossenem Controller geht es trotzdem.")
                : de ("Fehlt. Unten auf „Anlegen“ drücken."));
            status3.set (1, de ("Skript"), runtime->state == State::current ? StatusList::ok : StatusList::warn,
                runtime->state == State::current ? de ("Aktuelle Fassung ist installiert.") : runtime->state == State::outdated ? de ("Es gibt eine neue Fassung. Unten auf „Ersetzen …“ drücken.") : de ("Noch nicht installiert. Unten auf „Installieren“ drücken."));
            using L = Nova::RuntimeWatch::Link; const auto l = watch.link;
            status3.set (2, de ("Verbindung zu FL"), l == L::live ? StatusList::ok : l == L::flClosed ? StatusList::wait : StatusList::warn,
                l == L::live ? de ("Die Runtime läuft und meldet sich.")
                : l == L::oldScript ? de ("FL nutzt noch das alte Skript. Skript ersetzen und FL neu starten.")
                : l == L::otherScript ? de ("In FL läuft ein anderes NovaStage-Skript. Bitte als „Controller type“ nur „Nova Stage Runtime“ wählen.")
                : l == L::flClosed ? de ("FL Studio ist zu.")
                : de ("Keine Daten. In FL: Options → MIDI Settings, Eingang „Nova Stage Runtime“ mit „Enable“ einschalten, Controller type „Nova Stage Runtime“."));
           #endif
        }
       #if OTFL_NOVASTAGE
        struct StatusList : juce::Component
        {
            enum Kind { ok, wait, warn };
            static constexpr int rowHeight = 44;
            struct Line { juce::String title, text; Kind kind = wait; };
            std::array<Line, 3> lines;
            void set (int i, const juce::String& title, Kind k, const juce::String& text)
            {
                auto& l = lines[(size_t) i];
                if (l.title == title && l.text == text && l.kind == k) return;
                l = { title, text, k }; repaint();
            }
            void paint (juce::Graphics& g) override
            {
                for (int i = 0; i < 3; ++i)
                {
                    auto& l = lines[(size_t) i]; auto r = juce::Rectangle<int> (0, i * getHeight() / 3, getWidth(), getHeight() / 3);
                    g.setColour (l.kind == ok ? Theme::ok : l.kind == warn ? Theme::warn : Theme::dim);
                    g.fillEllipse (juce::Rectangle<float> (1.0f, (float) r.getCentreY() - 5.0f, 10.0f, 10.0f));
                    g.setColour (Theme::chrome); g.setFont (juce::FontOptions (14.0f, juce::Font::bold)); g.drawText (l.title, r.withTrimmedLeft (24).withWidth (130), juce::Justification::centredLeft, true);
                    g.setColour (Theme::dim); g.setFont (juce::FontOptions (12.5f)); g.drawFittedText (l.text, r.withTrimmedLeft (160), juce::Justification::centredLeft, 2, 0.95f);
                }
            }
        };
        StatusList& statusForTests() { return status3; }
        Nova::RuntimeWatch watch;
        std::function<bool()> flRunning = [] { return Platform::findFL().running; };
        void tickStatus()
        {
            watch.tick ((double) juce::Time::currentTimeMillis(), flRunning());
            if (++ticks % 3 == 0) runtime->refresh();
            updateStatus();
        }
       #endif
        void say (const juce::String& t) { status.setText (t, juce::dontSendNotification); }
        juce::String statusText() const { return status.getText(); }

    private:
        struct Holder : juce::Component { std::function<void()> onResize; void resized() override { if (onResize) onResize(); } };

        // Liste wie in einem Kabel-Programm: Name, Datenmenge, Datenrate, stumm, loeschen
        struct PortList : juce::Component
        {
            SetupPage* page = nullptr;
            juce::OwnedArray<juce::TextButton> mute, del;
            void rebuild()
            {
                mute.clear(); del.clear();
                for (auto* p : page->ports.list())
                {
                    auto name = p->name;
                    auto* m = mute.add (new juce::TextButton (p->muted ? de ("Einschalten") : de ("Stumm")));
                    m->onClick = [this, name] { juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<SetupPage> (page), name] { if (safe != nullptr) if (auto* q = safe->ports.find (name)) safe->ports.setMuted (name, ! q->muted); }); };
                    m->setVisible (page->ports.system().forwards());
                    auto* d = del.add (new juce::TextButton (de ("Löschen")));
                    d->onClick = [this, name] { juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<SetupPage> (page), name] { if (safe != nullptr) safe->removePort (name); }); };
                    addChildComponent (m); m->setVisible (page->ports.system().forwards()); addAndMakeVisible (d);
                }
                resized(); repaint();
            }
            void resized() override
            {
                for (int i = 0; i < del.size(); ++i) { auto r = row (i); del[i]->setBounds (r.removeFromRight (86).reduced (0, 4)); r.removeFromRight (8); mute[i]->setBounds (r.removeFromRight (96).reduced (0, 4)); }
            }
            juce::Rectangle<int> row (int i) const { return { 0, 20 + i * 34, getWidth(), 34 }; }
            static juce::String size (juce::int64 b) { return b < 10000 ? juce::String (b) + " B" : juce::String (b / 1024) + " KB"; }
            void paint (juce::Graphics& g) override
            {
                auto& l = page->ports.list();
                const bool fw = page->ports.system().forwards();
                g.setFont (juce::FontOptions (11.5f)); g.setColour (Theme::dim);
                if (l.isEmpty()) { g.drawText (de ("Noch kein Port angelegt."), getLocalBounds().removeFromTop (24), juce::Justification::centredLeft); return; }
                g.drawText (de ("Port"), 0, 0, 200, 16, juce::Justification::centredLeft);
                if (fw) { g.drawText (de ("Daten gesamt"), 250, 0, 90, 16, juce::Justification::centredLeft); g.drawText (de ("Daten/s"), 350, 0, 70, 16, juce::Justification::centredLeft); }
                for (int i = 0; i < l.size(); ++i)
                {
                    auto r = row (i); auto* p = l[i];
                    g.setColour (! p->active() ? Theme::red : p->muted ? juce::Colour (0xffff9f0a) : juce::Colour (0xff30d158));
                    g.fillEllipse (1.0f, (float) r.getCentreY() - 3.5f, 7.0f, 7.0f);
                    g.setColour (Theme::chrome); g.setFont (juce::FontOptions (13.5f));
                    g.drawText (p->name, 18, r.getY(), 226, r.getHeight(), juce::Justification::centredLeft, true);
                    g.setColour (Theme::dim); g.setFont (juce::FontOptions (12.0f));
                    if (! p->active()) g.drawText (p->error, 250, r.getY(), 200, r.getHeight(), juce::Justification::centredLeft, true);
                    else if (p->external()) g.drawText (de ("von einem anderen Programm"), 250, r.getY(), 200, r.getHeight(), juce::Justification::centredLeft, true);
                    else if (p->feedback) g.drawText (de ("Schleife erkannt, stumm"), 250, r.getY(), 180, r.getHeight(), juce::Justification::centredLeft, true);
                    else if (fw) { g.drawText (size (p->bytes), 250, r.getY(), 90, r.getHeight(), juce::Justification::centredLeft); g.drawText (size (p->bytesPerSecond), 350, r.getY(), 70, r.getHeight(), juce::Justification::centredLeft); }
                }
            }
        };

        void timerCallback() override
        {
           #if OTFL_NOVASTAGE
            if (isShowing()) tickStatus();
           #endif
        }

        AppSettings& settings;
        MidiPorts::Manager& ports;
       #if OTFL_NOVASTAGE
        std::unique_ptr<ScriptRow> runtime;
        StatusList status3; int ticks = 0;
       #endif
        Holder addHolder;
        juce::TextEditor nameEdit;
        juce::TextButton addBtn, midiToolsBtn, siteBtn;
        Ui::Row *addRow = nullptr, *toolsRow = nullptr;
        PortList portList;
        Ui::StatusLabel status;
    };

    // Bezahlter Bereich mit eigener Lizenz (NS-...): gilt fuer NovaStage und APC Mini MK2, nicht fuer den Kick Builder
    static const char* const product = License::novaStage;

    // Ohne Lizenz: Freischalt-Seite
    class LockPage : public Ui::Page
    {
    public:
        LockPage (License::Manager& m, const juce::String& name, const juce::String& text) : Ui::Page (name, text), manager (m)
        {
            auto& c = form.section (de ("Freischalten"), de ("Eigene Lizenz: Ein Schlüssel schaltet NovaStage und APC Mini MK2 frei."));
            c.addCustom (&benefits, 142);
            keyRow = c.add (de ("Lizenzschlüssel"), de ("Du hast schon einen Schlüssel? Hier eingeben."), &activateBtn, 170);
            c.add (de ("Lizenz kaufen"), de ("Im BWK-Discord bei OSTLERTEKKER."), &buyBtn, 170);
            loginRow = c.add (de ("Schon eine NovaStage-Lizenz?"), de ("Mit deinem Konto anmelden, dann ist alles sofort frei."), &loginBtn, 170);
            activateBtn.setButtonText (de ("Lizenz aktivieren")); activateBtn.getProperties().set ("hot", true);
            activateBtn.onClick = [this] { KickUi::activate (this, manager, product); };
            buyBtn.setButtonText (de ("Zum BWK-Discord"));
            buyBtn.onClick = [] { juce::URL ("https://discord.gg/CfkVCVs7S5").launchInDefaultBrowser(); };
            loginBtn.onClick = [this] { if (manager.loggedIn()) manager.refresh(); else KickUi::open (this, manager, KickUi::Dialog::Mode::login); };
            refresh();
        }
        void refresh()
        {
            const bool in = manager.loggedIn();
            loginRow->titleLabel.setText (in ? Lang::tr (de ("Angemeldet als ")) + manager.username() : Lang::tr (de ("Schon eine NovaStage-Lizenz?")), juce::dontSendNotification);
            loginRow->setDescription (manager.busy ? de ("Wird geprüft …")
                : in ? (manager.lastProblem == "offline" ? de ("Server gerade nicht erreichbar. Bitte Internet prüfen und erneut prüfen.")
                        : manager.proof().reason == "expired" ? de ("Der Offline-Nachweis ist abgelaufen – bitte einmal online prüfen.")
                        : manager.proof().reason == "clock" ? de ("Datum oder Uhrzeit deines Rechners stimmen nicht. Bitte richtig einstellen und dann erneut prüfen.")
                        : manager.unlocked (License::kickBuilder) ? de ("Dein Konto hat den Kick Builder. NovaStage und APC Mini MK2 brauchen eine eigene Lizenz.")
                        : de ("Für dieses Konto ist noch keine Lizenz aktiv."))
                     : (manager.lastProblem == "device_replaced" || manager.lastProblem == "device_mismatch") ? License::message (manager.lastProblem)
                     : de ("Mit deinem Konto anmelden, dann ist alles sofort frei."));
            loginBtn.setButtonText (in ? de ("Erneut prüfen") : de ("Anmelden"));
            loginBtn.setEnabled (! manager.busy);
            keyRow->setVisible (License::configured());
            relayout();
        }
    private:
        License::Manager& manager;
        KickUi::Benefits benefits;
        juce::TextButton activateBtn, buyBtn, loginBtn;
        Ui::Row *keyRow = nullptr, *loginRow = nullptr;
    };

    // Eigener Punkt im Menue: APC Mini MK2 (Skript + Bildschirmschoner). Wird vom Host gefuellt, sobald die Lizenz da ist
    class ApcPage : public juce::Component
    {
    public:
        explicit ApcPage (License::Manager& m) : lock (m, "APC Mini MK2", de ("Skript für FL Studio und Bildschirmschoner auf den Pads.")) { addAndMakeVisible (lock); }
        void resized() override
        {
            lock.setBounds (getLocalBounds());
           #if OTFL_NOVASTAGE
            if (view != nullptr) view->setBounds (getLocalBounds());
           #endif
        }
        LockPage lock;
       #if OTFL_NOVASTAGE
        void open (Nova::ApcSaver& saver, AppSettings& settings)
        {
            view = std::make_unique<Nova::ApcView> (saver, [this, &settings] (Ui::Form& form)
            {
                auto& c = form.section (de ("Skript für FL Studio"), de ("Danach in FL unter MIDI Settings beim APC auswählen."));
                script = std::make_unique<ScriptRow> (c, linkPadsScript, settings, [this] (const juce::String& t) { status.setText (t, juce::dontSendNotification); });
                Ui::caption (status, 12.0f); form.addFooter (&status, 40);
            });
            addAndMakeVisible (*view); lock.setVisible (false); resized();
        }
        void close() { view.reset(); script.reset(); lock.setVisible (true); lock.refresh(); }
        void refresh() { if (script != nullptr) script->refresh(); else lock.refresh(); }
        juce::Label status; std::unique_ptr<ScriptRow> script; std::unique_ptr<Nova::ApcView> view;
       #else
        void refresh() { lock.refresh(); }
       #endif
    };

    // Die ganze Seite. Ohne Lizenz: Freischalt-Seite. Mit Lizenz und privatem Teil: NovaStage direkt hier drin (wie der Kick Builder),
    // sonst nur die Einrichtung. Vor dem Freischalten wird nichts von NovaStage gestartet, auch keine MIDI-Ports.
    class Host : public juce::Component, private juce::ChangeListener
    {
    public:
        Host (AppSettings& s, MidiPorts::Manager& m, License::Manager& l) : licenses (l), apcPage (l), lock (l, "NovaStage", de ("Live spielen mit einem Pattern: Melos, Restzeit und Playlist immer im Blick.")), setup (s, m), settings (s), ports (m)
        {
            addAndMakeVisible (lock);
            licenses.addChangeListener (this);
            update();
        }
        ~Host() override
        {
            licenses.removeChangeListener (this);
           #if OTFL_NOVASTAGE
            apcPage.close();                                                // vor dem Schoner, den sie anzeigt
           #endif
        }

        void refresh() { update(); setup.refresh(); apcPage.refresh(); }
        void resized() override
        {
            lock.setBounds (getLocalBounds());
           #if OTFL_NOVASTAGE
            if (suite != nullptr) suite->setBounds (getLocalBounds());
           #else
            setup.setBounds (getLocalBounds());
           #endif
        }
        bool unlocked() const { return open; }
        void releaseMidi()                                                  // FL startet gleich: APC freigeben
        {
           #if OTFL_NOVASTAGE
            if (saver != nullptr) saver->holdOff();
           #endif
        }
        void goHome()
        {
           #if OTFL_NOVASTAGE
            if (suite != nullptr) suite->show (Nova::Suite::home);
           #endif
        }
       #if OTFL_NOVASTAGE
        Nova::Suite* suiteForTests() { return suite.get(); }
        Nova::ApcSaver& saverForTests() { return *saver; }
       #endif
        bool fullPage() const { return open && OTFL_NOVASTAGE != 0; }       // linkes Menue weg wie beim Kick Builder
        std::function<void()> onWantVisible, onLayoutChanged;

    private:
        void changeListenerCallback (juce::ChangeBroadcaster*) override { update(); }
        void update()
        {
            const bool on = licenses.unlocked (product), changed = on != open;
            open = on;
            if (on && ! restored) { restored = true; ports.restore (settings.midiPorts); if (settings.novaPort) ports.ensure (portName); }
           #if OTFL_NOVASTAGE
            if (on && suite == nullptr)
            {
                suite = std::make_unique<Nova::Suite> (setup);
                suite->onWantVisible = [this] { if (onWantVisible) onWantVisible(); };
                addAndMakeVisible (*suite);
                saver = std::make_unique<Nova::ApcSaver>(); apcPage.open (*saver, settings);
            }
            if (! on && suite != nullptr) { suite.reset(); apcPage.close(); saver.reset(); }
           #else
            if (on) addAndMakeVisible (setup); else removeChildComponent (&setup);
           #endif
            lock.setVisible (! on);
            if (! on) { lock.refresh(); apcPage.lock.refresh(); }
            if (! changed) return;
            resized();
            if (onLayoutChanged) onLayoutChanged();
        }

        License::Manager& licenses;
        bool open = false, restored = false;
    public:
        ApcPage apcPage;                                                    // eigener Menuepunkt, haengt nicht in dieser Seite
        LockPage lock;
        SetupPage setup;
    private:
        AppSettings& settings;
        MidiPorts::Manager& ports;
       #if OTFL_NOVASTAGE
        std::unique_ptr<Nova::Suite> suite;
        std::unique_ptr<Nova::ApcSaver> saver;
       #endif
    };
}
