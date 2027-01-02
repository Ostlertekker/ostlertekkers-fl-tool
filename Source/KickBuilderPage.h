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

    // Ein Dialog fuer Anmelden, Konto erstellen, Passwort zuruecksetzen, Lizenz aktivieren
    // und zum Anzeigen eines Wiederherstellungscodes.
    class Dialog : public juce::Component
    {
    public:
        enum class Mode { login, create, reset, activate, showCode, newDevice };

        Dialog (License::Manager& m, Mode md, std::function<void()> onSuccess, const juce::String& codeToShow = {}, const juce::String& productToUnlock = License::kickBuilder)
            : manager (m), mode (md), success (std::move (onSuccess)), product (productToUnlock)
        {
            for (auto* e : { &first, &codeField, &second })
            {
                e->setJustification (juce::Justification::centredLeft);
                e->setFont (juce::FontOptions (14.0f));
                e->onReturnKey = [this] { submit(); };
                addChildComponent (e);
            }
            first.setInputRestrictions (24, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-");
            second.setPasswordCharacter ((juce::juce_wchar) 0x2022);
            second.setInputRestrictions (128);
            codeField.setInputRestrictions (40);
            Ui::caption (info, 12.5f);
            Ui::caption (status, 12.5f, Theme::warn);
            addAndMakeVisible (info);
            addAndMakeVisible (status);
            addAndMakeVisible (spinner);
            addChildComponent (switchBtn);
            addChildComponent (forgotBtn);
            addChildComponent (copyBtn);
            switchBtn.onClick = [this] { setMode (mode == Mode::create ? Mode::login : Mode::create); };
            forgotBtn.onClick = [this] { setMode (mode == Mode::reset ? Mode::login : Mode::reset); };
            copyBtn.setButtonText (de ("Code kopieren"));
            copyBtn.onClick = [this] { juce::SystemClipboard::copyTextToClipboard (shownCode); copyBtn.setButtonText (de ("Kopiert ✓")); };
            go.getProperties().set ("hot", true);
            go.onClick = [this] { submit(); };
            cancel.setButtonText (de ("Abbrechen"));
            cancel.onClick = [this] { close(); };
            addAndMakeVisible (go);
            addAndMakeVisible (cancel);
            setSize (440, 320);
            if (md == Mode::showCode) showCode (codeToShow, false);
            else setMode (md);
        }

        juce::String title;

        void setMode (Mode m)
        {
            mode = m;
            bool account = m == Mode::login || m == Mode::create || m == Mode::reset;
            first.setVisible (account);
            second.setVisible (account);
            codeField.setVisible (m == Mode::reset || m == Mode::activate || m == Mode::newDevice);
            switchBtn.setVisible (m == Mode::login || m == Mode::create);
            forgotBtn.setVisible (m == Mode::login || m == Mode::reset);
            first.setTextToShowWhenEmpty (de ("Benutzername"), Theme::dim);
            second.setTextToShowWhenEmpty (m == Mode::login ? de ("Passwort") : de ("Neues Passwort (mindestens 8 Zeichen)"), Theme::dim);
            switch (m)
            {
                case Mode::login:
                    title = de ("Anmelden");
                    info.setText (de ("Mit deinem FL-Tool-Konto anmelden."), juce::dontSendNotification);
                    go.setButtonText (de ("Anmelden"));
                    switchBtn.setButtonText (de ("Neu hier? Konto erstellen"));
                    forgotBtn.setButtonText (de ("Passwort vergessen?"));
                    break;
                case Mode::create:
                    title = de ("Konto erstellen");
                    info.setText (de ("Deine Lizenz wird an dieses Konto gebunden – so bekommst du sie nach einer Neuinstallation oder auf einem anderen Rechner zurück."), juce::dontSendNotification);
                    go.setButtonText (de ("Konto erstellen"));
                    switchBtn.setButtonText (de ("Schon ein Konto? Anmelden"));
                    break;
                case Mode::reset:
                    title = de ("Passwort zurücksetzen");
                    info.setText (de ("Gib deinen Benutzernamen und deinen Wiederherstellungscode ein (oder den Reset-Code, den du von OSTLERTEKKER bekommen hast)."), juce::dontSendNotification);
                    codeField.setTextToShowWhenEmpty ("R-XXXX-XXXX-XXXX-XXXX", Theme::dim);
                    go.setButtonText (de ("Passwort ändern"));
                    forgotBtn.setButtonText (de ("Zurück zum Anmelden"));
                    break;
                case Mode::activate:
                    title = de ("Lizenz aktivieren");
                    info.setText (product == License::novaStage ? de ("Gib deinen NovaStage-Schlüssel ein (NS-…). Er gilt für NovaStage und APC Mini MK2.")
                                                                 : de ("Gib den Lizenzschlüssel ein, den du von OSTLERTEKKER bekommen hast (KB-…)."), juce::dontSendNotification);
                    codeField.setTextToShowWhenEmpty (License::prefixOf (product) + "-XXXXX-XXXXX-XXXXX-XXXXX-XXXXX", Theme::dim);
                    go.setButtonText (de ("Jetzt aktivieren"));
                    break;
                case Mode::newDevice:
                    title = de ("Neues Gerät erkannt");
                    info.setText (Lang::tr (de ("Dein Konto ist an einen anderen Rechner gebunden – ein Konto gehört nur einer Person. "
                                                "Um DIESEN Rechner zu deinem Gerät zu machen, gib deinen Wiederherstellungscode ein. "
                                                "Der alte Rechner wird dabei abgemeldet. Noch möglich in 30 Tagen: "))
                                  + juce::String (manager.changesLeft), juce::dontSendNotification);
                    codeField.setTextToShowWhenEmpty ("R-XXXX-XXXX-XXXX-XXXX", Theme::dim);
                    codeField.clear();
                    go.setButtonText (de ("Gerät wechseln"));
                    break;
                case Mode::showCode: break;
            }
            status.setText ({}, juce::dontSendNotification);
            if (auto* dw = findParentComponentOfClass<juce::DialogWindow>()) dw->setName (Lang::tr (title));
            resized();
            repaint();
            focusFirstField();
        }

        // Cursor gleich ins erste Feld (wie bei macOS-Dialogen)
        void visibilityChanged() override { focusFirstField(); }
        void parentHierarchyChanged() override { focusFirstField(); }

        bool keyPressed (const juce::KeyPress& k) override
        {
            if ((done || mode == Mode::showCode) && (k == juce::KeyPress::returnKey || k == juce::KeyPress::escapeKey)) { submit(); return true; }
            return false;
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (Theme::solid (Theme::panel));
            g.setColour (Theme::chrome);
            g.setFont (juce::FontOptions (17.0f).withStyle ("Heavy"));
            g.drawText (Lang::tr (title), 24, 20, getWidth() - 48, 24, juce::Justification::centredLeft);
            if (done)
            {
                auto c = getLocalBounds().toFloat().withTrimmedTop (60.0f);
                auto tick = c.removeFromTop (48.0f).withSizeKeepingCentre (40.0f, 40.0f);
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
                g.drawText (Lang::tr (product == License::novaStage ? de ("NovaStage und APC Mini MK2 freigeschaltet.") : de ("Kick Builder erfolgreich freigeschaltet.")), c.removeFromTop (30.0f), juce::Justification::centred);
            }
            if (mode == Mode::showCode)
            {
                auto box = juce::Rectangle<float> (24.0f, 132.0f, (float) getWidth() - 48.0f, 52.0f);
                g.setColour (Theme::bg);
                g.fillRoundedRectangle (box, 10.0f);
                g.setColour (Theme::chrome);
                g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
                g.drawText (shownCode, box, juce::Justification::centred);
            }
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (24, 0);
            r.removeFromTop (52);
            info.setBounds (r.removeFromTop (mode == Mode::showCode || mode == Mode::newDevice ? 70 : 48));
            r.removeFromTop (6);
            if (mode == Mode::showCode)
            {
                r.removeFromTop (60);
                copyBtn.setBounds (r.removeFromTop (28).removeFromLeft (150));
            }
            auto field = [&r] (juce::Component& c) { if (c.isVisible()) { c.setBounds (r.removeFromTop (32)); r.removeFromTop (8); } };
            field (first);
            field (codeField);
            field (second);
            if (switchBtn.isVisible() || forgotBtn.isVisible())
            {
                auto links = r.removeFromTop (20);
                if (switchBtn.isVisible()) switchBtn.setBounds (links.removeFromLeft (links.getWidth() / 2 + 20));
                if (forgotBtn.isVisible()) forgotBtn.setBounds (links);
                r.removeFromTop (4);
            }
            status.setBounds (r.removeFromTop (36));
            auto buttons = getLocalBounds().reduced (24, 0).removeFromBottom (58).removeFromTop (34);
            go.setBounds (buttons.removeFromRight (mode == Mode::showCode ? 200 : 160));
            buttons.removeFromRight (8);
            cancel.setBounds (buttons.removeFromRight (110));
            spinner.setBounds (buttons.removeFromRight (30));
        }

    private:
        void focusFirstField()
        {
            juce::Timer::callAfterDelay (120, [safe = juce::Component::SafePointer<Dialog> (this)]
            {
                if (safe == nullptr || ! safe->isShowing()) return;
                for (auto* e : { &safe->first, &safe->codeField })
                    if (e->isVisible()) { e->grabKeyboardFocus(); return; }
                safe->grabKeyboardFocus();
            });
        }

        // Wiederherstellungscode gross anzeigen (nach Konto erstellen / Zuruecksetzen / auf Wunsch)
        void showCode (const juce::String& code, bool afterSuccess)
        {
            mode = Mode::showCode;
            shownCode = code;
            pendingSuccess = afterSuccess;
            title = de ("Dein Wiederherstellungscode");
            info.setText (de ("Schreib dir diesen Code auf und bewahre ihn gut auf. Damit kannst du dein Passwort zurücksetzen, "
                              "falls du es vergisst. Er wird nur jetzt angezeigt."), juce::dontSendNotification);
            for (auto* c : { (juce::Component*) &first, (juce::Component*) &codeField, (juce::Component*) &second,
                             (juce::Component*) &switchBtn, (juce::Component*) &forgotBtn, (juce::Component*) &cancel })
                c->setVisible (false);
            status.setText ({}, juce::dontSendNotification);
            copyBtn.setVisible (true);
            go.setButtonText (de ("Ich habe ihn notiert"));
            setWantsKeyboardFocus (true);
            if (auto* dw = findParentComponentOfClass<juce::DialogWindow>()) dw->setName (Lang::tr (title));
            resized();
            repaint();
        }

        void submit()
        {
            if (done || mode == Mode::showCode)
            {
                auto cb = (mode == Mode::showCode && ! pendingSuccess) ? std::function<void()>() : success;
                close();
                if (cb) cb();
                return;
            }
            if (manager.busy) return;
            status.setText ({}, juce::dontSendNotification);
            auto user = first.getText().trim(), code = codeField.getText().trim();
            if (first.isVisible() && user.isEmpty()) { first.grabKeyboardFocus(); return; }
            if (codeField.isVisible() && code.isEmpty()) { codeField.grabKeyboardFocus(); return; }
            if (mode == Mode::activate)                                       // Schluessel vom anderen Bereich: nicht aus Versehen verbrauchen
                if (auto of = License::productOfKey (code); of.isNotEmpty() && of != product)
                {
                    status.setText (License::message ("needs_" + product), juce::dontSendNotification);
                    codeField.grabKeyboardFocus(); codeField.selectAll();
                    return;
                }
            setWorking (true);
            auto safe = juce::Component::SafePointer<Dialog> (this);
            auto finish = [safe] (juce::String error)
            {
                if (safe == nullptr) return;
                safe->setWorking (false);
                if (error == "new_device") { safe->setMode (Mode::newDevice); return; }
                if (error.isNotEmpty())
                {
                    safe->status.setText (License::message (error), juce::dontSendNotification);
                    // Cursor zurueck ins passende Feld, Inhalt markiert -> direkt neu tippen
                    auto* field = (error == "invalid_code" || error == "invalid_key" || error == "code_expired") && safe->codeField.isVisible()
                                    ? &safe->codeField
                                    : (error == "bad_password" || error == "wrong_login") && safe->second.isVisible() ? &safe->second : &safe->first;
                    if (! field->isVisible()) field = &safe->codeField;
                    field->grabKeyboardFocus();
                    field->selectAll();
                    return;
                }
                if (safe->mode == Mode::activate)
                {
                    safe->done = true;                                    // Erfolgsanzeige im Dialog
                    for (auto* c : { (juce::Component*) &safe->info, (juce::Component*) &safe->codeField, (juce::Component*) &safe->status,
                                     (juce::Component*) &safe->cancel })
                        c->setVisible (false);
                    safe->go.setButtonText (de ("Fertig"));
                    safe->setWantsKeyboardFocus (true);
                    safe->grabKeyboardFocus();                            // Enter/Esc schliesst
                    safe->repaint();
                    return;
                }
                auto code = safe->manager.lastRecoveryCode;               // neuer Code nach Konto erstellen / Zuruecksetzen
                safe->manager.lastRecoveryCode.clear();
                if (code.isNotEmpty()) { safe->showCode (code, true); safe->grabKeyboardFocus(); return; }
                auto cb = safe->success;
                safe->close();
                if (cb) cb();
            };
            if (mode == Mode::activate)   manager.redeem (code, finish);
            else if (mode == Mode::newDevice) manager.confirmDevice (code, finish);
            else if (mode == Mode::reset) manager.resetPassword (user, code, second.getText(), finish);
            else                          manager.signIn (mode == Mode::create, user, second.getText(), finish);
        }

        void setWorking (bool w)
        {
            spinner.setActive (w);
            go.setEnabled (! w);
            for (auto* e : { &first, &codeField, &second }) e->setEnabled (! w);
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
        juce::String product;                                     // was der Schluessel freischalten soll
        juce::Label info, status;
        juce::TextEditor first, codeField, second;
        juce::TextButton go, cancel, copyBtn;
        struct LinkButton : juce::TextButton                      // schlichter Text-Link
        {
            void paintButton (juce::Graphics& g, bool over, bool) override
            {
                g.setColour (Theme::red.brighter (over ? 0.3f : 0.0f));
                g.setFont (juce::FontOptions (12.5f));
                g.drawText (Lang::tr (getButtonText()), getLocalBounds(), juce::Justification::centredLeft, true);
            }
        } switchBtn, forgotBtn;
        Spinner spinner;
        juce::String shownCode;
        bool done = false, pendingSuccess = false;
    };

    inline void open (juce::Component* parent, License::Manager& m, Dialog::Mode mode, std::function<void()> onSuccess = {},
                      const juce::String& code = {}, const juce::String& product = License::kickBuilder)
    {
        auto* d = new Dialog (m, mode, std::move (onSuccess), code, product);
        juce::DialogWindow::LaunchOptions o;
        o.dialogTitle = d->title;
        o.content.setOwned (d);
        o.componentToCentreAround = parent;
        o.dialogBackgroundColour = Theme::solid (Theme::panel);
        o.escapeKeyTriggersCloseButton = true;
        o.useNativeTitleBar = true;
        o.resizable = false;
        o.launchAsync();
    }

    // "Lizenz aktivieren": ohne Anmeldung erst Konto erstellen/anmelden, dann direkt weiter zum Schluessel
    inline void activate (juce::Component* parent, License::Manager& m, const juce::String& product = License::kickBuilder)
    {
        if (m.loggedIn()) { open (parent, m, Dialog::Mode::activate, {}, {}, product); return; }
        juce::Component::SafePointer<juce::Component> safe (parent);
        open (parent, m, Dialog::Mode::create, [safe, &m, product]
        {
            juce::Timer::callAfterDelay (200, [safe, &m, product] { if (safe != nullptr) open (safe.getComponent(), m, Dialog::Mode::activate, {}, {}, product); });
        });
    }

    // Vorteile-Liste mit Haken
    struct Benefits : juce::Component
    {
        void paint (juce::Graphics& g) override
        {
            const char* items[] = { "Einmaliger Kauf", "Dauerhafter Zugriff", "Keine monatlichen Kosten",
                                    "Lizenz an dein Benutzerkonto gebunden", "Rechnerwechsel mit Wiederherstellungscode" };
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
        supporterRow = acc.add (de ("Supporter-Liste"), {}, &supporterBtn, 170);
        recoveryRow = acc.add (de ("Wiederherstellungscode"),
                               de ("Damit setzt du dein Passwort zurück, falls du es vergisst. Ein neuer Code ersetzt den alten."),
                               &recoveryBtn, 170);

        activateBtn.setButtonText (de ("Lizenz aktivieren"));
        activateBtn.getProperties().set ("hot", true);
        activateBtn.onClick = [this] { activate(); };
        buyBtn.setButtonText (de ("Zum BWK-Discord"));
        buyBtn.onClick = [] { juce::URL ("https://discord.gg/CfkVCVs7S5").launchInDefaultBrowser(); };
        loginBtn.setButtonText (de ("Anmelden"));
        loginBtn.onClick = [this] { KickUi::open (this, manager, KickUi::Dialog::Mode::login); };
        createBtn.setButtonText (de ("Konto erstellen"));
        createBtn.onClick = [this] { KickUi::open (this, manager, KickUi::Dialog::Mode::create); };
        logoutBtn.setButtonText (de ("Abmelden"));
        logoutBtn.onClick = [this] { manager.signOut(); };
        recoveryBtn.setButtonText (de ("Neuen Code erstellen"));
        recoveryBtn.onClick = [this]
        {
            recoveryBtn.setEnabled (false);
            juce::Component::SafePointer<KickBuilderPage> safe (this);
            manager.newRecoveryCode ([safe] (juce::String code, juce::String error)
            {
                if (safe == nullptr) return;
                safe->recoveryBtn.setEnabled (true);
                if (error.isNotEmpty()) { safe->recoveryRow->setDescription (License::message (error)); safe->relayout(); return; }
                KickUi::open (safe.getComponent(), safe->manager, KickUi::Dialog::Mode::showCode, {}, code);
            });
        };
        supporterBtn.onClick = [this] { editSupporter(); };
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
        benefits.repaint();
        doneCard->setVisible (on);
        doneText.setText (Lang::tr ("Aktiv"), juce::dontSendNotification);

        bool in = manager.loggedIn();
        accountRow->titleLabel.setText (in ? Lang::tr (de ("Angemeldet als ")) + manager.username() : Lang::tr (de ("Nicht angemeldet")),
                                        juce::dontSendNotification);
        accountRow->setDescription (in ? de ("Dieser Rechner ist dein Gerät. Ein Konto gehört nur einer Person und gilt auf einem Rechner.")
                                   : (manager.lastProblem == "device_replaced" || manager.lastProblem == "device_mismatch")
                                         ? License::message (manager.lastProblem)
                                         : de ("Mit einem Konto bleibt deine Lizenz nach Neuinstallation erhalten. Rechnerwechsel mit deinem Wiederherstellungscode."));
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
        else if (in && p.reason == "clock") state = de ("Datum oder Uhrzeit deines Rechners stimmen nicht. Bitte richtig einstellen und dann erneut prüfen.");
        else if (in) state = de ("Für dieses Konto ist noch keine Lizenz aktiv.");
        checkRow->setVisible (in);
        recoveryRow->setVisible (in);
        // Supporter-Liste: nur fuer Kaeufer, freiwillig
        supporterRow->setVisible (in && on);
        supporterBtn.setButtonText (manager.supporterListed() ? de ("Ändern …") : de ("Eintragen …"));
        supporterRow->setDescription (manager.supporterListed()
            ? (manager.supporterHidden ? de ("Eingetragen als „") + manager.supporterName + de ("“ – von OSTLERTEKKER ausgeblendet.")
                                       : de ("Du stehst als „") + manager.supporterName + de ("“ in der Liste (Updates → Supporter). Danke!"))
            : de ("Freiwillig: Zeig deinen Discord-Namen in der Supporter-Liste im FL Tool."));
        supporterBtn.setEnabled (! manager.busy);
        // Nach dem Freischalten einmal fragen, ob man in die Liste moechte
        if (on && ! wasUnlocked && initialised && in && ! manager.supporterListed() && ! askedFlag().existsAsFile())
        {
            askedFlag().create();
            juce::Component::SafePointer<KickBuilderPage> safe (this);
            juce::Timer::callAfterDelay (600, [safe] { if (safe != nullptr) safe->editSupporter (true); });
        }
        wasUnlocked = on;
        initialised = true;
        checkRow->setDescription (state);
        checkBtn.setEnabled (! manager.busy);
        if (onStateChanged) onStateChanged();
        relayout();
    }

    std::function<void()> onStateChanged;     // z. B. Seitenleiste aktualisieren

private:
    void activate() { KickUi::activate (this, manager); }

    static juce::File askedFlag() { return License::storeFile().getSiblingFile ("supporter_gefragt"); }
    // Discord-Namen fuer die Supporter-Liste eintragen, aendern oder austragen
    void editSupporter (bool afterPurchase = false)
    {
        auto* w = new juce::AlertWindow (afterPurchase ? de ("Danke für deinen Kauf!") : de ("Supporter-Liste"),
                                         de ("Möchtest du mit deinem Discord-Namen in der Supporter-Liste im FL Tool stehen? ")
                                         + de ("Die Liste kann jeder sehen. Du kannst dich jederzeit wieder austragen."),
                                         juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", manager.supporterName, de ("Discord-Name"));
        w->addButton (manager.supporterListed() ? de ("Speichern") : de ("Eintragen"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        if (manager.supporterListed()) w->addButton (de ("Austragen"), 2);
        w->addButton (afterPurchase ? de ("Nein, danke") : de ("Abbrechen"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<KickBuilderPage> safe (this);
        Motion::MenuGrow::pop (*w); w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
        {
            if (safe == nullptr || r == 0) return;
            auto name = w->getTextEditorContents ("name").trim();
            if (r == 1 && name.isEmpty()) { safe->supporterRow->setDescription (License::message ("bad_name")); safe->relayout(); return; }
            safe->manager.setSupporter (name, r == 1, [safe] (juce::String error)
            {
                if (safe == nullptr) return;
                safe->refresh();
                if (error.isNotEmpty()) { safe->supporterRow->setDescription (License::message (error)); safe->relayout(); }
            });
        }), true);
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override { manager.refresh(); }

    License::Manager& manager;
    Ui::Card* unlockCard = nullptr;
    Ui::Card* doneCard = nullptr;
    Ui::Row* supporterRow = nullptr;
    juce::TextButton supporterBtn;
    bool wasUnlocked = false, initialised = false;
    Ui::Row *activateRow = nullptr, *buyRow = nullptr, *setupRow = nullptr, *doneRow = nullptr, *accountRow = nullptr, *checkRow = nullptr, *recoveryRow = nullptr;
    KickUi::Benefits benefits;
    juce::TextButton activateBtn, buyBtn, loginBtn, createBtn, logoutBtn, checkBtn, recoveryBtn;
    juce::Label doneText;
    struct Holder : juce::Component { std::function<void()> onResize; void resized() override { if (onResize) onResize(); } } accountButtons;
};
