#pragma once
#include "AppActions.h"
#include "Ui.h"

// ================================================================ UEBERSICHT
// Auf einen Blick: laeuft alles, was ist zu tun, wohin geht es. Einstellungen stehen in SettingsPage.h
class StartPage : public Ui::Page
{
public:
    enum class Target { splash, look, controller, kick, nova, updates };

    StartPage (AppSettings& s, Updater& u, AppActions& a, std::function<void()> launch, std::function<void()> testSplash, std::function<void()> updateNow, std::function<void (Target)> open)
        : Ui::Page (de ("Übersicht"), de ("Dein FL Tool auf einen Blick.")), settings (s), updater (u), actions (a), goTo (std::move (open))
    {
        go.setButtonText ("FL Studio starten"); go.getProperties().set ("hot", true); go.onClick = std::move (launch);
        test.setButtonText ("Startbildschirm testen"); test.onClick = std::move (testSplash);
        now.setButtonText ("Jetzt aktualisieren"); now.getProperties().set ("hot", true); now.onClick = std::move (updateNow);
        later.setButtonText (de ("Später erinnern"));
        later.onClick = [this] { settings.updateSnoozeUntil = juce::Time::currentTimeMillis() + 24LL * 3600 * 1000; settings.save(); refresh(); };      // morgen wieder
        exportBtn.setButtonText (de ("Exportieren …")); exportBtn.onClick = [this] { actions.exportSetup(); };
        importBtn.setButtonText (de ("Importieren …")); importBtn.onClick = [this] { actions.importSetup(); };
        for (auto* b : { &go, &test, &now, &later, &exportBtn, &importBtn }) board.addAndMakeVisible (b);

        struct Q { const char* name; const char* text; Theme::Symbol symbol; juce::uint32 colour; Target target; };
        for (auto& q : { Q { "Startbildschirm", "Bild und Ton", Theme::Symbol::display, 0xffbf5af2, Target::splash }, Q { "FL-Design", "Themes für FL", Theme::Symbol::palette, 0xffff9f0a, Target::look },
                         Q { "Controller", "nanoKONTROL2", Theme::Symbol::sliders, 0xff30d158, Target::controller }, Q { "Kick Builder", "Kicks bauen", Theme::Symbol::kick, 0xffff375f, Target::kick },
                         Q { "NovaStage", "Live spielen", Theme::Symbol::bars, 0xff00c7e6, Target::nova } })
        {
            auto* t = quick.add (new QuickTile (de (q.name), de (q.text), q.symbol, juce::Colour (q.colour)));
            t->onClick = [this, target = q.target] { goTo (target); }; board.addAndMakeVisible (t);
        }
        const char* names[] = { "FL Studio", "NanoKonfig", "FL-Design", "Updates" };
        for (int i = 0; i < 4; ++i) { auto* t = status.add (new StatusTile (names[i])); board.addAndMakeVisible (t); }
        status[0]->button.onClick = [this] { actions.chooseFL(); }; status[1]->button.onClick = [this] { actions.installNano(); };
        status[2]->button.onClick = [this] { actions.installTheme(); }; status[3]->button.onClick = [this] { goTo (Target::updates); };
        board.page = this; form.addFooter (&board, 700);
        refresh();
    }

    void refresh()
    {
        showUpdate = updater.updateAvailable() && updater.getState() == Updater::State::available && juce::Time::currentTimeMillis() > settings.updateSnoozeUntil;
        now.setVisible (showUpdate); later.setVisible (showUpdate);
        if (showUpdate)
        {
            auto& r = updater.getRelease(); const auto first = r.notes.upToFirstOccurrenceOf ("\n", false, false).trimCharactersAtStart ("#*- ").trim();
            updateText = de ("Installiert: ") + UpdateConfig::installedVersion() + de ("  ·  Neu: ") + r.version + (first.isNotEmpty() ? de ("  ·  ") + first : juce::String());
        }
        const auto fl = actions.fl(), nano = actions.nano(), look = actions.theme();
        status[0]->set (fl); status[1]->set (nano); status[2]->set (look);
        using S = Updater::State; const auto st = updater.getState(); const bool fresh = updater.updateAvailable();
        status[3]->set ({ st == S::upToDate, false, st == S::idle ? de ("Noch nicht geprüft") : updater.getMessage(), de ("Version ") + UpdateConfig::installedVersion(), fresh ? de ("Ansehen") : de ("Öffnen") });
        status[3]->neutral = st == S::idle || st == S::checking || st == S::offline;
        go.setEnabled (fl.ok);
        todo = (fl.ok ? 0 : 1) + (nano.ok ? 0 : 1) + (look.ok ? 0 : 1);
        history = { { de ("FL Tool"), de ("Version ") + UpdateConfig::installedVersion() + de ("  ·  geprüft ") + AppActions::date (checked()) },
                    { "NanoKonfig", nano.missing ? de ("Noch nicht installiert.") : AppActions::stamp (AppActions::scriptFile()) },
                    { "FL-Design", look.missing ? de ("Noch nicht in FL") : AppActions::stamp (actions.themeFile()) } };
        form.addFooter (&board, board.heightFor (juce::jmax (300, contentArea().getWidth() - 14)));
        board.resized(); board.repaint(); relayout();
    }

private:
    juce::Time checked() const { auto t = updater.getLastCheck(); return t.toMilliseconds() == 0 && settings.updateLastCheck > 0 ? juce::Time (settings.updateLastCheck) : t; }

    juce::Rectangle<int> contentArea() const override
    {
        auto r = getLocalBounds().withTrimmedTop (88).withTrimmedLeft (36).withTrimmedBottom (18);
        return r.withWidth (juce::jlimit (300, 1000, r.getWidth() - (settings.charmSide == 2 ? 118 : 22)));      // rechts haengt der Becher
    }

    // Zustand eines Teils: Punkt, Titel, Text, Knopf
    struct StatusTile : juce::Component
    {
        explicit StatusTile (const juce::String& t) : title (t) { addAndMakeVisible (button); }
        void set (const AppActions::Status& s) { state = s; neutral = false; button.setButtonText (s.action); setTooltipText(); repaint(); }
        void setTooltipText() { button.setTooltip (state.detail); }
        void resized() override { button.setBounds (getLocalBounds().reduced (14, 0).removeFromRight (116).withSizeKeepingCentre (116, 28)); }
        void paint (juce::Graphics& g) override
        {
            Theme::paintCard (g, getLocalBounds().toFloat());
            auto r = getLocalBounds().withTrimmedLeft (14).withTrimmedRight (138);
            const auto c = state.ok ? Theme::ok : neutral ? Theme::dim : Theme::warn;
            g.setColour (c.withAlpha (0.18f)); g.fillEllipse (juce::Rectangle<float> (18, 18).withCentre ({ (float) r.getX() + 9.0f, (float) getHeight() * 0.5f }));
            g.setColour (c); g.fillEllipse (juce::Rectangle<float> (8, 8).withCentre ({ (float) r.getX() + 9.0f, (float) getHeight() * 0.5f }));
            r.removeFromLeft (28); const bool more = state.detail.isNotEmpty(); r = r.withSizeKeepingCentre (r.getWidth(), more ? 52 : 36);
            g.setColour (Theme::chrome); g.setFont (juce::FontOptions (14.5f, juce::Font::bold)); g.drawText (Lang::tr (title), r.removeFromTop (19), juce::Justification::centredLeft, true);
            g.setColour (state.ok || neutral ? Theme::chrome.withAlpha (0.75f) : Theme::warn); g.setFont (juce::FontOptions (13.0f)); g.drawText (Lang::tr (state.text), r.removeFromTop (17), juce::Justification::centredLeft, true);
            if (more) { g.setColour (Theme::dim); g.setFont (juce::FontOptions (12.0f)); g.drawText (state.detail, r.removeFromTop (16), juce::Justification::centredLeft, true); }
        }
        juce::String title; AppActions::Status state; bool neutral = false; juce::TextButton button;
    };
    struct QuickTile : juce::Button
    {
        QuickTile (const juce::String& n, const juce::String& t, Theme::Symbol s, juce::Colour c) : juce::Button (n), text (t), symbol (s), colour (c) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto move = Motion::touch (*this, over, down); Motion::shrink (g, *this, move);
            auto r = getLocalBounds().toFloat(); Theme::paintCard (g, r); g.setColour (juce::Colours::white.withAlpha (0.05f * move.glow)); g.fillRoundedRectangle (r, Theme::cardRadius);
            auto in = r.reduced (14.0f, 13.0f); Theme::drawSymbol (g, symbol, in.removeFromTop (28.0f).removeFromLeft (28.0f), colour); in.removeFromTop (9.0f);
            g.setColour (Theme::chrome); g.setFont (juce::FontOptions (14.0f, juce::Font::bold)); g.drawText (Lang::tr (getName()), in.removeFromTop (17.0f), juce::Justification::centredLeft, true);
            g.setColour (Theme::dim); g.setFont (juce::FontOptions (12.5f)); g.drawText (Lang::tr (text), in.removeFromTop (16.0f), juce::Justification::centredLeft, true);
        }
        juce::String text; Theme::Symbol symbol; juce::Colour colour;
    };

    struct Board : juce::Component
    {
        static constexpr int gap = 12, head = 26, heroH = 112, statusH = 70, quickH = 100, setupH = 118, bannerH = 66;
        StartPage* page = nullptr;
        juce::Rectangle<int> banner, hero, setup, recent; int statusY = 0, quickY = 0, setupY = 0;
        static int statusCols (int w) { return w >= 620 ? 2 : 1; }
        int place (int w)
        {
            int y = 0;
            if (page->showUpdate) { banner = { 0, y, w, bannerH }; y += bannerH + gap; }
            hero = { 0, y, w, heroH }; y += heroH + 16;
            statusY = y; y += head; const int rows = 4 / statusCols (w); y += rows * statusH + (rows - 1) * gap + 16;
            quickY = y; y += head + quickH + 16;
            setupY = y; y += head; const int half = (w - gap) / 2; setup = { 0, y, half, setupH }; recent = { half + gap, y, w - half - gap, setupH }; y += setupH;
            return y + 4;
        }
        int heightFor (int w) { return place (w); }
        void resized() override
        {
            if (page == nullptr) return;
            const int w = getWidth(); place (w);
            if (page->showUpdate) { auto r = banner.reduced (14, 16); page->now.setBounds (r.removeFromRight (160)); r.removeFromRight (8); page->later.setBounds (r.removeFromRight (130)); }
            auto h = hero.reduced (18, 18).removeFromRight (214); page->go.setBounds (h.removeFromTop (40)); h.removeFromTop (8); page->test.setBounds (h.removeFromTop (28));
            const int cols = statusCols (w), cw = (w - gap * (cols - 1)) / cols;
            for (int i = 0; i < page->status.size(); ++i) page->status[i]->setBounds ((i % cols) * (cw + gap), statusY + head + (i / cols) * (statusH + gap), cw, statusH);
            const int n = page->quick.size(), qw = (w - gap * (n - 1)) / n;
            for (int i = 0; i < n; ++i) page->quick[i]->setBounds (i * (w + gap) / n, quickY + head, qw, quickH);
            auto s = setup.reduced (16, 14).removeFromBottom (30); page->exportBtn.setBounds (s.removeFromLeft ((s.getWidth() - 8) / 2)); s.removeFromLeft (8); page->importBtn.setBounds (s);
        }
        void paint (juce::Graphics& g) override
        {
            if (page == nullptr) return;
            auto title = [&g, this] (const juce::String& t, int y) { g.setColour (Theme::chrome.withAlpha (0.92f)); g.setFont (juce::FontOptions (14.0f, juce::Font::bold)); g.drawText (t, 4, y, getWidth() - 8, 18, juce::Justification::centredLeft); };
            if (page->showUpdate)
            {
                Theme::paintCard (g, banner.toFloat()); g.setColour (Theme::red.withAlpha (0.55f)); g.drawRoundedRectangle (banner.toFloat().reduced (0.5f), Theme::cardRadius - 0.5f, 1.0f);
                auto r = banner.reduced (18, 14).withTrimmedRight (300); g.setColour (Theme::chrome); g.setFont (juce::FontOptions (14.5f, juce::Font::bold)); g.drawText (de ("Ein neues Update ist verfügbar"), r.removeFromTop (19), juce::Justification::centredLeft, true);
                g.setColour (Theme::dim); g.setFont (juce::FontOptions (13.0f)); g.drawText (page->updateText, r.removeFromTop (18), juce::Justification::centredLeft, true);
            }
            Theme::paintCard (g, hero.toFloat());
            {
                auto r = hero.reduced (22, 18).withTrimmedRight (232); auto mark = Theme::flToolMark();
                g.setColour (Theme::red); auto top = r.removeFromTop (18).toFloat();
                if (mark.isValid()) g.drawImage (mark, top, juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid, true);
                r.removeFromTop (9); g.setColour (Theme::chrome); g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
                g.drawText (page->todo == 0 ? de ("Alles bereit.") : page->todo == 1 ? de ("Noch ein Schritt offen.") : juce::String (page->todo) + de (" Schritte sind noch offen."), r.removeFromTop (22), juce::Justification::centredLeft, true);
                g.setColour (Theme::dim); g.setFont (juce::FontOptions (12.5f));
                g.drawFittedText (page->todo == 0 ? de ("Nach dem Start läuft das FL Tool im Hintergrund weiter und kommt zurück, sobald du FL beendest.") : de ("Unten siehst du, was noch fehlt. Ein Klick auf den Knopf daneben erledigt es."),
                                  r.withHeight (32), juce::Justification::topLeft, 2, 1.0f);
            }
            title (de ("Systemstatus"), statusY); title (de ("Schnellzugriff"), quickY); title (de ("Setup verwalten"), setupY);
            Theme::paintCard (g, setup.toFloat()); Theme::paintCard (g, recent.toFloat());
            auto s = setup.reduced (16, 14); g.setColour (Theme::chrome); g.setFont (juce::FontOptions (14.5f)); g.drawText (de ("Dein Setup als Datei"), s.removeFromTop (19), juce::Justification::centredLeft, true);
            g.setColour (Theme::dim); g.setFont (juce::FontOptions (12.5f)); g.drawFittedText (de ("Theme, Startbildschirm, Effekte und nano-Belegung – zum Sichern oder Teilen."), s.removeFromTop (32), juce::Justification::topLeft, 2, 1.0f);
            auto l = recent.reduced (16, 12); g.setColour (Theme::chrome); g.setFont (juce::FontOptions (14.5f)); g.drawText (de ("Letzte Aktualisierungen"), l.removeFromTop (22), juce::Justification::centredLeft, true);
            for (auto& [n, v] : page->history)
            {
                auto row = l.removeFromTop (24); g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRect (row.getX(), row.getY(), row.getWidth(), 1);
                g.setColour (Theme::dim); g.setFont (juce::FontOptions (13.0f)); g.drawText (Lang::tr (n), row.removeFromLeft (82), juce::Justification::centredLeft, true);
                g.setColour (Theme::chrome.withAlpha (0.85f)); g.drawText (v, row, juce::Justification::centredRight, true);
            }
        }
    };

    AppSettings& settings; Updater& updater; AppActions& actions; std::function<void (Target)> goTo;
    bool showUpdate = false; int todo = 0; juce::String updateText; std::vector<std::pair<juce::String, juce::String>> history;
    juce::TextButton go, test, now, later, exportBtn, importBtn;
    juce::OwnedArray<StatusTile> status; juce::OwnedArray<QuickTile> quick;
    Board board;
};
