#pragma once
#include <JuceHeader.h>
#include "ElectribeFile.h"
#include "KorgCore.h"
#include "NanoWidgets.h"
#include "Theme.h"
#include "Text.h"

// Electribe Manager: Bereich im KORG Custom Lab. Projektkacheln -> Projekt oeffnen -> Patterns, Samples, Songs bearbeiten -> speichern, exportieren.
// Nutzt die Projektverwaltung des Labs (Korg::Project). Die Geraetedatei liegt im Projektordner unter "electribe/".
namespace TribeUi
{
    using Tribe::u8;

    // ---------------------------------------------------------------- Ablage im Projektordner
    struct Store
    {
        struct Info { bool valid = false, esx = true; int patterns = 0, samples = 0; juce::int64 used = 0, total = 1; };
        static juce::File dir (const Korg::Project& p) { return p.folder.getChildFile ("electribe"); }
        static juce::File esxFile (const Korg::Project& p) { return dir (p).getChildFile ("project.esx"); }
        static juce::File bankFile (const Korg::Project& p) { return dir (p).getChildFile ("e2sSample.all"); }
        static juce::File patternFile (const Korg::Project& p) { auto f = dir (p).findChildFiles (juce::File::findFiles, false, "patterns.*"); return f.isEmpty() ? juce::File() : f.getFirst(); }
        static bool hasData (const Korg::Project& p) { return esxFile (p).existsAsFile() || bankFile (p).existsAsFile() || patternFile (p).existsAsFile(); }
        static bool isElectribe (const Korg::Project& p) { return p.device.startsWith ("esx1") || p.device.startsWith ("electribe2"); }

        static bool writeBinary (const juce::File& f, const juce::MemoryBlock& m)
        {
            f.getParentDirectory().createDirectory(); juce::TemporaryFile t (f);
            if (! t.getFile().replaceWithData (m.getData(), m.getSize())) return false;
            juce::MemoryBlock back; if (! t.getFile().loadFileAsData (back) || back != m) return false;       // erst zuruecklesen, dann ersetzen
            return t.overwriteTargetFileWithTemporary();
        }
        static std::unique_ptr<Tribe::Document> open (const Korg::Project& p, juce::String& error)
        {
            juce::MemoryBlock m;
            if (esxFile (p).existsAsFile()) { if (! esxFile (p).loadFileAsData (m)) { error = de ("Die Projektdatei kann nicht gelesen werden."); return {}; } return Tribe::Esx::read (m, error); }
            auto e = std::make_unique<Tribe::E2>(); bool any = false;
            for (auto& f : { patternFile (p), bankFile (p) }) if (f.existsAsFile()) { m.reset(); if (! f.loadFileAsData (m)) { error = de ("Die Projektdatei kann nicht gelesen werden."); return {}; } error = e->load (m); if (error.isNotEmpty()) return {}; any = true; }
            if (! any) { error = de ("In diesem Projekt liegt noch keine Gerätedatei."); return {}; }
            return e;
        }
        // Vor jedem Speichern die bisherigen Dateien zur Seite legen (die letzten fuenf Staende)
        static juce::File versions (const Korg::Project& p) { return Korg::dir ("ElectribeVersions").getChildFile (p.folder.getFileName()); }
        static bool keepVersion (const Korg::Project& p)
        {
            if (! hasData (p)) return true;
            const auto name = juce::Time::getCurrentTime().formatted ("%Y-%m-%d_%H-%M-%S"); auto v = versions (p).getChildFile (name);
            auto same = versions (p).findChildFiles (juce::File::findDirectories, false, name + "*"); same.sort();      // zweimal in derselben Sekunde: hinten anhaengen, nie einen frei gewordenen Namen nehmen
            if (! same.isEmpty()) v = versions (p).getChildFile (name + "_" + juce::String (juce::jmax (1, same.getLast().getFileName().substring (name.length() + 1).getIntValue()) + 1).paddedLeft ('0', 3));
            if (! v.createDirectory()) return false;
            for (auto& f : dir (p).findChildFiles (juce::File::findFiles, false)) if (! f.copyFileTo (v.getChildFile (f.getFileName()))) { v.deleteRecursively(); return false; }
            auto all = versions (p).findChildFiles (juce::File::findDirectories, false); all.sort(); while (all.size() > 5) { all.getFirst().deleteRecursively(); all.remove (0); }
            return true;
        }
        // Aelteren Stand zurueckholen. Zuerst in Sicherheit bringen: keepVersion raeumt den aeltesten weg, und das kann genau dieser sein
        static bool restoreVersion (const Korg::Project& p, const juce::File& version)
        {
            const auto safe = juce::File::createTempFile ("stand"); auto done = [&] (bool ok) { safe.deleteRecursively(); return ok; };
            if (! version.isDirectory() || ! version.copyDirectoryTo (safe) || ! keepVersion (p)) return done (false);
            const auto files = safe.findChildFiles (juce::File::findFiles, false); if (files.isEmpty()) return done (false);
            for (auto& f : files) { juce::MemoryBlock m; if (! f.loadFileAsData (m) || ! writeBinary (dir (p).getChildFile (f.getFileName()), m)) return done (false); }
            for (auto& f : dir (p).findChildFiles (juce::File::findFiles, false)) if (! safe.getChildFile (f.getFileName()).existsAsFile()) f.deleteFile();       // gab es damals noch nicht, liegt im gerade gesicherten Stand
            return done (true);
        }
        static juce::String save (Korg::Project& p, Tribe::Document& d)
        {
            keepVersion (p); bool ok = true;
            if (auto* e = dynamic_cast<Tribe::Esx*> (&d)) ok = writeBinary (esxFile (p), e->write());
            else if (auto* t = dynamic_cast<Tribe::E2*> (&d))
            {
                auto pf = patternFile (p); if (pf == juce::File()) pf = dir (p).getChildFile (t->isSampler() ? "patterns.e2sallpat" : "patterns.e2allpat");
                if (t->hasPatterns()) ok = writeBinary (pf, t->writePatterns());
                if (t->hasSamples()) ok = writeBinary (bankFile (p), t->writeSamples()) && ok;
            }
            if (! ok) return de ("Speichern fehlgeschlagen. Ist die Festplatte voll oder der Ordner gesperrt?");
            writeInfo (p, d); Korg::saveProject (p); d.markSaved(); Korg::log ("Electribe-Projekt gespeichert: " + p.name); return {};
        }
        static void writeInfo (const Korg::Project& p, Tribe::Document& d)
        {
            int samples = 0; for (int i = 0; d.hasSamples() && i < d.numSampleSlots(); ++i) samples += d.sampleInfo (i).used;
            auto o = std::make_unique<juce::DynamicObject>(); o->setProperty ("esx", d.isEsx()); o->setProperty ("patterns", d.numPatterns()); o->setProperty ("samples", samples); o->setProperty ("used", (juce::int64) d.memoryUsed()); o->setProperty ("total", (juce::int64) d.memoryTotal());
            Korg::writeAtomic (dir (p).getChildFile ("info.json"), juce::JSON::toString (juce::var (o.release())));
        }
        static Info info (const Korg::Project& p)
        {
            Info i; auto v = juce::JSON::parse (dir (p).getChildFile ("info.json").loadFileAsString()); i.esx = p.device.startsWith ("esx"); if (! v.isObject()) return i;
            i.valid = true; i.patterns = v["patterns"]; i.samples = v["samples"]; i.used = (juce::int64) v["used"]; i.total = juce::jmax ((juce::int64) 1, (juce::int64) v["total"]); return i;
        }
        // Neue Datei -> neues Lab-Projekt
        static juce::String import (const juce::File& f, Korg::Project& out)
        {
            juce::MemoryBlock m; if (! f.loadFileAsData (m)) return de ("Datei kann nicht gelesen werden: ") + f.getFileName();
            const auto* d = (const juce::uint8*) m.getData(); std::unique_ptr<Tribe::Document> doc; juce::String err;
            if (Tribe::Esx::looksRight (d, m.getSize())) doc = Tribe::Esx::read (m, err); else { auto e = std::make_unique<Tribe::E2>(); err = e->load (m); if (err.isEmpty()) doc = std::move (e); }
            if (doc == nullptr) return f.getFileName() + ": " + (err.isEmpty() ? de ("Unbekanntes Format.") : err);
            auto p = Korg::createProject (f.getFileNameWithoutExtension(), doc->deviceId()); if (! p.valid()) return de ("Projekt konnte nicht angelegt werden.");
            auto target = doc->isEsx() ? esxFile (p) : doc->numPatterns() > 0 ? dir (p).getChildFile ("patterns" + (f.getFileExtension().isNotEmpty() ? f.getFileExtension().toLowerCase() : juce::String (".e2pat"))) : bankFile (p);
            if (! writeBinary (target, m)) { Korg::deleteProject (p); return de ("Speichern fehlgeschlagen. Ist die Festplatte voll oder der Ordner gesperrt?"); }
            writeInfo (p, *doc); Korg::log ("Electribe-Datei importiert: " + f.getFileName()); out = p; return {};
        }
    };

    // ---------------------------------------------------------------- Vorhoeren (oeffnet das Audiogeraet nur solange noetig)
    class Player : private juce::AudioIODeviceCallback, private juce::Timer
    {
    public:
        ~Player() override { stop(); }
        std::function<void()> onStop;
        juce::String play (const juce::AudioBuffer<float>& b, double hz)
        {
            stop(); if (b.getNumSamples() == 0) return {};
            if (auto e = device.initialise (0, 2, nullptr, true); e.isNotEmpty()) return e;
            if (device.getCurrentAudioDevice() == nullptr) return de ("Kein Audio-Ausgang gefunden.");
            data = b; rate = hz; pos = 0; done = false; device.addAudioCallback (this); running = true; startTimerHz (20); return {};
        }
        void stop() { stopTimer(); if (! running) return; running = false; device.removeAudioCallback (this); device.closeAudioDevice(); if (onStop) onStop(); }
        bool isPlaying() const { return running; }
        float progress() const { return data.getNumSamples() > 0 ? (float) (pos.load() / data.getNumSamples()) : 0.0f; }
    private:
        void timerCallback() override { if (done) stop(); }
        void audioDeviceAboutToStart (juce::AudioIODevice* d) override { out = d->getCurrentSampleRate(); }
        void audioDeviceStopped() override {}
        void audioDeviceIOCallbackWithContext (const float* const*, int, float* const* o, int ch, int n, const juce::AudioIODeviceCallbackContext&) override
        {
            double x = pos.load(); const double inc = rate / out; const int len = data.getNumSamples();
            for (int i = 0; i < n; ++i, x += inc)
            {
                const int a = (int) x; const float f = (float) (x - a);
                for (int c = 0; c < ch; ++c) if (o[c]) { const auto* r = data.getReadPointer (juce::jmin (c, data.getNumChannels() - 1)); o[c][i] = a + 1 < len ? (r[a] + (r[a + 1] - r[a]) * f) * 0.8f : 0.0f; }
            }
            pos = x; if (x >= len) done = true;
        }
        juce::AudioDeviceManager device; juce::AudioBuffer<float> data; double rate = 44100, out = 44100; std::atomic<double> pos { 0 }; std::atomic<bool> done { false }; bool running = false;
    };

    // ---------------------------------------------------------------- Werte als kleine Felder: ziehen, anklicken, Doppelklick = eintippen
    class FieldGrid : public juce::Component
    {
    public:
        struct Item { juce::String label; const Tribe::Field* field = nullptr; std::function<int()> get; std::function<void (int)> set; std::function<juce::String (int)> text; };
        std::function<void()> beforeEdit, afterEdit;           // beforeEdit: einmal je Aenderung (Rueckgaengig)
        int cellW = 104, cellH = 40;
        void setItems (std::vector<Item> v) { items = std::move (v); editor.reset(); repaint(); }
        size_t count() const { return items.size(); }
        Item* item (const juce::String& label) { for (auto& i : items) if (i.label == label) return &i; return nullptr; }
        void change (Item& i, int v) { if (i.get() == v) return; if (beforeEdit) beforeEdit(); i.set (v); if (afterEdit) afterEdit(); repaint(); }
        int columns() const { return juce::jmax (1, (getWidth() + 6) / (cellW + 6)); }
        int idealHeight (int w) const { const int c = juce::jmax (1, (w + 6) / (cellW + 6)); return (((int) items.size() + c - 1) / c) * (cellH + 6); }
        juce::Rectangle<int> cell (int i) const { const int c = columns(), w = (getWidth() + 6) / c - 6; return { (i % c) * (w + 6), (i / c) * (cellH + 6), w, cellH }; }
        void paint (juce::Graphics& g) override
        {
            for (int i = 0; i < (int) items.size(); ++i)
            {
                auto r = cell (i).toFloat(); auto& it = items[(size_t) i]; const auto& f = *it.field; const int v = it.get();
                g.setColour (juce::Colours::white.withAlpha (i == hover ? 0.10f : 0.055f)); g.fillRoundedRectangle (r, 6.0f);
                auto in = r.reduced (8, 4); g.setColour (Theme::dim); g.setFont (juce::FontOptions (10.5f)); g.drawText (it.label, in.removeFromTop (13), juce::Justification::centredLeft, true);
                const bool on = f.kind == Tribe::Field::flag && v != 0;
                g.setColour (on ? Theme::ok : Theme::chrome); g.setFont (juce::FontOptions (13.0f, juce::Font::bold)); g.drawText (it.text ? it.text (v) : f.text (v), in.removeFromTop (16), juce::Justification::centredLeft, true);
                if (f.kind != Tribe::Field::flag && f.kind != Tribe::Field::choice && f.hi > f.lo)
                {
                    auto b = r.reduced (8, 0).removeFromBottom (4).withHeight (2.5f); g.setColour (juce::Colours::white.withAlpha (0.10f)); g.fillRoundedRectangle (b, 1.2f); const float x = (float) (v - f.lo) / (float) (f.hi - f.lo);
                    g.setColour (Theme::red); if (f.kind == Tribe::Field::centred || f.kind == Tribe::Field::signedByte) { const float m = b.getCentreX(), e = b.getX() + b.getWidth() * x; g.fillRect (juce::jmin (m, e), b.getY(), juce::jmax (1.5f, std::abs (e - m)), b.getHeight()); } else g.fillRoundedRectangle (b.withWidth (juce::jmax (1.0f, b.getWidth() * x)), 1.2f);
                }
                else if (f.kind == Tribe::Field::choice) { juce::Path p; const float x = r.getRight() - 13, y = r.getCentreY() + 6; p.startNewSubPath (x - 3, y - 1.5f); p.lineTo (x, y + 1.5f); p.lineTo (x + 3, y - 1.5f); g.setColour (Theme::dim); g.strokePath (p, juce::PathStrokeType (1.3f)); }
            }
        }
        int at (juce::Point<int> p) const { for (int i = 0; i < (int) items.size(); ++i) if (cell (i).contains (p)) return i; return -1; }
        void mouseMove (const juce::MouseEvent& e) override { const int h = at (e.getPosition()); if (h != hover) { hover = h; setMouseCursor (h < 0 ? juce::MouseCursor::NormalCursor : items[(size_t) h].field->kind == Tribe::Field::flag || items[(size_t) h].field->kind == Tribe::Field::choice ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::LeftRightResizeCursor); repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            editor.reset(); active = at (e.getPosition()); started = false; if (active < 0) return; auto& it = items[(size_t) active]; from = it.get();
            if (it.field->kind == Tribe::Field::flag) { change (it, from ? 0 : 1); active = -1; }
            else if (it.field->kind == Tribe::Field::choice)
            {
                juce::PopupMenu m; const auto& f = *it.field; for (int k = 0; k < (int) f.names.size(); ++k) { const int v = f.values.empty() ? k : f.values[(size_t) k]; if (v == 255) continue; m.addItem (k + 1, f.text (v), true, v == from); }
                const int which = active; active = -1; m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (cell (which))), [safe = SafePointer<FieldGrid> (this), which, n = items.size()] (int id) { if (safe == nullptr || id <= 0 || safe->items.size() != n) return; auto& i = safe->items[(size_t) which]; safe->change (i, i.field->values.empty() ? id - 1 : i.field->values[(size_t) id - 1]); });
            }
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (active < 0) return; auto& it = items[(size_t) active]; const auto& f = *it.field; const float d = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()); const int range = f.hi - f.lo;
            const float per = e.mods.isShiftDown() ? 0.15f : juce::jmax (0.06f, juce::jmin (1.0f, (float) range / 160.0f)); const int v = juce::jlimit (f.lo, f.hi, from + (int) (d * per)); if (v == it.get()) return;
            if (! started) { started = true; if (beforeEdit) beforeEdit(); } it.set (v); if (afterEdit) afterEdit(); repaint();
        }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            const int i = at (e.getPosition()); if (i < 0) return; auto& it = items[(size_t) i]; const auto& f = *it.field; if (f.kind == Tribe::Field::flag || f.kind == Tribe::Field::choice || it.text) return;
            const int shift = f.kind == Tribe::Field::centred ? -64 : f.kind == Tribe::Field::signedByte || f.kind == Tribe::Field::inverted ? 0 : f.add;
            editor = std::make_unique<juce::TextEditor>(); addAndMakeVisible (*editor); editor->setBounds (cell (i).reduced (4, 6)); editor->setInputRestrictions (5, "-0123456789"); editor->setText (juce::String (it.get() + shift), false); editor->selectAll(); editor->grabKeyboardFocus();
            SafePointer<FieldGrid> self (this); auto close = [self] { juce::MessageManager::callAsync ([self] { if (auto* grid = self.getComponent()) grid->editor.reset(); }); };
            editor->onReturnKey = [this, i, shift, close] { if (i < (int) items.size()) { auto& t = items[(size_t) i]; change (t, juce::jlimit (t.field->lo, t.field->hi, editor->getText().getIntValue() - shift)); } close(); }; editor->onEscapeKey = close; editor->onFocusLost = close;
        }
    private:
        std::vector<Item> items; std::unique_ptr<juce::TextEditor> editor; int hover = -1, active = -1, from = 0; bool started = false;
    };

    // ---------------------------------------------------------------- Liste mit Nummer, Name, Zusatz
    class RowList : public juce::Component, private juce::ListBoxModel
    {
    public:
        struct Row { int id = 0; juce::String number, name, extra; bool strong = true; };
        RowList() { box.setModel (this); box.setRowHeight (24); box.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack); addAndMakeVisible (box); }
        std::function<void (int)> onSelect, onMenu;
        void setRows (std::vector<Row> r, int selectId) { rows = std::move (r); quiet = true; box.updateContent(); int at = -1; for (int i = 0; i < (int) rows.size(); ++i) if (rows[(size_t) i].id == selectId) at = i; if (at >= 0) box.selectRow (at); else box.deselectAllRows(); quiet = false; box.repaint(); }
        const std::vector<Row>& getRows() const { return rows; }
        void paint (juce::Graphics& g) override { Glass::panel (g, getLocalBounds().toFloat(), 9.0f, Theme::card); }
        void resized() override { box.setBounds (getLocalBounds().reduced (4, 5)); }
        void mark (int id) { quiet = true; for (int i = 0; i < (int) rows.size(); ++i) if (rows[(size_t) i].id == id && ! box.isRowSelected (i)) box.selectRow (i); quiet = false; }
        void choose (int id) { for (int i = 0; i < (int) rows.size(); ++i) if (rows[(size_t) i].id == id) box.selectRow (i); }
    private:
        int getNumRows() override { return (int) rows.size(); }
        void paintListBoxItem (int i, juce::Graphics& g, int w, int h, bool sel) override
        {
            if (! juce::isPositiveAndBelow (i, (int) rows.size())) return; auto& r = rows[(size_t) i]; if (sel) { g.setColour (Theme::red.withAlpha (0.85f)); g.fillRoundedRectangle (1, 1, (float) w - 2, (float) h - 2, 5.0f); }
            g.setColour (sel ? juce::Colours::white.withAlpha (0.8f) : Theme::dim); g.setFont (juce::FontOptions (11.0f)); g.drawText (r.number, 7, 0, 34, h, juce::Justification::centredLeft); const int ex = r.extra.isEmpty() ? 6 : 58;
            g.setColour (sel ? juce::Colours::white : r.strong ? Theme::chrome : Theme::dim.withAlpha (0.7f)); g.setFont (juce::FontOptions (12.5f)); g.drawText (r.name, 42, 0, w - 42 - ex, h, juce::Justification::centredLeft, true);
            g.setColour (sel ? juce::Colours::white.withAlpha (0.8f) : Theme::dim); g.setFont (juce::FontOptions (10.5f)); g.drawText (r.extra, w - ex - 2, 0, ex - 4, h, juce::Justification::centredRight);
        }
        void selectedRowsChanged (int i) override { if (! quiet && onSelect && juce::isPositiveAndBelow (i, (int) rows.size())) onSelect (rows[(size_t) i].id); }
        void listBoxItemClicked (int i, const juce::MouseEvent& e) override { if (e.mods.isPopupMenu() && onMenu && juce::isPositiveAndBelow (i, (int) rows.size())) onMenu (rows[(size_t) i].id); }
        juce::ListBox box; std::vector<Row> rows; bool quiet = false;
    };

    // ---------------------------------------------------------------- Raster: 16 Parts x 16 Steps (ein Takt)
    class StepGrid : public juce::Component
    {
    public:
        Tribe::Document* doc = nullptr; int pattern = 0, bar = 0, part = 0, step = -1;
        std::function<void()> onPart, onChange, beforeEdit;
        static constexpr int labelW = 196;
        juce::Rectangle<float> cell (int k, int s) const { const float h = (float) getHeight() / 16.0f, w = (float) (getWidth() - labelW) / 16.0f; return { (float) labelW + w * (float) s + (s % 4 == 0 ? 2.5f : 1.0f), h * (float) k + 1.0f, w - (s % 4 == 0 ? 3.5f : 2.0f), h - 2.0f }; }
        void paint (juce::Graphics& g) override
        {
            if (doc == nullptr || doc->numPatterns() == 0) return; const float h = (float) getHeight() / 16.0f;
            for (int k = 0; k < 16; ++k)
            {
                juce::Rectangle<float> row (0, h * (float) k + 1, (float) labelW - 5, h - 2); const bool sel = k == part;
                if (sel) { g.setColour (Theme::red.withAlpha (0.22f)); g.fillRoundedRectangle (row, 4.0f); }
                g.setColour (sel ? juce::Colours::white : Theme::chrome); g.setFont (juce::FontOptions (11.5f, juce::Font::bold)); g.drawText (doc->partName (k), row.reduced (6, 0).removeFromLeft (70), juce::Justification::centredLeft);
                if (doc->hasSound (k)) { g.setColour (Theme::dim); g.setFont (juce::FontOptions (10.5f)); g.drawText (doc->soundName (doc->sound (pattern, k)), row.withTrimmedLeft (76).withTrimmedRight (3), juce::Justification::centredLeft, true); }
                for (int s = 0; s < 16; ++s)
                {
                    auto r = cell (k, s); const int st = bar * 16 + s; const bool on = doc->step (pattern, k, st);
                    g.setColour (on ? Theme::red.withMultipliedBrightness (sel ? 1.15f : 0.95f) : juce::Colours::white.withAlpha ((s / 4) % 2 ? 0.045f : 0.085f)); g.fillRoundedRectangle (r, 3.5f);
                    if (auto t = doc->stepText (pattern, k, st); t.isNotEmpty()) { g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (9.5f)); g.drawText (t, r, juce::Justification::centred); }
                    if (sel && st == step) { g.setColour (juce::Colours::white); g.drawRoundedRectangle (r.reduced (0.5f), 3.5f, 1.3f); }
                }
            }
        }
        void mouseDown (const juce::MouseEvent& e) override { hit (e, true); }
        void mouseDrag (const juce::MouseEvent& e) override { if (painting) hit (e, false); }
        void click (int k, int s, bool rightClick = false) { part = k; step = bar * 16 + s; if (! rightClick) { if (beforeEdit) beforeEdit(); doc->setStep (pattern, k, step, ! doc->step (pattern, k, step)); if (onChange) onChange(); } if (onPart) onPart(); repaint(); }
    private:
        // Klick schaltet um, Ziehen malt weiter, Rechtsklick waehlt nur aus (Note bearbeiten)
        void hit (const juce::MouseEvent& e, bool first)
        {
            if (doc == nullptr || doc->numPatterns() == 0) return; const int k = first ? juce::jlimit (0, 15, e.y * 16 / juce::jmax (1, getHeight())) : part;
            if (e.x < labelW) { if (first) { painting = false; part = k; step = -1; if (onPart) onPart(); repaint(); } return; }
            const int s = juce::jlimit (0, 15, (e.x - labelW) * 16 / juce::jmax (1, getWidth() - labelW)), st = bar * 16 + s;
            if (first) { painting = ! e.mods.isPopupMenu(); value = ! doc->step (pattern, k, st); click (k, s, ! painting); return; }
            if (doc->step (pattern, k, st) != value) { doc->setStep (pattern, k, st, value); step = st; if (onChange) onChange(); if (onPart) onPart(); repaint(); }
        }
        bool painting = false, value = false;
    };

    class Wave : public juce::Component
    {
    public:
        std::vector<float> marks; juce::String emptyText { de ("Leerer Platz – WAV hier hineinziehen oder „Ersetzen …“") };
        void set (const juce::AudioBuffer<float>& b, const juce::String& empty) { emptyText = empty; set (b); }
        void set (const juce::AudioBuffer<float>& b) { peaks.clear(); channels = b.getNumChannels(); const int n = b.getNumSamples(); if (n > 0) for (int c = 0; c < channels; ++c) for (int i = 0; i < 400; ++i) { auto r = juce::FloatVectorOperations::findMinAndMax (b.getReadPointer (c) + (juce::int64) i * n / 400, juce::jmax (1, (int) ((juce::int64) (i + 1) * n / 400 - (juce::int64) i * n / 400))); peaks.push_back (r); } repaint(); }
        float playhead = -1;
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat(); Glass::panel (g, r, 9.0f, Theme::card); if (peaks.empty()) { g.setColour (Theme::dim); g.setFont (juce::FontOptions (13.0f)); g.drawText (emptyText, r, juce::Justification::centred); return; }
            r.reduce (10, 8); const float h = r.getHeight() / (float) channels; g.setColour (Theme::red);
            for (int c = 0; c < channels; ++c) for (int i = 0; i < 400; ++i) { auto& p = peaks[(size_t) (c * 400 + i)]; const float y = r.getY() + h * ((float) c + 0.5f); g.fillRect (r.getX() + r.getWidth() * (float) i / 400.0f, y - p.getEnd() * h * 0.48f, r.getWidth() / 400.0f + 0.3f, juce::jmax (1.0f, (p.getEnd() - p.getStart()) * h * 0.48f)); }
            g.setColour (juce::Colours::white.withAlpha (0.55f)); for (float m : marks) g.fillRect (r.getX() + r.getWidth() * m, r.getY(), 1.0f, r.getHeight());
            if (playhead >= 0) { g.setColour (juce::Colours::white); g.fillRect (r.getX() + r.getWidth() * juce::jmin (1.0f, playhead), r.getY(), 1.5f, r.getHeight()); }
        }
    private:
        std::vector<juce::Range<float>> peaks; int channels = 0;
    };

}
#include "ElectribeMemoryPage.h"
namespace TribeUi
{
    // ================================================================ der Manager
    class Manager : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
    {
    public:
        std::function<juce::Image (const juce::String&)> photo;            // Geraetebild fuer die Kacheln
        bool autoConfirm = false;                                          // nur Tests
        enum Tab { tabPatterns, tabSamples, tabSongs, tabMemory, tabCheck };

        Manager()
        {
            for (auto* c : std::initializer_list<juce::Component*> { &filter, &openBtn, &message, &mapView }) addAndMakeVisible (c);
            filter.onChange = [this] (int) { refreshMap(); }; openBtn.setButtonText (de ("Datei öffnen …")); openBtn.getProperties().set ("hot", true);
            openBtn.onClick = [this] { choose (de ("Electribe-Datei öffnen"), allTypes(), true, [this] (juce::Array<juce::File> f) { importFiles (f); }); };
            mapView.setViewedComponent (&map, false); mapView.setScrollBarsShown (true, false); map.owner = this;
            Ui::caption (message, 12.0f); message.setJustificationType (juce::Justification::centredLeft);

            for (auto* c : std::initializer_list<juce::Component*> { &back, &title, &undoBtn, &redoBtn, &saveBtn, &moreBtn, &tabs }) addChildComponent (c);
            back.setButtonText (de ("‹ Projekte")); back.onClick = [this] { leave(); };
            title.setFont (juce::FontOptions (16.0f, juce::Font::bold)); title.setColour (juce::Label::textColourId, Theme::chrome); title.setMinimumHorizontalScale (0.7f);
            undoBtn.setButtonText (de ("Rückgängig")); redoBtn.setButtonText (de ("Wiederholen")); saveBtn.setButtonText (de ("Speichern")); moreBtn.setButtonText (de ("Export …")); saveBtn.getProperties().set ("hot", true);
            undoBtn.onClick = [this] { if (doc && doc->undo()) refreshEditor(); }; redoBtn.onClick = [this] { if (doc && doc->redo()) refreshEditor(); }; saveBtn.onClick = [this] { save(); }; moreBtn.onClick = [this] { exportMenu(); };
            tabs.onChange = [this] (int i) { showTab (tabIds[(size_t) i]); };

            // Patterns
            for (auto* c : std::initializer_list<juce::Component*> { &search, &list, &nameBox, &tempoBox, &tempoLabel, &patternMenu, &bars, &grid, &soundBtn, &partLabel, &patFields, &partView, &stepFields, &lower }) addChildComponent (c);
            lower.onChange = [this] (int) { refreshPart(); }; for (auto* x : { &search, &nameBox, &tempoBox }) { x->setJustification (juce::Justification::centredLeft); x->setIndents (7, 0); }
            search.setTextToShowWhenEmpty (de ("Suchen …"), Theme::dim); search.onTextChange = [this] { refreshList(); };
            list.onSelect = [this] (int id) { select (id); }; list.onMenu = [this] (int id) { select (id); if (tab == tabPatterns) patternActions(); };
            nameBox.onReturnKey = [this] { nameBox.moveKeyboardFocusToSibling (true); commitName(); }; nameBox.onFocusLost = [this] { commitName(); };
            tempoBox.setInputRestrictions (5, "0123456789.,"); tempoBox.onReturnKey = [this] { commitTempo(); }; tempoBox.onFocusLost = [this] { commitTempo(); }; tempoLabel.setText ("BPM", juce::dontSendNotification); Ui::caption (tempoLabel, 12.0f).setJustificationType (juce::Justification::centredLeft);
            patternMenu.setButtonText (de ("Pattern …")); patternMenu.onClick = [this] { patternActions(); };
            bars.onChange = [this] (int i) { grid.bar = i; grid.step = -1; refreshPart(); grid.repaint(); };
            grid.beforeEdit = [this] { doc->remember (Tribe::Document::aPattern, pat); }; grid.onChange = [this] { state(); }; grid.onPart = [this] { refreshPart(); };
            soundBtn.onClick = [this] { soundMenu(); }; partLabel.setFont (juce::FontOptions (13.5f, juce::Font::bold)); partLabel.setColour (juce::Label::textColourId, Theme::chrome);
            for (auto* f : { &patFields, &partFields, &stepFields }) { f->beforeEdit = [this] { doc->remember (Tribe::Document::aPattern, pat); }; f->afterEdit = [this] { afterField(); }; }
            partView.setViewedComponent (&partFields, false); partView.setScrollBarsShown (true, false);
            // Samples
            for (auto* c : std::initializer_list<juce::Component*> { &onlyUsed, &wave, &playBtn, &replaceBtn, &wavBtn, &moveBtn, &deleteBtn, &addBtn, &addBankBtn, &sampleText, &sampleFields, &memory }) addChildComponent (c);
            onlyUsed.setButtonText (de ("Nur belegte Plätze")); onlyUsed.setToggleState (true, juce::dontSendNotification); onlyUsed.onClick = [this] { refreshList(); };
            playBtn.onClick = [this] { play(); }; player.onStop = [this] { wave.playhead = -1; wave.repaint(); playBtn.setButtonText (de ("▶ Anhören")); stopTimer(); }; playBtn.setButtonText (de ("▶ Anhören"));
            replaceBtn.setButtonText (de ("Ersetzen …")); replaceBtn.onClick = [this] { choose (de ("Audiodatei wählen"), audioTypes(), false, [this] (juce::Array<juce::File> f) { loadInto (smp, f[0]); }); };
            wavBtn.setButtonText (de ("Als WAV …")); wavBtn.onClick = [this] { exportWav(); }; moveBtn.setButtonText (de ("Verschieben …")); moveBtn.onClick = [this] { askNumber(); };
            deleteBtn.setButtonText (de ("Löschen")); deleteBtn.onClick = [this] { deleteSample(); }; addBtn.setButtonText (de ("Samples hinzufügen …")); addBtn.onClick = [this] { choose (de ("Audiodateien wählen"), audioTypes(), true, [this] (juce::Array<juce::File> f) { addSamples (f); }); };
            addBankBtn.setButtonText (de ("Hinzufügen …")); addBankBtn.onClick = [this] { choose (de ("Patterns oder Samplebank dazuladen"), "*.e2pat;*.e2spat;*.e2allpat;*.e2sallpat;*.all", false, [this] (juce::Array<juce::File> f) { addToProject (f[0]); }); };
            Ui::caption (sampleText, 12.5f, Theme::chrome); Ui::caption (memory, 12.0f); sampleFields.beforeEdit = [this] { doc->remember (Tribe::Document::aSample, smp); }; sampleFields.afterEdit = [this] { state(); };
            // Memory X
            addChildComponent (memoryView); memoryView.onSay = [this] (const juce::String& s, bool w) { say (s, w); }; memoryView.onPlay = [this] (const juce::AudioBuffer<float>& b, double hz) { if (auto e = player.play (b, hz); e.isNotEmpty()) say (e, true); };
            memoryView.onCopy = [this] (Tribe::Document& d, const TribeMem::Plan& p, const TribeMem::Moves& m) { return createCopy (project.name, *doc, d, p, m, true); };
            memoryView.onBank = [this] (int slot) { state(); smp = slot; showTab (tabSamples); say (de ("Sample-Bank liegt auf Platz ") + slotLabel (slot) + de (". „Rückgängig“ entfernt sie wieder."), false); };
            batchBtn.setButtonText (de ("Memory X: mehrere …")); batchBtn.setTooltip (de ("Speicher mehrerer Projekte auf einmal optimieren")); batchBtn.onClick = [this] { showBatch (true); }; addAndMakeVisible (batchBtn); addChildComponent (batch); batch.onClose = [this] { showBatch (false); };
            batch.onCopy = [this] (const juce::String& name, Tribe::Document& d, const TribeMem::Plan& p, const TribeMem::Moves& m) { return createCopy (name, d, d, p, m, false); };
            // Songs und Pruefung
            addChildComponent (songView); songView.setViewedComponent (&songSteps, false); songView.setScrollBarsShown (true, false); addChildComponent (songFields); songSteps.cellW = 84;
            for (auto* f : { &songFields, &songSteps }) { f->beforeEdit = [this] { doc->remember (Tribe::Document::aSong, sng); }; f->afterEdit = [this] { state(); if (songLen != doc->song (sng)[11]) refreshSong(); }; }
            addChildComponent (report); report.setMultiLine (true); report.setReadOnly (true); lookAndFeelChanged(); report.setFont (juce::FontOptions (13.5f));
            refreshMap();
        }
        void lookAndFeelChanged() override { report.setColour (juce::TextEditor::backgroundColourId, Theme::card); }      // Erscheinungsbild gewechselt
        // Beim Beenden nichts verlieren: offene Aenderungen speichern (der Stand davor bleibt als Version erhalten)
        ~Manager() override { player.onStop = nullptr; player.stop(); if (doc && doc->isChanged()) Store::save (project, *doc); }

        // ------------------------------------------------ Projektkacheln
        void refreshMap()
        {
            map.projects.clear(); const int f = filter.getSelected(); for (auto& p : Korg::listProjects()) { if (! Store::isElectribe (p)) continue; const bool esx = p.device.startsWith ("esx"); if ((f == 1 && ! esx) || (f == 2 && esx)) continue; map.projects.push_back ({ p, Store::info (p), photo ? photo (p.device) : juce::Image() }); }
            resized(); map.repaint();
        }
        int numTiles() const { return (int) map.projects.size(); }
        void openTile (int i) { if (juce::isPositiveAndBelow (i, numTiles())) openProject (map.projects[(size_t) i].project); }
        juce::String getMessage() const { return message.getText(); }
        bool isEditing() const { return doc != nullptr; }
        Tribe::Document* document() { return doc.get(); }
        const Korg::Project& currentProject() const { return project; }

        void importFiles (const juce::Array<juce::File>& files)
        {
            juce::StringArray bad; Korg::Project last; int good = 0;
            for (auto& f : files) { juce::String e = f.hasFileExtension ("korglab") ? Korg::importProject (f, &last) : Store::import (f, last); if (e.isEmpty()) ++good; else bad.add (e); }
            refreshMap(); say (bad.isEmpty() ? juce::String (good) + de (" Projekt(e) angelegt. Die Originaldatei bleibt unverändert.") : bad.joinIntoString ("\n"), ! bad.isEmpty());
            if (files.size() == 1 && good == 1 && Store::hasData (last)) openProject (last);
        }
        void openProject (const Korg::Project& p)
        {
            juce::String err; auto d = Store::open (p, err); if (d == nullptr) { say (p.name + ": " + err, true); return; }
            project = p; doc = std::move (d); pat = smp = sng = 0; grid.part = grid.bar = 0; grid.step = -1; search.setText ({}, false); say ({}, false);
            for (int i = doc->isEsx() ? 0 : doc->firstSample(); doc->hasSamples() && i < doc->numSampleSlots(); ++i) if (doc->sampleInfo (i).used) { smp = i; break; }
            tabIds.clear(); juce::StringArray n; if (doc->numPatterns() > 0) { tabIds.push_back (tabPatterns); n.add ("Patterns"); } if (doc->hasSamples()) { tabIds.push_back (tabSamples); n.add ("Samples"); } if (doc->numSongs() > 0) { tabIds.push_back (tabSongs); n.add ("Songs"); } if (doc->hasSamples()) { tabIds.push_back (tabMemory); n.add ("Memory X"); } tabIds.push_back (tabCheck); n.add (de ("Prüfen"));
            tabs.setItems (n); grid.doc = doc.get(); memoryView.open (doc.get()); showTab (tabIds.front());
        }
        bool save()
        {
            if (doc == nullptr) return false; commitName(); commitTempo(); auto e = Store::save (project, *doc); say (e.isEmpty() ? de ("✓ Gespeichert. Der Stand davor ist unter „Export …“ → „Ältere Stände“ noch da.") : e, e.isNotEmpty()); state(); return e.isEmpty();
        }
        void leave()
        {
            if (doc == nullptr) return; commitName(); commitTempo(); auto close = [this] { player.stop(); grid.doc = nullptr; memoryView.open (nullptr); doc.reset(); refreshMap(); };
            if (! doc->isChanged()) { close(); say ({}, false); return; }
            if (autoConfirm) { save(); close(); return; }
            juce::AlertWindow::showYesNoCancelBox (juce::MessageBoxIconType::QuestionIcon, project.name, de ("Änderungen speichern?"), de ("Speichern"), de ("Verwerfen"), de ("Abbrechen"), this,
                juce::ModalCallbackFunction::create ([safe = SafePointer<Manager> (this), close] (int r) { if (safe == nullptr || r == 0) return; if (r == 1 && ! safe->save()) return; close(); }));
        }

        // ------------------------------------------------ Memory X: optimierte Kopie als neues Projekt, danach von der Platte zuruecklesen und vergleichen
        juce::String createCopy (const juce::String& name, Tribe::Document& before, Tribe::Document& d, const TribeMem::Plan& plan, const TribeMem::Moves& moves, bool openIt)
        {
            commitName(); commitTempo(); auto p = Korg::createProject (name + " OPT", d.deviceId()); if (! p.valid()) return de ("Projekt konnte nicht angelegt werden.");
            auto e = Store::save (p, d); if (e.isEmpty()) { auto back = Store::open (p, e); if (back != nullptr) { if (&before != &d) e = TribeMem::verify (before, *back, plan, moves); else if (back->memoryUsed() != plan.after) e = de ("Kontrolle fehlgeschlagen: ") + de ("Speichergröße"); } }
            if (e.isNotEmpty()) { Korg::deleteProject (p); return e; } Korg::log ("Memory X: " + p.name + ", " + juce::String (plan.before) + " -> " + juce::String (plan.after) + " Bytes"); if (! openIt) return {};
            const auto text = de ("✓ Kopie „") + p.name + de ("“ erstellt und geprüft: ") + mb (plan.before) + u8 (" → ") + mb (plan.after) + de (" MB. Dein Original ist unverändert."); auto go = [this, p, text] { openProject (p); showTab (tabMemory); say (text, false); };
            if (doc && doc->isChanged()) { say (text + de (" Sie liegt bei deinen Projekten."), false); return {}; }      // ungespeicherte Arbeit nicht verlassen
            juce::MessageManager::callAsync ([safe = SafePointer<Manager> (this), go] { if (safe) go(); }); return {};
        }
        MemoryView& getMemory() { return memoryView; } BatchView& getBatch() { return batch; }
        void showBatch (bool on) { batching = on; if (on) { say ({}, false); std::vector<Korg::Project> p; for (auto& t : map.projects) p.push_back (t.project); resized(); batch.open (std::move (p)); } else refreshMap(); resized(); }

        // ------------------------------------------------ Editor
        void showTab (int t)
        {
            tab = t; player.stop(); if (auto it = std::find (tabIds.begin(), tabIds.end(), t); it != tabIds.end()) tabs.setSelected ((int) (it - tabIds.begin()), false); search.setText ({}, false); refreshEditor();
        }
        int currentTab() const { return tab; }
        void select (int id)
        {
            commitName(); commitTempo(); if (tab == tabPatterns) { pat = id; if (grid.bar >= doc->numSteps (pat) / 16) grid.bar = 0; } else if (tab == tabSamples) { player.stop(); smp = id; } else if (tab == tabSongs) sng = id;
            list.mark (id); refreshDetail();
        }
        int selectedPattern() const { return pat; } int selectedSample() const { return smp; }
        void selectSample (int i) { smp = i; refreshEditor(); }
        StepGrid& getGrid() { return grid; } FieldGrid& getPartFields() { return partFields; } FieldGrid& getStepFields() { return stepFields; } FieldGrid& getPatternFields() { return patFields; } FieldGrid& getSongSteps() { return songSteps; } FieldGrid& getSongFields() { return songFields; } FieldGrid& getSampleFields() { return sampleFields; }
        juce::TextEditor& getNameBox() { return nameBox; } juce::TextEditor& getTempoBox() { return tempoBox; }
        void commitName()
        {
            if (doc == nullptr || ! nameBox.isVisible() || nameBox.getText() == shownName) return; const auto n = nameBox.getText();
            if (tab == tabPatterns) { doc->remember (Tribe::Document::aPattern, pat); doc->setPatternName (pat, n); } else if (tab == tabSamples && doc->sampleInfo (smp).used) { doc->remember (Tribe::Document::aSample, smp); doc->setSampleName (smp, n); }
            else if (tab == tabSongs) { doc->remember (Tribe::Document::aSong, sng); Tribe::writeName (doc->song (sng), 8, n, ' '); }
            const auto tempoNow = tempoBox.getText(), tempoBefore = shownTempo; showName(); tempoBox.setText (tempoNow, false); shownTempo = tempoBefore; refreshList(); state();      // getipptes Tempo stehen lassen
        }
        void commitTempo()
        {
            if (doc == nullptr || ! tempoBox.isVisible() || tempoBox.getText() == shownTempo) return; const double v = tempoBox.getText().replaceCharacter (',', '.').getDoubleValue();
            if (v >= 20 && v <= 300) { if (tab == tabSongs) { doc->remember (Tribe::Document::aSong, sng); Tribe::Esx::putTempo (doc->song (sng) + 8, v); } else { doc->remember (Tribe::Document::aPattern, pat); doc->setTempo (pat, v); } } else say (de ("Tempo: 20 bis 300 BPM."), true);
            const auto nameNow = nameBox.getText(), nameBefore = shownName; showName(); nameBox.setText (nameNow, false); shownName = nameBefore; state();
        }
        void loadInto (int slot, const juce::File& f)
        {
            juce::AudioBuffer<float> b; double hz = 0; juce::String e; if (! Tribe::loadAudio (f, b, hz, doc->maxRate(), e)) { say (e, true); return; }
            if (! doc->isEsx() && Tribe::sameChannels (b)) b = Tribe::toMono (b);
            doc->remember (Tribe::Document::aSample, slot); e = doc->writeSample (slot, b, hz, f.getFileNameWithoutExtension()); if (e.isNotEmpty()) { doc->undo(); say (e, true); refreshEditor(); return; }
            smp = slot; say (f.getFileName() + de (" ist jetzt auf Platz ") + slotLabel (slot) + ".", false); refreshEditor();
        }
        // Mehrere Dateien auf die naechsten freien Plaetze. ESX: echte Stereo-Dateien auf Stereo-Plaetze
        void addSamples (const juce::Array<juce::File>& files)
        {
            struct New { int slot; juce::AudioBuffer<float> b; double hz; juce::String name; }; std::vector<New> add; std::vector<std::pair<Tribe::Document::What, int>> touched; juce::StringArray bad; std::set<int> taken;
            auto freeSlot = [&] (int a, int b) { for (int i = a; i < b; ++i) if (! doc->sampleInfo (i).used && taken.count (i) == 0) return i; return -1; };
            for (auto& f : files)
            {
                New n; juce::String e; if (! Tribe::loadAudio (f, n.b, n.hz, doc->maxRate(), e)) { bad.add (e); continue; } const bool mono = Tribe::sameChannels (n.b); if (mono) n.b = Tribe::toMono (n.b);
                n.slot = doc->isEsx() ? (mono ? freeSlot (0, 256) : freeSlot (256, 384)) : freeSlot (Tribe::E2::firstUser, doc->numSampleSlots()); if (n.slot < 0) { bad.add (f.getFileName() + ": " + de ("kein freier Platz.")); continue; }
                n.name = f.getFileNameWithoutExtension(); taken.insert (n.slot); touched.push_back ({ Tribe::Document::aSample, n.slot }); add.push_back (std::move (n));
            }
            int good = 0; if (! add.empty()) { doc->remember (touched); for (auto& n : add) { auto e = doc->writeSample (n.slot, n.b, n.hz, n.name); if (e.isEmpty()) { ++good; smp = n.slot; } else bad.add (n.name + ": " + e); } if (good == 0) doc->undo(); }
            say (juce::String (good) + de (" Sample(s) hinzugefügt. ") + bad.joinIntoString (" "), ! bad.isEmpty()); refreshEditor();
        }
        void deleteSample()
        {
            if (! doc->sampleInfo (smp).used) return; const auto users = doc->patternsUsing (smp); auto go = [this] { doc->remember (Tribe::Document::aSample, smp); doc->clearSample (smp); say (de ("Sample gelöscht. „Rückgängig“ holt es zurück."), false); refreshEditor(); };
            if (users.empty() || autoConfirm) { go(); return; }
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, de ("Sample löschen"), juce::String (users.size()) + de (" Pattern(s) benutzen dieses Sample und bleiben an der Stelle dann stumm."), de ("Löschen"), de ("Abbrechen"), this, juce::ModalCallbackFunction::create ([safe = SafePointer<Manager> (this), go] (int r) { if (safe && r == 1) go(); }));
        }
        void moveSampleTo (int to)
        {
            if (! juce::isPositiveAndBelow (to, doc->numSampleSlots()) || (! doc->isEsx() && to < Tribe::E2::firstUser)) { say (de ("Diesen Platz gibt es nicht."), true); return; }
            auto e = doc->moveSample (smp, to); if (e.isEmpty()) smp = to; say (e.isEmpty() ? de ("Verschoben. Alle Patterns zeigen weiter auf das richtige Sample.") : e, e.isNotEmpty()); refreshEditor();
        }
        void addToProject (const juce::File& f)
        {
            auto* e = dynamic_cast<Tribe::E2*> (doc.get()); if (e == nullptr) return; juce::MemoryBlock m; if (! f.loadFileAsData (m)) { say (de ("Datei kann nicht gelesen werden: ") + f.getFileName(), true); return; }
            const auto* d = (const juce::uint8*) m.getData(); const bool single = m.getSize() == 0x100 + Tribe::E2::patSize; juce::String err;
            if (single && e->numPatterns() > 1) { err = e->importPattern (m, pat); if (err.isEmpty()) { say (de ("Pattern eingesetzt auf Platz ") + e->patternLabel (pat) + ".", false); showTab (tabPatterns); } else say (err, true); return; }
            const bool samples = Tribe::E2::looksLikeSamples (d, m.getSize()); auto go = [this, m, e, samples, name = f.getFileName()]
            {
                const auto before = e->hasPatterns(); auto er = e->load (m); if (er.isNotEmpty()) { say (er, true); return; } e->markChanged(); if (! samples && ! before) if (auto old = Store::patternFile (project); old != juce::File()) old.deleteFile();
                if (save()) { auto p = project; openProject (p); say (name + de (" ist im Projekt."), false); }
            };
            if (autoConfirm || (samples ? ! e->hasSamples() : ! e->hasPatterns())) { go(); return; }
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, project.name, samples ? de ("Die vorhandene Samplebank wird ersetzt.") : de ("Alle vorhandenen Patterns werden ersetzt."), de ("Ersetzen"), de ("Abbrechen"), this, juce::ModalCallbackFunction::create ([safe = SafePointer<Manager> (this), go] (int r) { if (safe && r == 1) go(); }));
        }
        // ------------------------------------------------ Export: pruefen, schreiben, zuruecklesen
        enum Export { everything, onlySamples, onePattern };
        juce::String exportTo (const juce::File& target, Export what)
        {
            commitName(); commitTempo(); for (auto& p : doc->check()) if (p.error) return de ("Nicht exportiert: ") + p.text;
            juce::MemoryBlock m; if (auto* e = dynamic_cast<Tribe::Esx*> (doc.get())) { m = e->write(); juce::String err; if (Tribe::Esx::read (m, err) == nullptr) return err; }
            else if (auto* t = dynamic_cast<Tribe::E2*> (doc.get())) { m = what == onlySamples ? t->writeSamples() : what == onePattern ? t->writePattern (pat) : t->writePatterns(); Tribe::E2 test; if (auto err = test.load (m); err.isNotEmpty()) return err; }
            if (! Store::writeBinary (target, m)) return de ("Die Datei konnte nicht geschrieben werden: ") + target.getFullPathName();
            Korg::log ("Electribe-Export: " + target.getFullPathName()); return {};
        }

        // ------------------------------------------------ Drag & Drop, Layout
        bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
        void filesDropped (const juce::StringArray& s, int, int) override
        {
            juce::Array<juce::File> f; for (auto& x : s) f.add (juce::File (x)); if (f.isEmpty()) return; const bool audio = f[0].hasFileExtension ("wav;aif;aiff;flac;mp3;ogg");
            if (doc == nullptr) { if (audio) say (de ("Öffne zuerst ein Projekt, dann kannst du Samples hineinziehen."), true); else importFiles (f); return; }
            if (! audio) { if (doc->isEsx()) say (de ("Zum Öffnen einer anderen Datei erst zurück zu den Projekten."), true); else addToProject (f[0]); return; }
            if (! doc->hasSamples()) { say (de ("Dieses Projekt hat noch keine Samplebank."), true); return; } if (f.size() == 1 && tab == tabSamples && ! doc->sampleInfo (smp).used) loadInto (smp, f[0]); else addSamples (f);
        }
        void resized() override
        {
            auto r = getLocalBounds(); const bool ed = doc != nullptr;
            if (ed) batching = false; for (auto* c : std::initializer_list<juce::Component*> { &filter, &openBtn, &mapView, &batchBtn }) c->setVisible (! ed && ! batching); batch.setVisible (! ed && batching); for (auto* c : std::initializer_list<juce::Component*> { &back, &title, &undoBtn, &redoBtn, &saveBtn, &moreBtn, &tabs }) c->setVisible (ed);
            message.setBounds (r.removeFromBottom (22));
            if (! ed && batching) { batch.setBounds (r); layoutEditor ({}); return; }
            if (! ed)
            {
                auto t = r.removeFromTop (32); openBtn.setBounds (t.removeFromRight (150)); t.removeFromRight (8); batchBtn.setBounds (t.removeFromRight (160)); t.removeFromRight (8); filter.setBounds (t.removeFromLeft (juce::jmin (380, t.getWidth() - 10))); r.removeFromTop (12); mapView.setBounds (r); map.setSize (r.getWidth() - 12, map.idealHeight (r.getWidth() - 12)); layoutEditor ({}); return;
            }
            auto t = r.removeFromTop (30); back.setBounds (t.removeFromLeft (92)); t.removeFromLeft (10); for (auto [b, w] : { std::pair<juce::TextButton*, int> { &moreBtn, 84 }, { &saveBtn, 92 }, { &redoBtn, 96 }, { &undoBtn, 92 } }) { b->setBounds (t.removeFromRight (w)); t.removeFromRight (6); } title.setBounds (t);
            r.removeFromTop (8); tabs.setBounds (r.removeFromTop (30).withWidth (juce::jmin (560, r.getWidth()))); r.removeFromTop (8); layoutEditor (r);
        }
        void timerCallback() override { wave.playhead = player.progress(); wave.repaint(); }
    private:
        struct Tile { Korg::Project project; Store::Info info; juce::Image photo; };
        struct Map : juce::Component
        {
            Manager* owner = nullptr; std::vector<Tile> projects; int hover = -1;
            int columns (int w) const { return juce::jmax (1, (w + 12) / 212); }
            int idealHeight (int w) const { return juce::jmax (260, (((int) projects.size() + columns (w) - 1) / columns (w)) * 182); }
            juce::Rectangle<int> tile (int i) const { const int c = columns (getWidth()), w = (getWidth() + 12) / c - 12; return { (i % c) * (w + 12), (i / c) * 182, w, 170 }; }
            static juce::Rectangle<int> dots (juce::Rectangle<int> t) { return { t.getRight() - 34, t.getY() + 6, 28, 22 }; }
            void paint (juce::Graphics& g) override
            {
                if (projects.empty()) { g.setColour (Theme::dim); g.setFont (juce::FontOptions (14.0f)); g.drawFittedText (de ("Noch keine Projekte. Öffne eine .ESX-Datei deiner ESX-1 oder Patterns und Samples vom electribe sampler –\noder zieh sie einfach hier hinein."), getLocalBounds().removeFromTop (220).reduced (30), juce::Justification::centred, 4); return; }
                for (int i = 0; i < (int) projects.size(); ++i)
                {
                    auto r = tile (i).toFloat(); auto& t = projects[(size_t) i]; juce::Path clip; clip.addRoundedRectangle (r, 11.0f); { juce::Graphics::ScopedSaveState s (g); g.reduceClipRegion (clip); g.setColour (Theme::card); g.fillRect (r); auto im = r.withHeight (92); if (t.photo.isValid()) { juce::Graphics::ScopedSaveState s2 (g); g.reduceClipRegion (im.toNearestInt()); g.drawImage (t.photo, im, juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination); } g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.05f), 0, im.getY(), Theme::solid (Theme::card), 0, im.getBottom(), false)); g.fillRect (im); }
                    g.setColour (juce::Colours::white.withAlpha (i == hover ? 0.35f : 0.09f)); g.drawRoundedRectangle (r.reduced (0.5f), 11.0f, 1.0f);
                    auto in = r.reduced (12, 0).withTrimmedTop (88); g.setColour (Theme::chrome); g.setFont (juce::FontOptions (14.5f, juce::Font::bold)); g.drawText (t.project.name, in.removeFromTop (22), juce::Justification::centredLeft, true); g.setColour (Theme::dim); g.setFont (juce::FontOptions (11.5f));
                    const auto dev = t.project.device.startsWith ("esx") ? juce::String ("ESX-1") : t.project.device == "electribe2" ? juce::String ("electribe 2") : juce::String ("electribe sampler");
                    g.drawText (dev + u8 ("  ·  ") + t.project.modified.formatted (Lang::english() ? "%Y-%m-%d %H:%M" : "%d.%m.%Y %H:%M"), in.removeFromTop (16), juce::Justification::centredLeft, true);
                    g.drawText (t.info.valid ? (t.info.patterns > 0 ? juce::String (t.info.patterns) + " Patterns" : juce::String()) + (t.info.patterns > 0 && t.info.samples > 0 ? u8 ("  ·  ") : juce::String()) + (t.info.samples > 0 ? juce::String (t.info.samples) + " Samples" : juce::String()) : de ("noch keine Gerätedatei"), in.removeFromTop (16), juce::Justification::centredLeft, true);
                    if (t.info.valid && t.info.used > 0) { auto b = in.removeFromTop (10).withTrimmedTop (5).withHeight (3); g.setColour (juce::Colours::white.withAlpha (0.1f)); g.fillRoundedRectangle (b, 1.5f); g.setColour (Theme::red); g.fillRoundedRectangle (b.withWidth (b.getWidth() * (float) juce::jlimit (0.0, 1.0, (double) t.info.used / (double) t.info.total)), 1.5f); }
                    auto d = dots (tile (i)).toFloat(); g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (d, 7.0f); g.setColour (juce::Colours::white); for (int k = -1; k <= 1; ++k) g.fillEllipse (juce::Rectangle<float> (3.2f, 3.2f).withCentre (d.getCentre().translated ((float) k * 6.0f, 0)));
                }
            }
            int at (juce::Point<int> p) const { for (int i = 0; i < (int) projects.size(); ++i) if (tile (i).contains (p)) return i; return -1; }
            void mouseMove (const juce::MouseEvent& e) override { const int h = at (e.getPosition()); if (h != hover) { hover = h; setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); repaint(); } }
            void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
            void mouseUp (const juce::MouseEvent& e) override { const int i = at (e.getPosition()); if (i < 0 || e.mouseWasDraggedSinceMouseDown()) return; if (e.mods.isPopupMenu() || dots (tile (i)).contains (e.getPosition())) owner->tileMenu (projects[(size_t) i].project); else owner->openTile (i); }
        };
        static juce::String allTypes() { return "*.esx;*.ESX;*.e2pat;*.e2spat;*.e2allpat;*.e2sallpat;*.all;*.korglab"; }
        static juce::String audioTypes() { return "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg"; }
        void say (const juce::String& s, bool warn) { message.setText (s, juce::dontSendNotification); message.setColour (juce::Label::textColourId, warn ? Theme::warn : Theme::dim); message.setTooltip (s); }
        void choose (const juce::String& t, const juce::String& types, bool many, std::function<void (juce::Array<juce::File>)> done)
        {
            chooser = std::make_unique<juce::FileChooser> (t, juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads"), types);
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | (many ? juce::FileBrowserComponent::canSelectMultipleItems : 0), [safe = SafePointer<Manager> (this), done] (const juce::FileChooser& c) { if (safe && ! c.getResults().isEmpty()) done (c.getResults()); });
        }
        void askText (const juce::String& t, const juce::String& start, std::function<void (juce::String)> done)
        {
            auto* w = new juce::AlertWindow (t, {}, juce::MessageBoxIconType::NoIcon, this); w->addTextEditor ("t", start); w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey)); w->addButton (de ("Abbrechen"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            Motion::MenuGrow::pop (*w); w->enterModalState (true, juce::ModalCallbackFunction::create ([w, done, safe = SafePointer<Manager> (this)] (int r) { if (safe && r == 1) done (w->getTextEditorContents ("t")); }), true);
        }
        juce::String slotLabel (int i) const { return doc->soundName (i).upToFirstOccurrenceOf (" ", false, false); }
        void tileMenu (Korg::Project p)
        {
            juce::PopupMenu m; m.addItem (1, de ("Öffnen")); m.addItem (2, de ("Umbenennen …")); m.addItem (3, de ("Duplizieren")); m.addItem (4, de ("Als Lab-Projekt sichern (.korglab) …")); m.addItem (5, de ("Ordner zeigen")); m.addSeparator(); m.addItem (6, de ("In den Papierkorb …"));
            m.showMenuAsync ({}, [safe = SafePointer<Manager> (this), p] (int r) mutable
            {
                if (safe == nullptr) return;
                if (r == 1) safe->openProject (p); else if (r == 2) safe->askText (de ("Projekt umbenennen"), p.name, [safe, p] (juce::String n) mutable { if (n.trim().isNotEmpty() && n != p.name) { const auto old = Store::versions (p); Korg::renameProject (p, n); if (old.isDirectory()) old.moveFileTo (Store::versions (p)); safe->refreshMap(); } });
                else if (r == 3) { Korg::duplicateProject (p); safe->refreshMap(); }
                else if (r == 4) safe->saveAs (p.name + ".korglab", "*.korglab", [safe, p] (juce::File f) { safe->say (Korg::exportProject (p, f) ? de ("Gesichert: ") + f.getFileName() : de ("Die Datei konnte nicht geschrieben werden: ") + f.getFullPathName(), false); });
                else if (r == 5) p.folder.revealToUser();
                else if (r == 6) juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, p.name, de ("Das Projekt kommt in den Papierkorb."), de ("In den Papierkorb"), de ("Abbrechen"), safe.getComponent(), juce::ModalCallbackFunction::create ([safe, p] (int k) { if (safe && k == 1) { Korg::deleteProject (p); safe->refreshMap(); } }));
            });
        }
        void saveAs (const juce::String& name, const juce::String& type, std::function<void (juce::File)> done)
        {
            chooser = std::make_unique<juce::FileChooser> (de ("Speichern unter"), juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (juce::File::createLegalFileName (name)), type);
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [safe = SafePointer<Manager> (this), done] (const juce::FileChooser& c) { if (safe && c.getResult() != juce::File()) done (c.getResult()); });
        }
        void exportMenu()
        {
            juce::PopupMenu m; auto* e = dynamic_cast<Tribe::E2*> (doc.get()); if (e == nullptr) m.addItem (1, de ("Für die ESX-1 (.ESX) …"));
            else { if (e->numPatterns() > 1) m.addItem (1, de ("Alle Patterns …")); if (e->hasPatterns()) m.addItem (3, de ("Dieses Pattern …")); if (e->hasSamples()) m.addItem (2, de ("Samplebank (e2sSample.all) …")); m.addSeparator(); m.addItem (4, de ("Patterns oder Samplebank dazuladen …")); }
            juce::PopupMenu v; auto old = Store::versions (project).findChildFiles (juce::File::findDirectories, false); old.sort(); std::reverse (old.begin(), old.end()); for (int i = 0; i < old.size(); ++i) v.addItem (100 + i, old[i].getFileName().replaceCharacter ('_', ' ').replaceSection (13, 1, ":").substring (0, 16)); m.addSeparator(); m.addSubMenu (de ("Ältere Stände"), v, ! old.isEmpty());
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (moreBtn), [safe = SafePointer<Manager> (this), old] (int r)
            {
                if (safe == nullptr || r == 0) return; auto& s = *safe; if (r == 4) { s.addBankBtn.onClick(); return; }
                if (r >= 100) { s.restore (old[r - 100]); return; }
                const bool esx = s.doc->isEsx(), sampler = ! esx && dynamic_cast<Tribe::E2*> (s.doc.get())->isSampler(); const auto what = r == 1 ? everything : r == 2 ? onlySamples : onePattern;
                // ESX: 8 Zeichen, gross - so zeigt sie das Geraet an
                const auto name = esx ? s.project.name.retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-").substring (0, 8).toUpperCase() + ".ESX" : r == 2 ? juce::String ("e2sSample.all") : r == 1 ? juce::String (sampler ? "electribe_sampler_allpattern.e2sallpat" : "electribe_allpattern.e2allpat") : s.doc->patternLabel (s.pat) + "_" + s.doc->patternName (s.pat) + (sampler ? ".e2spat" : ".e2pat");
                s.saveAs (name, "*" + juce::File::createFileWithoutCheckingPath (name).getFileExtension(), [safe, what] (juce::File f) { auto e2 = safe->exportTo (f, what); safe->say (e2.isEmpty() ? de ("✓ Exportiert und geprüft: ") + f.getFileName() : e2, e2.isNotEmpty()); });
            });
        }
    public:
        void restore (const juce::File& version)
        {
            if (doc == nullptr) return; commitName(); commitTempo();
            const auto safe = juce::File::createTempFile ("stand"); if (! version.copyDirectoryTo (safe)) { say (de ("Der ältere Stand konnte nicht geladen werden. Es wurde nichts geändert."), true); return; }
            if (doc->isChanged() && ! save()) { safe.deleteRecursively(); return; }             // Ungespeichertes zuerst speichern, dann liegt es auch unter „Aeltere Staende“
            const bool ok = Store::restoreVersion (project, safe); safe.deleteRecursively(); if (! ok) { say (de ("Der ältere Stand konnte nicht geladen werden. Der bisherige liegt unter „Ältere Stände“."), true); return; }
            player.stop(); auto p = project; openProject (p); if (doc) { Store::writeInfo (project, *doc); say (de ("Älterer Stand geladen. Der vorige liegt ebenfalls unter „Ältere Stände“."), false); }
        }
        void patternAction (int id)
        {
            const int n = doc->numPatterns();
            if (id == 1) { clip.assign (doc->pattern (pat), doc->pattern (pat) + doc->patternSize()); say (de ("Pattern kopiert. Anderes Pattern wählen und „Einfügen“."), false); }
            else if (id == 2 && (int) clip.size() == doc->patternSize()) { doc->remember (Tribe::Document::aPattern, pat); std::copy (clip.begin(), clip.end(), doc->pattern (pat)); }
            else if (id == 3 && pat > 0) { doc->swapPatterns (pat, pat - 1); --pat; } else if (id == 4 && pat + 1 < n) { doc->swapPatterns (pat, pat + 1); ++pat; }
            else if (id == 5) doc->clearSteps (pat); else if (id == 6) doc->clearPart (pat, grid.part); refreshEditor();
        }
    private:
        void patternActions()
        {
            juce::PopupMenu m; m.addItem (1, de ("Kopieren")); m.addItem (2, de ("Einfügen"), (int) clip.size() == doc->patternSize()); m.addItem (3, de ("Nach oben tauschen"), pat > 0); m.addItem (4, de ("Nach unten tauschen"), pat + 1 < doc->numPatterns()); m.addSeparator(); m.addItem (5, de ("Alle Steps leeren")); m.addItem (6, de ("Nur diesen Part leeren"));
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (patternMenu), [safe = SafePointer<Manager> (this)] (int r) { if (safe && r > 0) safe->patternAction (r); });
        }
        void soundMenu()
        {
            // Klangauswahl: nur belegte Plaetze (oder die festen Klaenge des Geraets), in Blocks zu 25
            juce::PopupMenu m; const int now = doc->sound (pat, grid.part); if (doc->isEsx()) m.addItem (1, de ("Aus"), true, now < 0);
            std::vector<int> ids; const int n = doc->isEsx() ? 384 : doc->hasSamples() || ! dynamic_cast<Tribe::E2*> (doc.get())->isSampler() ? (dynamic_cast<Tribe::E2*> (doc.get())->isSampler() ? 999 : 409) : 999;
            for (int i = 0; i < n; ++i) if (doc->isEsx() ? doc->sampleInfo (i).used : (i < 18 || ! doc->hasSamples() || doc->sampleInfo (i).used || i == now)) ids.push_back (i);
            for (size_t a = 0; a < ids.size(); a += 25) { juce::PopupMenu s; bool has = false; const size_t b = juce::jmin (ids.size(), a + 25); for (size_t k = a; k < b; ++k) { s.addItem (ids[k] + 2, doc->soundName (ids[k]), true, ids[k] == now); has |= ids[k] == now; } if (ids.size() <= 25) { m = s; if (doc->isEsx()) m.addItem (1, de ("Aus"), true, now < 0); } else m.addSubMenu (doc->soundName (ids[a]).substring (0, 14) + u8 (" – ") + slotLabel (ids[b - 1]), s, true, nullptr, has); }
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (soundBtn), [safe = SafePointer<Manager> (this)] (int r) { if (safe && r > 0) safe->assignSound (r - 2); });
        }
    public:
        void assignSound (int i) { doc->remember (Tribe::Document::aPattern, pat); doc->setSound (pat, grid.part, i); refreshPart(); grid.repaint(); state(); }
    private:
        void askNumber() { askText (de ("Neuer Platz (Nummer)"), {}, [this] (juce::String s) { s = s.trim().toUpperCase(); const int n = s.retainCharacters ("0123456789").getIntValue(); moveSampleTo (doc->isEsx() ? (s.startsWith ("S") || (n < 256 && smp >= 256) ? 256 + n : n) : n - 1); }); }
        void exportWav()
        {
            auto i = doc->sampleInfo (smp); if (! i.used) return; saveAs (slotLabel (smp) + " " + i.name + ".wav", "*.wav", [this] (juce::File f) { say (writeWav (f) ? de ("Gespeichert: ") + f.getFileName() : de ("Die Datei konnte nicht geschrieben werden: ") + f.getFullPathName(), false); });
        }
    public:
        bool writeWav (const juce::File& f)
        {
            juce::AudioBuffer<float> b; auto i = doc->sampleInfo (smp); if (! doc->readSample (smp, b)) return false; f.deleteFile(); auto* o = new juce::FileOutputStream (f); if (! o->openedOk()) { delete o; return false; }
            std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (o, i.rate, (unsigned int) i.channels, 16, {}, 0)); if (w == nullptr) { delete o; return false; } return w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        }
    private:
        void play()
        {
            if (player.isPlaying()) { player.stop(); return; } juce::AudioBuffer<float> b; if (! doc->readSample (smp, b)) return; if (auto e = player.play (b, doc->sampleInfo (smp).rate); e.isNotEmpty()) say (e, true); else { playBtn.setButtonText (de ("■ Stopp")); startTimerHz (30); }
        }
        void state()
        {
            if (doc == nullptr) return; undoBtn.setEnabled (doc->canUndo()); redoBtn.setEnabled (doc->canRedo()); saveBtn.setEnabled (doc->isChanged()); title.setText (project.name + (doc->isChanged() ? u8 ("  •") : juce::String()), juce::dontSendNotification);
        }
        void refreshEditor() { refreshList(); refreshDetail(); }
        void refreshList()
        {
            if (doc == nullptr) return; std::vector<RowList::Row> rows; const auto q = search.getText().trim(); auto keep = [&q] (const RowList::Row& r) { return q.isEmpty() || r.name.containsIgnoreCase (q) || r.number.containsIgnoreCase (q); };
            if (tab == tabPatterns) for (int p = 0; p < doc->numPatterns(); ++p) { RowList::Row r { p, doc->patternLabel (p), doc->patternName (p), {} }; bool any = false; for (int k = 0; k < 15 && ! any; ++k) for (int s = 0; s < doc->numSteps (p) && ! any; ++s) any = doc->step (p, k, s); r.strong = any; if (r.name.trim().isEmpty()) r.name = any ? de ("(ohne Namen)") : de ("leer"); if (keep (r)) rows.push_back (r); }
            else if (tab == tabSamples) for (int i = doc->isEsx() ? 0 : doc->firstSample(); i < doc->numSampleSlots(); ++i) { auto s = doc->sampleInfo (i); if (! s.used && (onlyUsed.getToggleState() && i != smp)) continue; RowList::Row r { i, slotLabel (i), s.used ? s.name : de ("leer"), s.used ? juce::String (s.frames / s.rate, 2) + " s" : juce::String(), s.used }; if (keep (r)) rows.push_back (r); }
            else if (tab == tabSongs) for (int i = 0; i < doc->numSongs(); ++i) { RowList::Row r { i, juce::String (i + 1).paddedLeft ('0', 2), doc->songName (i), {} }; r.strong = r.name.trim().isNotEmpty(); if (! r.strong) r.name = de ("leer"); if (keep (r)) rows.push_back (r); }
            list.setRows (std::move (rows), tab == tabPatterns ? pat : tab == tabSamples ? smp : sng);
        }
        void showName()
        {
            shownName = tab == tabPatterns ? doc->patternName (pat) : tab == tabSamples ? doc->sampleInfo (smp).name : tab == tabSongs ? doc->songName (sng) : juce::String(); nameBox.setInputRestrictions (tab == tabSamples ? doc->sampleNameLength() : tab == tabSongs ? 8 : doc->nameLength()); nameBox.setText (shownName, false); nameBox.setEnabled (tab != tabSamples || doc->sampleInfo (smp).used);
            if (tab == tabPatterns || tab == tabSongs) { shownTempo = juce::String (tab == tabSongs ? Tribe::Esx::tempoAt (doc->song (sng) + 8) : doc->tempo (pat), 1); tempoBox.setText (shownTempo, false); }
        }
        std::vector<FieldGrid::Item> itemsFor (const std::vector<Tribe::Field>& fs, std::function<juce::uint8*()> base, size_t first = 0, size_t count = 999)
        {
            std::vector<FieldGrid::Item> v; for (size_t n = first; n < fs.size() && n < first + count; ++n) { auto& f = fs[n]; auto* fp = &f; v.push_back ({ de (f.label), fp, [fp, base] { return fp->get (base()); }, [fp, base] (int x) { fp->set (base(), x); }, {} }); } return v;
        }
        void refreshDetail()
        {
            if (doc == nullptr) { resized(); return; } showName(); state(); grid.pattern = pat;
            if (tab == tabPatterns)
            {
                const int n = doc->numSteps (pat) / 16; juce::StringArray b; for (int i = 1; i <= n; ++i) b.add (n > 4 ? juce::String (i) : de ("Takt ") + juce::String (i)); if (grid.bar >= n) grid.bar = 0; bars.setItems (b); bars.setSelected (grid.bar, false);
                patFields.setItems (itemsFor (doc->patternFields(), [this] { return doc->pattern (pat); }, 0, 6)); refreshPart();
            }
            else if (tab == tabSamples)
            {
                auto i = doc->sampleInfo (smp); juce::AudioBuffer<float> b; if (i.used) doc->readSample (smp, b); wave.set (b); const auto users = doc->patternsUsing (smp); juce::StringArray u; for (size_t k = 0; k < users.size() && k < 14; ++k) u.add (doc->patternLabel (users[k]));
                sampleText.setText (i.used ? de ("Platz ") + slotLabel (smp) + u8 ("  ·  ") + juce::String (i.frames / i.rate, 2) + " s" + u8 ("  ·  ") + juce::String (i.rate / 1000.0, 1) + " kHz" + u8 ("  ·  ") + (i.channels == 2 ? "Stereo" : "Mono") + "\n" + (doc->numPatterns() == 0 ? juce::String() : users.empty() ? de ("Wird in keinem Pattern benutzt.") : de ("Benutzt in: ") + u.joinIntoString (", ") + (users.size() > 14 ? u8 (" … (") + juce::String (users.size()) + ")" : juce::String())) : de ("Platz ") + slotLabel (smp) + de (" ist leer."), juce::dontSendNotification);
                sampleFields.setItems (i.used ? itemsFor (doc->sampleFields(), [this] { return doc->sampleHead (smp); }) : std::vector<FieldGrid::Item>()); for (auto* x : { &playBtn, &wavBtn, &moveBtn, &deleteBtn }) x->setEnabled (i.used); if (! doc->isEsx() && smp < Tribe::E2::firstUser) for (auto* x : { &moveBtn, &deleteBtn }) x->setEnabled (false);
                memory.setText (de ("Speicher: ") + juce::String ((double) doc->memoryUsed() / 1048576.0, 1) + de (" von ") + juce::String ((double) doc->memoryTotal() / 1048576.0, 1) + " MB", juce::dontSendNotification);
            }
            else if (tab == tabMemory) { memoryView.markDirty(); memoryView.refresh(); }
            else if (tab == tabSongs) refreshSong(); else { juce::String t; for (auto& p : doc->check()) t << (p.error ? u8 ("✕  ") : u8 ("⚠  ")) << p.text << "\n\n"; if (t.isEmpty()) t = de ("✓  Alles in Ordnung. Das Projekt kann exportiert werden."); report.setText (t + "\n" + facts(), false); }
            resized(); grid.repaint();
        }
        juce::String facts()
        {
            int s = 0; for (int i = 0; doc->hasSamples() && i < doc->numSampleSlots(); ++i) s += doc->sampleInfo (i).used; juce::String t; t << de ("Gerät: ") << (doc->isEsx() ? "KORG ESX-1" : dynamic_cast<Tribe::E2*> (doc.get())->isSampler() ? "KORG electribe sampler" : "KORG electribe 2") << "\nPatterns: " << doc->numPatterns() << "\nSamples: " << s << "\n" << de ("Speicher: ") << juce::String ((double) doc->memoryUsed() / 1048576.0, 1) << de (" von ") << juce::String ((double) doc->memoryTotal() / 1048576.0, 1) << " MB"; return t;
        }
        void refreshSong()
        {
            songLen = doc->song (sng)[11]; songFields.setItems (itemsFor (Tribe::Esx::songFields(), [this] { return doc->song (sng); })); static const Tribe::Field patternAt { "", 0, Tribe::Field::number, 0, 255 };
            if (auto* n = songFields.item (de ("Nächster Song"))) n->text = [] (int v) { return v == 0 ? de ("Aus") : juce::String (v); };
            std::vector<FieldGrid::Item> v; for (int i = 0; i <= songLen; ++i) v.push_back ({ juce::String (i + 1), &patternAt, [this, i] { return (int) doc->song (sng)[16 + i]; }, [this, i] (int x) { doc->song (sng)[16 + i] = (juce::uint8) x; }, [this] (int x) { return doc->patternLabel (x) + " " + doc->patternName (x); } });
            songSteps.setItems (std::move (v)); resized();
        }
        void refreshPart()
        {
            if (doc == nullptr || doc->numPatterns() == 0) return; const int k = grid.part; const auto what = doc->partName (k); partLabel.setText (what, juce::dontSendNotification); soundBtn.setVisible (tab == tabPatterns && doc->hasSound (k)); soundBtn.setButtonText (de ("Klang: ") + doc->soundName (doc->sound (pat, k)));
            // unten: Werte des Parts oder die Effekte des ganzen Patterns
            if (lower.getSelected() == 1) { partFields.setItems (itemsFor (doc->patternFields(), [this] { return doc->pattern (pat); }, 6)); stepFields.setItems ({}); layoutPart(); return; }
            partFields.setItems (itemsFor (doc->partFields (k), [this, k] { return doc->pattern (pat) + doc->partOffset (k); }));
            if (! doc->isEsx()) if (auto* l = partFields.item (de ("Letzter Step"))) l->text = [] (int v) { return juce::String (v == 0 ? 16 : v); };
            std::vector<FieldGrid::Item> st; const int s = grid.step;
            if (s >= 0 && doc->step (pat, k, s))
            {
                st = itemsFor (doc->stepFields (k), [this, k, s] { return doc->stepBase (pat, k, s); }); const bool esx = doc->isEsx();
                for (auto& i : st) { i.label = "Step " + juce::String (s + 1) + ": " + i.label; if (i.label.contains ("Note")) i.text = [esx] (int v) { return esx ? Tribe::noteName (v) : v == 0 ? u8 ("–") : Tribe::noteName (v - 1); }; else if (i.label.endsWith (de ("Länge"))) i.text = [esx] (int v) { return esx ? juce::String (Tribe::Esx::gateSteps (v), 2) + " Steps" : v > 96 ? juce::String ("TIE") : juce::String (v); }; }
            }
            stepFields.setItems (std::move (st)); layoutPart();
        }
        void afterField() { state(); if (doc->numSteps (pat) / 16 != bars.getNumItems()) refreshDetail(); grid.repaint(); }
        juce::Rectangle<int> partArea;
        void layoutPart()
        {
            auto r = partArea; if (r.isEmpty()) return; stepFields.setVisible (tab == tabPatterns && doc && stepFields.count() > 0);
            if (stepFields.count() > 0) { stepFields.setBounds (r.removeFromBottom (stepFields.idealHeight (r.getWidth()))); } partView.setBounds (r); partFields.setSize (r.getWidth() - (partFields.idealHeight (r.getWidth()) > r.getHeight() ? 12 : 0), juce::jmax (10, partFields.idealHeight (r.getWidth() - 12)));
        }
        void layoutEditor (juce::Rectangle<int> r)
        {
            const bool ed = doc != nullptr, p = ed && tab == tabPatterns, s = ed && tab == tabSamples, g = ed && tab == tabSongs, c = ed && tab == tabCheck, m = ed && tab == tabMemory;
            for (auto* x : std::initializer_list<juce::Component*> { &search, &list, &nameBox }) x->setVisible (p || s || g); for (auto* x : std::initializer_list<juce::Component*> { &tempoBox, &tempoLabel }) x->setVisible (p || g); for (auto* x : std::initializer_list<juce::Component*> { &patternMenu, &bars, &grid, &partLabel, &patFields, &partView, &lower }) x->setVisible (p);
            soundBtn.setVisible (p && doc->hasSound (grid.part)); stepFields.setVisible (p && stepFields.count() > 0); for (auto* x : std::initializer_list<juce::Component*> { &onlyUsed, &wave, &playBtn, &replaceBtn, &wavBtn, &moveBtn, &deleteBtn, &addBtn, &sampleText, &sampleFields, &memory }) x->setVisible (s); addBankBtn.setVisible (c && ! doc->isEsx()); songView.setVisible (g); songFields.setVisible (g); report.setVisible (c); memoryView.setVisible (m); if (! ed || r.isEmpty()) return;
            if (m) { memoryView.setBounds (r); return; }
            if (c) { if (! doc->isEsx()) { addBankBtn.setBounds (r.removeFromBottom (32).removeFromLeft (150)); r.removeFromBottom (8); } report.setBounds (r); return; }
            auto l = r.removeFromLeft (s ? 230 : 176); r.removeFromLeft (12); search.setBounds (l.removeFromTop (28)); l.removeFromTop (6); if (s) { onlyUsed.setBounds (l.removeFromBottom (28)); addBtn.setBounds (l.removeFromBottom (32)); l.removeFromBottom (6); } list.setBounds (l);
            auto h = r.removeFromTop (28); nameBox.setBounds (h.removeFromLeft (150)); h.removeFromLeft (8);
            if (! s) { tempoBox.setBounds (h.removeFromLeft (56)); h.removeFromLeft (5); tempoLabel.setBounds (h.removeFromLeft (34)); h.removeFromLeft (6); }
            if (p) { patternMenu.setBounds (h.removeFromRight (92)); h.removeFromRight (8); bars.setBounds (h.removeFromRight (juce::jmin (h.getWidth(), 300))); }
            r.removeFromTop (8);
            if (p)
            {
                patFields.setBounds (r.removeFromTop (patFields.idealHeight (r.getWidth()))); grid.setBounds (r.removeFromTop (juce::jlimit (240, 460, r.getHeight() - 186))); r.removeFromTop (8);
                auto t = r.removeFromTop (28); partLabel.setBounds (t.removeFromLeft (90)); lower.setBounds (t.removeFromRight (210)); t.removeFromRight (10); soundBtn.setBounds (t.removeFromLeft (juce::jmin (280, t.getWidth()))); r.removeFromTop (6); partArea = r; layoutPart();
            }
            else if (s)
            {
                wave.setBounds (r.removeFromTop (juce::jmin (190, r.getHeight() / 3))); r.removeFromTop (10); auto b = r.removeFromTop (32); const int w = (b.getWidth() - 32) / 5; for (auto* x : { &playBtn, &replaceBtn, &wavBtn, &moveBtn, &deleteBtn }) { x->setBounds (b.removeFromLeft (w)); b.removeFromLeft (8); }
                r.removeFromTop (12); sampleText.setBounds (r.removeFromTop (40)); r.removeFromTop (6); sampleFields.setBounds (r.removeFromTop (juce::jmax (46, sampleFields.idealHeight (r.getWidth())))); memory.setBounds (r.removeFromTop (22));
            }
            else { songFields.setBounds (r.removeFromTop (songFields.idealHeight (r.getWidth()))); r.removeFromTop (6); songView.setBounds (r); songSteps.setSize (r.getWidth() - 12, juce::jmax (10, songSteps.idealHeight (r.getWidth() - 12))); }
        }

        NanoUi::SegmentBar filter { juce::StringArray { "Alle", "ESX-1", "electribe 2 / sampler" } }, tabs { juce::StringArray { "-" } }, bars { juce::StringArray { "-" } }, lower { juce::StringArray { "Part", "Effekte" } };
        juce::TextButton openBtn, back, undoBtn, redoBtn, saveBtn, moreBtn, patternMenu, soundBtn, playBtn, replaceBtn, wavBtn, moveBtn, deleteBtn, addBtn, addBankBtn, batchBtn; juce::ToggleButton onlyUsed;
        juce::Label message, title, tempoLabel, partLabel, sampleText, memory; juce::TextEditor search, nameBox, tempoBox, report; juce::Viewport mapView, partView, songView; Map map; RowList list; StepGrid grid; Wave wave; FieldGrid patFields, partFields, stepFields, sampleFields, songFields, songSteps;
        Korg::Project project; std::unique_ptr<Tribe::Document> doc; Player player; std::unique_ptr<juce::FileChooser> chooser; std::vector<int> tabIds; Tribe::Bytes clip; juce::String shownName, shownTempo; MemoryView memoryView; BatchView batch; bool batching = false; int tab = 0, pat = 0, smp = 0, sng = 0, songLen = 0;
    };
}
