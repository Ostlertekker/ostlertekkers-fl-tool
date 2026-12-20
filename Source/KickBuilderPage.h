#pragma once
#include <JuceHeader.h>
#include "Ui.h"
#include "License.h"

// ================================================================ KICK BUILDER (kostenpflichtig)
// Ohne Lizenz: Freischalt-Seite (Lizenz aktivieren, im BWK-Discord kaufen, Konto).
// Mit Lizenz: freigeschaltet. Die Lizenz haengt am Konto: nach Neuinstallation oder auf einem anderen
// Rechner einfach anmelden - sie wird vom Server wiederhergestellt.
namespace KickUi
{
    // kleiner Fortschrittskreis (wie macOS)
    struct Spinner : juce::Component, private juce::Timer
    {
        void setActive (bool a) { active = a; if (a) startTimerHz (30); else stopTimer(); repaint(); }
        void paint (juce::Graphics& g) override
        {
            if (! active) return;
            auto r = getLocalBounds().toFloat().withSizeKeepingCentre (16.0f, 16.0f);
            juce::Path p;
            p.addCentredArc (r.getCentreX(), r.getCentreY(), 7.0f, 7.0f, angle, 0.0f, juce::MathConstants<float>::pi * 1.4f, true);
            g.setColour (Theme::chrome.withAlpha (0.8f));
            g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        void timerCallback() override { angle += 0.25f; repaint(); }
        bool active = false;
        float angle = 0.0f;
    };

    // Ein Dialog fuer Anmelden, Konto erstellen und Lizenz aktivieren
    class Dialog : public juce::Component
    {
    public:
        enum class Mode { login, create, activate };

        Dialog (License::Manager& m, Mode md, std::function<void()> onSuccess)
            : manager (m), mode (md), success (std::move (onSuccess))
        {
            auto setupField = [this] (juce::TextEditor& e, const juce::String& hint)
            {
                e.setTextToShowWhenEmpty (hint, Theme::dim);
                e.setJustification (juce::Justification::centredLeft);
                e.setFont (juce::FontOptions (14.0f));
                e.onReturnKey = [this] { submit(); };
                addAndMakeVisible (e);
            };
            Ui::caption (info, 12.5f);
            Ui::caption (status, 12.5f, Theme::warn);
            addAndMakeVisible (info);
            addAndMakeVisible (status);
            addAndMakeVisible (spinner);
            if (mode == Mode::activate)
            {
                title = de ("Lizenz aktivieren");
                info.setText (de ("Gib den Lizenzschlüssel ein, den du von OSTLERTEKKER bekommen hast (KB-…)."), juce::dontSendNotification);
                setupField (first, "KB-XXXXX-XXXXX-XXXXX-XXXXX-XXXXX");
                first.setInputRestrictions (40);
                go.setButtonText (de ("Jetzt aktivieren"));
            }
            else
            {
                setupField (first, de ("Benutzername"));
                first.setInputRestrictions (24, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-");
                setupField (second, de ("Passwort"));
                second.setPasswordCharacter ((juce::juce_wchar) 0x2022);
                second.setInputRestrictions (128);
                switchBtn.onClick = [this] { mode = mode == Mode::create ? Mode::login : Mode::create; applyMode(); };
                addAndMakeVisible (switchBtn);
                applyMode();
            }
            go.getProperties().set ("hot", true);
            go.onClick = [this] { submit(); };
            cancel.setButtonText (de ("Abbrechen"));
            cancel.onClick = [this] { close(); };
            addAndMakeVisible (go);
            addAndMakeVisible (cancel);
            setSize (440, mode == Mode::activate ? 220 : 286);
        }

        juce::String title;

        void applyMode()
        {
            bool create = mode == Mode::create;
            title = create ? de ("Konto erstellen") : de ("Anmelden");
            info.setText (create ? de ("Deine Lizenz wird an dieses Konto gebunden – so bekommst du sie nach einer Neuinstallation oder auf einem anderen Rechner zurück.")
                                 : de ("Mit deinem FL-Tool-Konto anmelden."), juce::dontSendNotification);
            second.setTextToShowWhenEmpty (create ? de ("Passwort (mindestens 8 Zeichen)") : de ("Passwort"), Theme::dim);
            go.setButtonText (create ? de ("Konto erstellen") : de ("Anmelden"));
            switchBtn.setButtonText (create ? de ("Schon ein Konto? Anmelden") : de ("Neu hier? Konto erstellen"));
            status.setText ({}, juce::dontSendNotification);
            if (auto* dw = findParentComponentOfClass<juce::DialogWindow>()) dw->setName (Lang::tr (title));
            repaint();
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (Theme::panel);
            g.setColour (Theme::chrome);
            g.setFont (juce::FontOptions (17.0f).withStyle ("Heavy"));
            g.drawText (Lang::tr (title), 24, 20, getWidth() - 48, 24, juce::Justification::centredLeft);
            if (done)
            {
                auto c = getLocalBounds().toFloat().withTrimmedTop (56.0f).withTrimmedBottom (64.0f);
                auto tick = c.removeFromTop (44.0f).withSizeKeepingCentre (40.0f, 40.0f);
                g.setColour (Theme::ok);
                g.fillEllipse (tick);
                juce::Path p;
                p.startNewSubPath (tick.getX() + 11, tick.getCentreY());
                p.lineTo (tick.getX() + 17, tick.getCentreY() + 6);
                p.lineTo (tick.getRight() - 10, tick.getY() + 13);
                g.setColour (juce::Colours::white);
                g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour (Theme::chrome);
                g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
                g.drawText (Lang::tr (de ("Kick Builder erfolgreich freigeschaltet.")), c.removeFromTop (30.0f), juce::Justification::centred);
            }
        }

        // Cursor gleich ins erste Feld (wie bei macOS-Dialogen)
        void visibilityChanged() override
        {
            if (isShowing())
                juce::Timer::callAfterDelay (120, [safe = juce::Component::SafePointer<Dialog> (this)]
                {
                    if (safe != nullptr && safe->first.isShowing()) safe->first.grabKeyboardFocus();
                });
        }
        void parentHierarchyChanged() override { visibilityChanged(); }

        bool keyPressed (const juce::KeyPress& k) override
        {
            if (done && (k == juce::KeyPress::returnKey || k == juce::KeyPress::escapeKey)) { submit(); return true; }
            return false;
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (24, 0);
            r.removeFromTop (52);
            info.setBounds (r.removeFromTop (34));
            r.removeFromTop (6);
            first.setBounds (r.removeFromTop (32));
            if (mode != Mode::activate)
            {
                r.removeFromTop (8);
                second.setBounds (r.removeFromTop (32));
                r.removeFromTop (4);
                switchBtn.setBounds (r.removeFromTop (20));
            }
            r.removeFromTop (8);
            status.setBounds (r.removeFromTop (32));
            auto buttons = getLocalBounds().reduced (24, 0).removeFromBottom (58).removeFromTop (34);
            go.setBounds (buttons.removeFromRight (160));
            buttons.removeFromRight (8);
            cancel.setBounds (buttons.removeFromRight (110));
            spinner.setBounds (buttons.removeFromRight (30));
        }

    private:
        void submit()
        {
            if (done) { close(); if (success) success(); return; }
            if (manager.busy) return;
            status.setText ({}, juce::dontSendNotification);
            auto a = first.getText().trim();
            if (a.isEmpty()) { first.grabKeyboardFocus(); return; }
            setWorking (true);
            auto safe = juce::Component::SafePointer<Dialog> (this);
            auto finish = [safe] (juce::String error)
            {
                if (safe == nullptr) return;
                safe->setWorking (false);
                if (error.isNotEmpty()) { safe->status.setText (License::message (error), juce::dontSendNotification); return; }
                if (safe->mode == Mode::activate)
                {
                    safe->done = true;                                    // Erfolgsanzeige im Dialog
                    for (auto* c : { (juce::Component*) &safe->info, (juce::Component*) &safe->first, (juce::Component*) &safe->status,
                                     (juce::Component*) &safe->cancel, (juce::Component*) &safe->switchBtn })
                        c->setVisible (false);
                    safe->go.setButtonText (de ("Fertig"));
                    safe->setWantsKeyboardFocus (true);
                    safe->grabKeyboardFocus();                            // Enter/Esc schliesst
                    safe->repaint();
                    return;
                }
                auto cb = safe->success;
                safe->close();
                if (cb) cb();
            };
            if (mode == Mode::activate) manager.redeem (a, finish);
            else manager.signIn (mode == Mode::create, a, second.getText(), finish);
        }

        void setWorking (bool w)
        {
            spinner.setActive (w);
            go.setEnabled (! w);
            first.setEnabled (! w);
            second.setEnabled (! w);
            if (w) status.setText (de ("Wird geprüft …"), juce::dontSendNotification);
        }

        void close()
        {
            if (auto* dw = findParentComponentOfClass<juce::DialogWindow>())
                dw->exitModalState (0);
        }

        License::Manager& manager;
        Mode mode;
        std::function<void()> success;
        juce::Label info, status;
        juce::TextEditor first, second;
        juce::TextButton go, cancel;
        struct LinkButton : juce::TextButton                      // schlichter Text-Link
        {
            void paintButton (juce::Graphics& g, bool over, bool) override
            {
                g.setColour (Theme::red.brighter (over ? 0.3f : 0.0f));
                g.setFont (juce::FontOptions (12.5f));
                g.drawText (Lang::tr (getButtonText()), getLocalBounds(), juce::Justification::centredLeft, true);
            }
        } switchBtn;
        Spinner spinner;
        bool done = false;
    };

    inline void open (juce::Component* parent, License::Manager& m, Dialog::Mode mode, std::function<void()> onSuccess = {})
    {
        auto* d = new Dialog (m, mode, std::move (onSuccess));
        juce::DialogWindow::LaunchOptions o;
        o.dialogTitle = d->title;
        o.content.setOwned (d);
        o.componentToCentreAround = parent;
        o.dialogBackgroundColour = Theme::panel;
        o.escapeKeyTriggersCloseButton = true;
        o.useNativeTitleBar = true;
        o.resizable = false;
        o.launchAsync();
    }

    // Vorteile-Liste mit Haken
    struct Benefits : juce::Component
    {
        void paint (juce::Graphics& g) override
        {
            const char* items[] = { "Einmaliger Kauf", "Dauerhafter Zugriff", "Keine monatlichen Kosten",
                                    "Lizenz an dein Benutzerkonto gebunden", "Wiederherstellung nach Gerätewechsel" };
            int y = 2;
            for (auto* t : items)
            {
                auto dot = juce::Rectangle<float> (2.0f, (float) y + 3.0f, 14.0f, 14.0f);
                g.setColour (Theme::red);
                g.fillEllipse (dot);
                juce::Path p;
                p.startNewSubPath (dot.getX() + 3.5f, dot.getCentreY());
                p.lineTo (dot.getX() + 6.0f, dot.getCentreY() + 2.5f);
                p.lineTo (dot.getRight() - 3.0f, dot.getY() + 4.0f);
                g.setColour (juce::Colours::white);
                g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour (Theme::chrome);
                g.setFont (juce::FontOptions (13.5f));
                g.drawText (Lang::tr (de (t)), 26, y, getWidth() - 26, 20, juce::Justification::centredLeft);
                y += 24;
            }
        }
    };
}

class KickBuilderPage : public Ui::Page, private juce::ChangeListener, private juce::Timer
{
public:
    explicit KickBuilderPage (License::Manager& m)
        : Ui::Page ("Kick Builder", de ("Eigene Hardtekk-Kicks bauen. Einmal kaufen, für immer nutzen.")), manager (m)
    {
        unlockCard = &form.section (de ("Freischalten"), de ("Schalte den vollständigen Kick Builder dauerhaft frei."));
        unlockCard->addCustom (&benefits, 142);
        activateRow = unlockCard->add (de ("Lizenzschlüssel"), de ("Du hast schon einen Schlüssel? Hier eingeben."), &activateBtn, 170);
        buyRow = unlockCard->add (de ("Lizenz kaufen"), de ("Im BWK-Discord bei OSTLERTEKKER."), &buyBtn, 170);
        setupRow = unlockCard->add (de ("Noch nicht verfügbar"), de ("Das Lizenzsystem wird gerade eingerichtet. Freischalten ist bald möglich."), nullptr, 0);

        doneCard = &form.section ("Kick Builder");
        Ui::caption (doneText, 13.0f, Theme::ok);
        doneText.setJustificationType (juce::Justification::centredRight);
        doneRow = doneCard->add (de ("Freigeschaltet"), de ("Der Kick Builder erscheint mit einem der nächsten Updates hier."), &doneText, 160);

        auto& acc = form.section ("Konto");
        accountRow = acc.add (de ("Nicht angemeldet"), de ("Mit einem Konto bleibt deine Lizenz nach Neuinstallation und auf weiteren Rechnern erhalten."),
                              &accountButtons, 300);
        checkRow = acc.add (de ("Lizenz prüfen"), {}, &checkBtn, 170);

        activateBtn.setButtonText (de ("Lizenz aktivieren"));
        activateBtn.getProperties().set ("hot", true);
        activateBtn.onClick = [this] { activate(); };
        buyBtn.setButtonText (de ("Zum BWK-Discord"));
        buyBtn.onClick = [] { juce::URL ("https://discord.gg/wZ3f8gzppN").launchInDefaultBrowser(); };
        loginBtn.setButtonText (de ("Anmelden"));
        loginBtn.onClick = [this] { KickUi::open (this, manager, KickUi::Dialog::Mode::login); };
        createBtn.setButtonText (de ("Konto erstellen"));
        createBtn.onClick = [this] { KickUi::open (this, manager, KickUi::Dialog::Mode::create); };
        logoutBtn.setButtonText (de ("Abmelden"));
        logoutBtn.onClick = [this] { manager.signOut(); };
        checkBtn.setButtonText (de ("Erneut prüfen"));
        checkBtn.onClick = [this] { manager.refresh(); };
        for (auto* b : { &loginBtn, &createBtn, &logoutBtn }) accountButtons.addChildComponent (b);
        accountButtons.setSize (300, 28);
        accountButtons.onResize = [this]
        {
            auto r = accountButtons.getLocalBounds();
            if (manager.loggedIn()) { logoutBtn.setBounds (r.removeFromRight (140)); return; }
            createBtn.setBounds (r.removeFromRight (140));
            r.removeFromRight (8);
            loginBtn.setBounds (r.removeFromRight (140));
        };

        manager.addChangeListener (this);
        refresh();
        manager.refresh();
        startTimer (6 * 60 * 60 * 1000);                 // alle 6 Stunden beim Server nachfragen
    }

    ~KickBuilderPage() override { manager.removeChangeListener (this); }

    void refresh()
    {
        bool on = manager.unlocked ("kickbuilder");
        bool ready = License::configured();
        unlockCard->setVisible (! on);
        activateRow->setVisible (ready);
        setupRow->setVisible (! ready);
        buyRow->setVisible (true);
        doneCard->setVisible (on);
        doneText.setText (Lang::tr ("Aktiv"), juce::dontSendNotification);

        bool in = manager.loggedIn();
        accountRow->titleLabel.setText (in ? Lang::tr (de ("Angemeldet als ")) + manager.username() : Lang::tr (de ("Nicht angemeldet")),
                                        juce::dontSendNotification);
        loginBtn.setVisible (! in);
        createBtn.setVisible (! in);
        logoutBtn.setVisible (in);
        accountButtons.onResize();

        // Status der letzten Pruefung (Serverausfall wird NICHT als ungueltige Lizenz gewertet)
        auto p = manager.proof();
        juce::String state;
        if (manager.busy) state = de ("Wird geprüft …");
        else if (manager.lastProblem == "offline")
            state = on ? de ("Server gerade nicht erreichbar – du kannst offline weiterarbeiten bis ") + juce::Time (p.expires * 1000).formatted ("%d.%m.%Y")
                       : de ("Server gerade nicht erreichbar. Bitte Internet prüfen und erneut prüfen.");
        else if (on) state = de ("Offline nutzbar bis ") + juce::Time (p.expires * 1000).formatted ("%d.%m.%Y") + de (", danach einmal kurz online gehen.");
        else if (in && p.reason == "expired") state = de ("Der Offline-Nachweis ist abgelaufen – bitte einmal online prüfen.");
        else if (in) state = de ("Für dieses Konto ist noch keine Lizenz aktiv.");
        checkRow->setVisible (in);
        checkRow->setDescription (state);
        checkBtn.setEnabled (! manager.busy);
        if (onStateChanged) onStateChanged();
        relayout();
    }

    std::function<void()> onStateChanged;     // z. B. Seitenleiste aktualisieren

private:
    void activate()
    {
        if (! manager.loggedIn())
        {
            // erst anmelden/Konto erstellen, dann direkt weiter zum Schluessel
            juce::Component::SafePointer<KickBuilderPage> safe (this);
            KickUi::open (this, manager, KickUi::Dialog::Mode::create, [safe]
            {
                juce::Timer::callAfterDelay (200, [safe]
                {
                    if (safe != nullptr) KickUi::open (safe.getComponent(), safe->manager, KickUi::Dialog::Mode::activate);
                });
            });
            return;
        }
        KickUi::open (this, manager, KickUi::Dialog::Mode::activate);
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override { manager.refresh(); }

    License::Manager& manager;
    Ui::Card* unlockCard = nullptr;
    Ui::Card* doneCard = nullptr;
    Ui::Row *activateRow = nullptr, *buyRow = nullptr, *setupRow = nullptr, *doneRow = nullptr, *accountRow = nullptr, *checkRow = nullptr;
    KickUi::Benefits benefits;
    juce::TextButton activateBtn, buyBtn, loginBtn, createBtn, logoutBtn, checkBtn;
    juce::Label doneText;
    struct Holder : juce::Component { std::function<void()> onResize; void resized() override { if (onResize) onResize(); } } accountButtons;
};
