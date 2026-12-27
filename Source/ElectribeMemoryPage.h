#pragma once
#include "ElectribeMemory.h"

// Memory X im Electribe Manager: Speicher ansehen, Stufe waehlen, Vorschau pruefen, optimierte Kopie erstellen. Dazu Sample-Bank und mehrere Projekte auf einmal.
// Wird von ElectribePage.h eingebunden (nutzt dort Store, Player, Wave).
namespace TribeUi
{
    inline juce::String mb (juce::int64 b) { return juce::String ((double) b / 1048576.0, 1).replaceCharacter ('.', Lang::english() ? '.' : ','); }
    inline double secondsFor (bool esx, juce::int64 bytes) { return (double) bytes / 2.0 / (esx ? 44100.0 : 48000.0); }

    // Balken: grau = jetzt, pink = danach
    struct MemoryBar : juce::Component
    {
        juce::int64 now = 0, then = 0, total = 1; bool esx = true;
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat(); g.setColour (Theme::card); g.fillRoundedRectangle (r, 10.0f); r.reduce (14, 9); auto top = r.removeFromTop (20), bar = r.removeFromTop (10), low = r.withTrimmedTop (4);
            g.setColour (Theme::chrome); g.setFont (juce::FontOptions (14.0f, juce::Font::bold)); g.drawText (mb (now) + de (" von ") + mb (total) + de (" MB belegt"), top, juce::Justification::centredLeft); const bool less = then < now;
            g.setColour (less ? Theme::ok : Theme::dim); g.drawText (less ? de ("danach ") + mb (then) + " MB  (" + u8 ("−") + juce::String (juce::roundToInt (100.0 * (double) (now - then) / (double) juce::jmax ((juce::int64) 1, now))) + " %)" : de ("hier ist nichts zu holen"), top, juce::Justification::centredRight);
            auto fill = [&] (juce::int64 v, juce::Colour c) { g.setColour (c); g.fillRoundedRectangle (bar.withWidth (juce::jmax (4.0f, bar.getWidth() * (float) juce::jlimit (0.0, 1.0, (double) v / (double) total))), 5.0f); };
            fill (total, juce::Colours::white.withAlpha (0.08f)); fill (now, juce::Colours::white.withAlpha (0.28f)); fill (then, now > total && then > total ? Theme::warn : Theme::red);
            g.setColour (Theme::dim); g.setFont (juce::FontOptions (12.0f)); const auto free0 = juce::roundToInt (secondsFor (esx, juce::jmax ((juce::int64) 0, total - now))), free1 = juce::roundToInt (secondsFor (esx, juce::jmax ((juce::int64) 0, total - then)));
            g.drawText (de ("Frei: ") + juce::String (free0) + " s" + (less ? u8 ("  →  ") + juce::String (free1) + " s" : juce::String()) + de (" (Mono, ") + (! esx ? "48" : Lang::english() ? "44.1" : "44,1") + " kHz)", low, juce::Justification::centredLeft); if (now > total) { g.setColour (Theme::warn); g.drawText (de ("Zu voll für das Gerät!"), low, juce::Justification::centredRight); }
        }
    };
    // Grosser Auswahlknopf mit zweiter Zeile
    struct BigChoice : juce::Component, juce::SettableTooltipClient
    {
        juce::String title, text, gain; bool on = false; std::function<void()> onClick;
        BigChoice() { setMouseCursor (juce::MouseCursor::PointingHandCursor); setRepaintsOnMouseActivity (true); }
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().reduced (0.75f); g.setColour (on ? Theme::red.withAlpha (0.16f) : Theme::card.brighter (isMouseOver() ? 0.06f : 0.0f)); g.fillRoundedRectangle (r, 10.0f); g.setColour (on ? Theme::red : juce::Colours::white.withAlpha (0.09f)); g.drawRoundedRectangle (r, 10.0f, on ? 1.6f : 1.0f);
            r.reduce (12, 7); auto t = r.removeFromTop (18); g.setColour (Theme::ok); g.setFont (juce::FontOptions (12.5f, juce::Font::bold)); g.drawText (gain, t, juce::Justification::centredRight); g.setColour (Theme::chrome); g.setFont (juce::FontOptions (13.5f, juce::Font::bold)); g.drawText (title, t, juce::Justification::centredLeft, true); g.setColour (Theme::dim); g.setFont (juce::FontOptions (11.5f)); g.drawFittedText (text, r.toNearestInt(), juce::Justification::topLeft, 2);
        }
        void mouseUp (const juce::MouseEvent& e) override { if (contains (e.getPosition()) && onClick) onClick(); }
    };
    // Tabelle mit Haken
    class CheckTable : public juce::Component
    {
    public:
        struct Row { int id = 0; bool on = true, canTick = true; juce::String name, what, value; juce::Colour colour = Theme::dim; };
        std::function<void (int)> onTick, onSelect; int selected = -1;
        CheckTable() { view.setViewedComponent (&body, false); view.setScrollBarsShown (true, false); addAndMakeVisible (view); body.owner = this; }
        void setRows (std::vector<Row> r) { rows = std::move (r); resized(); body.repaint(); }
        const std::vector<Row>& getRows() const { return rows; }
        juce::String emptyText;
        void paint (juce::Graphics& g) override { g.setColour (Theme::card); g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f); if (rows.empty()) { g.setColour (Theme::dim); g.setFont (juce::FontOptions (13.0f)); g.drawFittedText (emptyText, getLocalBounds().reduced (20), juce::Justification::centred, 3); } }
        void resized() override { view.setBounds (getLocalBounds().reduced (4, 6)); body.setSize (view.getWidth() - 10, juce::jmax (1, (int) rows.size() * 26)); }
        void click (int row, bool tick) { if (! juce::isPositiveAndBelow (row, (int) rows.size())) return; auto& r = rows[(size_t) row]; if (tick && r.canTick) { if (onTick) onTick (r.id); } else { selected = r.id; body.repaint(); if (onSelect) onSelect (r.id); } }
    private:
        struct Body : juce::Component
        {
            CheckTable* owner = nullptr;
            void paint (juce::Graphics& g) override
            {
                const auto clip = g.getClipBounds(); for (int i = juce::jmax (0, clip.getY() / 26); i < (int) owner->rows.size() && i * 26 < clip.getBottom(); ++i)
                {
                    auto& r = owner->rows[(size_t) i]; auto a = juce::Rectangle<float> (0, (float) i * 26.0f, (float) getWidth(), 26.0f); if (r.id == owner->selected) { g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (a.reduced (2, 1), 6.0f); }
                    auto box = a.removeFromLeft (34).withSizeKeepingCentre (15, 15); if (r.canTick) { g.setColour (r.on ? Theme::red : juce::Colours::white.withAlpha (0.14f)); g.fillRoundedRectangle (box, 4.0f); if (r.on) { juce::Path p; p.startNewSubPath (box.getX() + 3.6f, box.getCentreY()); p.lineTo (box.getX() + 6.4f, box.getBottom() - 4.2f); p.lineTo (box.getRight() - 3.4f, box.getY() + 4.4f); g.setColour (juce::Colours::white); g.strokePath (p, juce::PathStrokeType (1.7f)); } }
                    g.setFont (juce::FontOptions (12.5f)); g.setColour (Theme::chrome); a.removeFromRight (10); g.drawText (r.value, a.removeFromRight (150), juce::Justification::centredRight, true); g.drawText (r.name, a.removeFromLeft (juce::jmin (190.0f, a.getWidth() * 0.36f)), juce::Justification::centredLeft, true); g.setColour (r.colour); g.drawText (r.what, a.withTrimmedLeft (8), juce::Justification::centredLeft, true);
                }
            }
            void mouseUp (const juce::MouseEvent& e) override { if (! e.mouseWasDraggedSinceMouseDown()) owner->click (e.y / 26, e.x < 34); }
        } body;
        juce::Viewport view; std::vector<Row> rows;
    };

    // ================================================================ Reiter "Memory X" im geoeffneten Projekt
    class MemoryView : public juce::Component
    {
    public:
        std::function<juce::String (Tribe::Document&, const TribeMem::Plan&, const TribeMem::Moves&)> onCopy;       // legt das neue Projekt an, leer = gut
        std::function<void (const juce::String&, bool)> onSay; std::function<void (int)> onBank;                     // Bank liegt auf diesem Platz
        std::function<void (const juce::AudioBuffer<float>&, double)> onPlay; std::function<void()> onBeforeBank;

        MemoryView()
        {
            for (auto* c : std::initializer_list<juce::Component*> { &mode, &bar, &table, &unused, &tail, &front, &twins, &mono, &rate, &rateLabel, &before, &after, &create, &hint, &bankName, &bankWave, &bankInfo, &none }) addChildComponent (c); for (auto& b : big) addChildComponent (b);
            mode.onChange = [this] (int) { rebuild(); }; const char* t[] = { "Beste Qualität", "Ausgewogen", "Maximal Platz", "Eigene" }; const char* s[] = { "Ohne Klangverlust: nur Unbenutztes, Stille und Doppeltes weg", "Dazu 22/32 kHz, wo kaum Höhen verloren gehen", "Dazu Mono und höchstens 32 kHz. Höhen werden hörbar weniger", "Selbst einstellen, was passieren soll" };
            for (int i = 0; i < 4; ++i) { big[(size_t) i].title = de (t[i]); big[(size_t) i].text = de (s[i]); big[(size_t) i].onClick = [this, i] { choose (i); }; }
            unused.setButtonText (de ("Unbenutzte weg")); tail.setButtonText (de ("Stille am Ende")); front.setButtonText (de ("Stille am Anfang")); front.setTooltip (de ("Der Klang startet dadurch früher. Bei Loops und Grooves lieber aus lassen.")); twins.setButtonText (de ("Doppelte")); mono.setButtonText (de ("Stereo zu Mono")); for (auto* b : { &unused, &tail, &front, &twins, &mono }) b->onClick = [this] { read(); rebuild(); };
            rate.onChange = [this] (int) { read(); rebuild(); }; Ui::caption (rateLabel, 12.0f); rateLabel.setText (de ("Abtastrate"), juce::dontSendNotification); rateLabel.setJustificationType (juce::Justification::centredLeft); Ui::caption (hint, 12.0f); hint.setJustificationType (juce::Justification::centredLeft); Ui::caption (bankInfo, 12.5f, Theme::chrome); Ui::caption (none, 13.0f); none.setJustificationType (juce::Justification::centred);
            table.onTick = [this] (int id) { if (isBank()) { if (picked.erase (id) == 0) picked.insert (id); } else if (exempt.erase (id) == 0) exempt.insert (id); rebuild(); }; table.onSelect = [this] (int) { buttons(); };
            before.setButtonText (de ("▶ Vorher")); after.setButtonText (de ("▶ Nachher")); before.onClick = [this] { listen (false); }; after.onClick = [this] { listen (true); }; create.getProperties().set ("hot", true); create.onClick = [this] { if (isBank()) buildBank(); else makeCopy(); };
            bankName.setInputRestrictions (8); bankName.setJustification (juce::Justification::centredLeft); bankName.setIndents (7, 0); bankName.setText ("BANK", false); choose (0);
        }
        void open (Tribe::Document* d) { doc = d; exempt.clear(); picked.clear(); table.selected = -1; dirty = true; mode.setSelected (0, false); }
        void markDirty() { dirty = true; }
        void refresh() { if (doc == nullptr || ! doc->hasSamples()) return; if (dirty) { juce::MouseCursor::showWaitCursor(); facts = TribeMem::measure (*doc); juce::MouseCursor::hideWaitCursor(); dirty = false; } rebuild(); }
        void choose (int p) { level = p; if (p != TribeMem::custom) { options = TribeMem::preset (p); write(); } rebuild(); }
        void setOptions (const TribeMem::Options& o) { level = TribeMem::custom; options = o; write(); rebuild(); }
        const TribeMem::Plan& getPlan() const { return plan; } const TribeMem::Facts& getFacts() const { return facts; } CheckTable& getTable() { return table; } bool isBank() const { return mode.getSelected() == 1; }
        void showBank (bool b) { mode.setSelected (b ? 1 : 0, false); rebuild(); } juce::String bankText() const { return bankInfo.getText(); }

        juce::String makeCopy()
        {
            if (doc == nullptr || plan.touched == 0) return de ("hier ist nichts zu holen"); juce::MouseCursor::showWaitCursor(); juce::String e; auto c = TribeMem::clone (*doc, e); TribeMem::Moves moves; if (c != nullptr) e = TribeMem::apply (*c, facts, plan, moves); if (e.isEmpty()) e = TribeMem::verify (*doc, *c, plan, moves);
            if (e.isEmpty() && onCopy) e = onCopy (*c, plan, moves); juce::MouseCursor::hideWaitCursor(); if (e.isNotEmpty() && onSay) onSay (e, true); return e;
        }
        juce::String buildBank()
        {
            auto* e = dynamic_cast<Tribe::Esx*> (doc); if (e == nullptr || bankError.isNotEmpty()) { if (onSay) onSay (bankError, true); return bankError; } int to = -1; for (int i = 0; i < 256 && to < 0; ++i) if (! e->sampleInfo (i).used) to = i; juce::String err; if (to < 0) err = de ("Kein freier Mono-Platz mehr.");
            if (err.isEmpty()) { doc->remember (Tribe::Document::aSample, to); err = TribeMem::writeBank (*e, bank, to, bankName.getText().trim().isEmpty() ? juce::String ("BANK") : bankName.getText().trim()); if (err.isNotEmpty()) doc->undo(); } if (err.isNotEmpty()) { if (onSay) onSay (err, true); return err; } dirty = true; picked.clear(); if (onBank) onBank (to); return {};
        }
        static juce::String slot (const Tribe::Document& d, int i) { return d.soundName (i).upToFirstOccurrenceOf (" ", false, false); }
        static juce::String describe (const Tribe::Document& d, const TribeMem::Row& r, const TribeMem::Fact& f, juce::Colour& c)
        {
            using R = TribeMem::Row; c = Theme::dim; if (r.exempt) return de ("bleibt, wie es ist (von dir ausgenommen)"); if (r.act == R::remove) return de ("in keinem Pattern benutzt, kommt raus"); if (r.act == R::twin) return de ("doppelt, Patterns nehmen ") + slot (d, r.same); if (r.act == R::keep) return f.fixed ? de ("bleibt (Loop, Slice oder Stretch)") : de ("bleibt, wie es ist");
            juce::StringArray a; if (r.cut > 0 || r.end < f.info.frames) a.add (de ("ohne Stille")); if (r.mono) a.add ("Mono"); if (std::abs (r.rate - f.info.rate) > 1.0) { a.add (r.rate > 31000 ? "32 kHz" : "22 kHz"); a.add (r.loss < -40 ? de ("klingt fast gleich") : r.loss < -28 ? de ("etwas weniger Höhen") : de ("deutlich weniger Höhen")); if (r.loss >= -28) c = Theme::warn; } return a.joinIntoString (", ");
        }
        void resized() override
        {
            auto r = getLocalBounds(); const bool ok = doc != nullptr && doc->hasSamples(), b = isBank(), esx = ok && doc->isEsx(), noBank = b && ! esx; mode.setVisible (ok); mode.setBounds (r.removeFromTop (28).withWidth (260)); r.removeFromTop (8);
            for (auto* c : std::initializer_list<juce::Component*> { &bar, &before, &after }) c->setVisible (ok && ! b); for (auto& x : big) x.setVisible (ok && ! b); const bool own = ok && ! b && level == TribeMem::custom; for (auto* c : std::initializer_list<juce::Component*> { &unused, &tail, &front, &twins, &mono, &rate, &rateLabel }) c->setVisible (own);
            for (auto* c : std::initializer_list<juce::Component*> { &bankName, &bankWave, &bankInfo }) c->setVisible (ok && b && esx); none.setVisible (noBank); table.setVisible (ok && ! noBank); create.setVisible (ok && ! noBank); hint.setVisible (ok && ! noBank); none.setBounds (r); if (noBank) return;
            auto low = r.removeFromBottom (32); r.removeFromBottom (8);
            if (b) { bankInfo.setBounds (r.removeFromTop (38)); bankWave.setBounds (r.removeFromTop (92)); r.removeFromTop (8); table.setBounds (r); bankName.setBounds (low.removeFromLeft (110)); low.removeFromLeft (10); create.setBounds (low.removeFromRight (190)); low.removeFromRight (10); hint.setBounds (low); return; }
            bar.setBounds (r.removeFromTop (66)); r.removeFromTop (8); auto k = r.removeFromTop (62); const int w = (k.getWidth() - 24) / 4; for (auto& x : big) { x.setBounds (k.removeFromLeft (w)); k.removeFromLeft (8); } r.removeFromTop (8);
            if (own) { auto o = r.removeFromTop (28); const int tw = o.getWidth() / 5; for (auto* t : { &unused, &tail, &front, &twins, &mono }) t->setBounds (o.removeFromLeft (tw)); r.removeFromTop (6); auto q = r.removeFromTop (28); rateLabel.setBounds (q.removeFromLeft (84)); rate.setBounds (q.removeFromLeft (300)); r.removeFromTop (8); }
            table.setBounds (r); before.setBounds (low.removeFromLeft (96)); low.removeFromLeft (6); after.setBounds (low.removeFromLeft (96)); low.removeFromLeft (12); create.setBounds (low.removeFromRight (210)); low.removeFromRight (10); hint.setBounds (low);
        }
    private:
        void read() { options.unused = unused.getToggleState(); options.tail = tail.getToggleState(); options.front = front.getToggleState(); options.twins = twins.getToggleState(); options.mono = mono.getToggleState(); options.rate = rate.getSelected(); }
        void write() { unused.setToggleState (options.unused, juce::dontSendNotification); tail.setToggleState (options.tail, juce::dontSendNotification); front.setToggleState (options.front, juce::dontSendNotification); twins.setToggleState (options.twins, juce::dontSendNotification); mono.setToggleState (options.mono, juce::dontSendNotification); rate.setSelected (options.rate, false); }
        void rebuild()
        {
            for (int i = 0; i < 4; ++i) big[(size_t) i].on = i == level; if (doc == nullptr || ! doc->hasSamples()) return; std::vector<CheckTable::Row> rows;
            if (isBank()) { rebuildBank(); return; }
            for (int i = 0; i < 4; ++i) { auto p = TribeMem::makePlan (*doc, facts, i < 3 ? TribeMem::preset (i) : options, exempt); if (i == level) plan = p; big[(size_t) i].gain = i == 3 && level != 3 ? juce::String() : u8 ("−") + mb (p.before - p.after) + " MB"; big[(size_t) i].repaint(); }
            bar.now = plan.before; bar.then = plan.after; bar.total = facts.total; bar.esx = doc->isEsx(); bar.repaint(); auto sorted = plan.rows; std::stable_sort (sorted.begin(), sorted.end(), [] (auto& a, auto& b) { return a.saved() != b.saved() ? a.saved() > b.saved() : a.before > b.before; });
            for (auto& r : sorted) { CheckTable::Row t; t.id = r.slot; t.on = ! r.exempt; t.canTick = r.exempt || r.act != TribeMem::Row::keep; auto& f = facts.samples.at (r.slot); t.name = slot (*doc, r.slot) + "  " + f.info.name; t.what = describe (*doc, r, f, t.colour); auto kb = [] (juce::int64 b) { return juce::String (juce::roundToInt ((double) b / 1024.0)); }; t.value = r.saved() > 0 ? kb (r.before) + u8 (" → ") + kb (r.after) + " KB" : kb (r.before) + " KB"; rows.push_back (std::move (t)); }
            table.emptyText = de ("Dieses Projekt hat keine eigenen Samples."); table.setRows (std::move (rows)); int st = 0; double sec = 0; for (auto& [i, f] : facts.samples) { st += f.info.channels == 2; sec += f.info.frames / f.info.rate; }
            hint.setText (juce::String ((int) facts.samples.size() - st) + " Mono, " + juce::String (st) + " Stereo, " + juce::String (juce::roundToInt (sec)) + " s" + (facts.knowsUse ? juce::String() : de (" · ohne Patterns ist nicht klar, was benutzt wird")), juce::dontSendNotification); create.setButtonText (de ("Optimierte Kopie erstellen")); create.setEnabled (plan.touched > 0); buttons(); resized();
        }
        void rebuildBank()
        {
            none.setText (de ("Sample-Banks gibt es nur für die ESX-1. Beim electribe sampler fehlt noch eine echte Datei mit Slices, um den Aufbau sicher zu prüfen."), juce::dontSendNotification); resized(); if (! doc->isEsx()) return; std::vector<CheckTable::Row> rows; std::vector<int> ids; for (auto it = picked.begin(); it != picked.end();) it = doc->sampleInfo (*it).used ? std::next (it) : picked.erase (it); ids.assign (picked.begin(), picked.end());
            for (auto& [i, f] : facts.samples) { if (doc->isEsx() && dynamic_cast<Tribe::Esx*> (doc)->numSlices (i) > 0) continue; CheckTable::Row t; t.id = i; t.on = picked.count (i) > 0; t.name = slot (*doc, i) + "  " + f.info.name; t.what = f.info.channels == 2 ? de ("Stereo, wird Mono") : juce::String ("Mono"); t.value = juce::String (f.info.frames / f.info.rate, 2) + " s"; rows.push_back (std::move (t)); }
            std::stable_sort (rows.begin(), rows.end(), [] (auto& a, auto& b) { return a.on && ! b.on; }); table.setRows (std::move (rows)); bankError = TribeMem::makeBank (*doc, ids, bank); std::vector<float> marks; if (bankError.isEmpty()) for (auto& s : bank.slices) marks.push_back ((float) s.first / (float) bank.audio.getNumSamples()); bankWave.set (bankError.isEmpty() ? bank.audio : juce::AudioBuffer<float>(), de ("Hake unten die Samples an, die in die Bank sollen")); bankWave.marks = marks;
            bankInfo.setText (bankError.isEmpty() ? juce::String (bank.slices.size()) + de (" Samples in einer Bank, ") + juce::String (bank.audio.getNumSamples() / bank.rate, 1) + de (" s. Am Gerät: Sample einem Drum-Part geben, dann bei „SliceEdt“ die Nummer wählen.") : ids.size() < 2 ? de ("Legt mehrere kurze Samples hintereinander in ein einziges Sample. Das spart Sample-Plätze, aber keinen Speicher.") : bankError, juce::dontSendNotification);
            hint.setText (de ("Beta: am echten Gerät noch nicht getestet. Die einzelnen Samples bleiben erhalten."), juce::dontSendNotification); create.setButtonText (de ("Sample-Bank erstellen")); create.setEnabled (bankError.isEmpty());
        }
        void buttons() { const auto it = facts.samples.find (table.selected); const bool any = it != facts.samples.end(); before.setEnabled (any); bool ch = false; for (auto& r : plan.rows) ch |= any && r.slot == table.selected && r.act == TribeMem::Row::change; after.setEnabled (ch); }
        void listen (bool processed)
        {
            for (auto& r : plan.rows) if (r.slot == table.selected) { auto q = r; if (! processed) q.act = TribeMem::Row::keep; juce::AudioBuffer<float> b; if (! TribeMem::render (*doc, facts, q, b) || ! onPlay) return; const double hz = processed ? r.rate : facts.samples.at (r.slot).info.rate; onPlay (TribeMem::resample (b, hz, 48000), 48000); return; }
        }
        Tribe::Document* doc = nullptr; TribeMem::Facts facts; TribeMem::Plan plan; TribeMem::Options options; TribeMem::Bank bank; juce::String bankError; std::set<int> exempt, picked; int level = 0; bool dirty = true;
        NanoUi::SegmentBar mode { juce::StringArray { de ("Optimieren"), de ("Sample-Bank") } }, rate { juce::StringArray { "Original", de ("behutsam"), de ("stark") } }; MemoryBar bar; std::array<BigChoice, 4> big; CheckTable table; juce::ToggleButton unused, tail, front, twins, mono; juce::Label rateLabel, hint, bankInfo, none; juce::TextButton before, after, create; juce::TextEditor bankName; Wave bankWave;
    };

    // ================================================================ mehrere Projekte auf einmal
    class BatchView : public juce::Component, private juce::Timer
    {
    public:
        std::function<void()> onClose, onDone; std::function<juce::String (const juce::String&, Tribe::Document&, const TribeMem::Plan&, const TribeMem::Moves&)> onCopy; bool instant = false;     // instant: nur Tests
        BatchView()
        {
            for (auto* c : std::initializer_list<juce::Component*> { &back, &level, &table, &go, &hint }) addAndMakeVisible (c); back.setButtonText (de ("‹ Projekte")); back.onClick = [this] { stopTimer(); if (onClose) onClose(); }; go.setButtonText (de ("Optimierte Kopien erstellen")); go.getProperties().set ("hot", true); go.onClick = [this] { work = copying; next = 0; good = bad = 0; run(); };
            level.onChange = [this] (int) { rows(); }; table.onTick = [this] (int i) { items[(size_t) i].on = ! items[(size_t) i].on; rows(); }; Ui::caption (hint, 12.0f); hint.setJustificationType (juce::Justification::centredLeft); table.emptyText = de ("Noch keine Projekte mit Samples.");
        }
        void open (std::vector<Korg::Project> p) { items.clear(); for (auto& x : p) if (Store::hasData (x)) { Item i; i.project = x; items.push_back (std::move (i)); } work = measuring; next = 0; rows(); run(); }
        struct Item { Korg::Project project; std::array<TribeMem::Plan, 3> plans; juce::String error, state; bool ready = false, on = true, esx = true; juce::int64 total = 1; };
        const std::vector<Item>& getItems() const { return items; } int numGood() const { return good; } int numBad() const { return bad; } CheckTable& getTable() { return table; } void setLevel (int l) { level.setSelected (l, false); rows(); } void start() { go.onClick(); }
        void resized() override { auto r = getLocalBounds(); auto t = r.removeFromTop (32); back.setBounds (t.removeFromLeft (92)); t.removeFromLeft (12); level.setBounds (t.removeFromLeft (juce::jmin (400, t.getWidth()))); r.removeFromTop (10); auto b = r.removeFromBottom (32); go.setBounds (b.removeFromRight (220)); b.removeFromRight (10); hint.setBounds (b); r.removeFromBottom (8); table.setBounds (r); }
    private:
        enum Work { idle, measuring, copying }; Work work = idle;
        void run() { go.setEnabled (false); if (instant) while (work != idle) step(); else startTimer (20); }
        void timerCallback() override { step(); }
        void step()
        {
            if (next >= (int) items.size()) { if (work == copying) { hint.setText (juce::String (good) + de (" Kopie(n) erstellt") + (bad > 0 ? ", " + juce::String (bad) + de (" übersprungen") : juce::String()) + de (". Die Originale sind unverändert."), juce::dontSendNotification); if (onDone) onDone(); } else hint.setText (de ("Haken weg = Projekt auslassen. Die Originale bleiben immer unverändert."), juce::dontSendNotification); work = idle; stopTimer(); rows(); return; }
            auto& i = items[(size_t) next++]; juce::String e;
            if (work == measuring) { if (auto d = Store::open (i.project, e)) { if (! d->hasSamples()) e = de ("keine Samples im Projekt"); else { const auto f = TribeMem::measure (*d); for (int k = 0; k < 3; ++k) i.plans[(size_t) k] = TribeMem::makePlan (*d, f, TribeMem::preset (k)); i.total = f.total; i.esx = d->isEsx(); } } i.ready = true; i.error = e; i.on = e.isEmpty(); if (e.isNotEmpty()) Korg::log ("Memory X: " + i.project.name + ": " + e); }
            else if (i.on && i.error.isEmpty() && i.plans[(size_t) level.getSelected()].touched > 0)
            {
                auto d = Store::open (i.project, e); if (d != nullptr) { const auto f = TribeMem::measure (*d); const auto p = TribeMem::makePlan (*d, f, TribeMem::preset (level.getSelected())); TribeMem::Moves m; auto c = TribeMem::clone (*d, e); if (c != nullptr) e = TribeMem::apply (*c, f, p, m); if (e.isEmpty()) e = TribeMem::verify (*d, *c, p, m); if (e.isEmpty() && onCopy) e = onCopy (i.project.name, *c, p, m); }
                if (e.isEmpty()) { ++good; i.state = de ("✓ Kopie erstellt"); } else { ++bad; i.state = e; Korg::log ("Memory X: " + i.project.name + ": " + e); }
            }
            if (work == measuring) hint.setText (de ("Messe ") + juce::String (next) + de (" von ") + juce::String (items.size()) + u8 (" …"), juce::dontSendNotification); else hint.setText (de ("Erstelle Kopien ") + juce::String (next) + de (" von ") + juce::String (items.size()) + u8 (" …"), juce::dontSendNotification); rows();
        }
        void rows()
        {
            std::vector<CheckTable::Row> v; int todo = 0; for (size_t k = 0; k < items.size(); ++k)
            {
                auto& i = items[k]; auto& p = i.plans[(size_t) level.getSelected()]; CheckTable::Row r; r.id = (int) k; r.on = i.on; r.canTick = i.ready && i.error.isEmpty() && p.touched > 0; r.name = i.project.name; todo += r.canTick && r.on;
                if (! i.ready) r.what = u8 ("…"); else if (i.error.isNotEmpty()) { r.what = i.error; r.colour = Theme::warn; } else { r.value = mb (p.before) + u8 (" → ") + mb (p.after) + " MB"; const bool ok = i.state.startsWith (u8 ("✓")); r.what = i.state.isNotEmpty() ? i.state : p.touched == 0 ? de ("hier ist nichts zu holen") : u8 ("−") + juce::String (juce::roundToInt (100.0 * (double) (p.before - p.after) / (double) juce::jmax ((juce::int64) 1, p.before))) + " %, +" + juce::String (juce::roundToInt (secondsFor (i.esx, p.before - p.after))) + " s"; r.colour = i.state.isNotEmpty() && ! ok ? Theme::warn : Theme::ok; }
                v.push_back (std::move (r));
            }
            table.setRows (std::move (v)); go.setEnabled (work == idle && todo > 0);
        }
        std::vector<Item> items; int next = 0, good = 0, bad = 0; juce::TextButton back, go; NanoUi::SegmentBar level { juce::StringArray { de ("Beste Qualität"), de ("Ausgewogen"), de ("Maximal Platz") } }; CheckTable table; juce::Label hint;
    };
}
