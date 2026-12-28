#pragma once
#include <JuceHeader.h>
#include "KickBuilderPage.h"
#if OTFL_KICKPRO
 #include "../KickPro/UI/KickProPage.h"
#endif

// Seite "Kick Builder" in der Seitenleiste:
// - ohne Lizenz (oder in einem Build ohne KICK PRO): Freischalt- und Kontoseite
// - mit Lizenz: KICK PRO. Ueber "KONTO" geht es zur Konto-/Lizenzseite und zurueck.
// Die Lizenz wird bei jeder Anzeige und bei jeder Aenderung neu geprueft (signierter Nachweis).
class KickHost : public juce::Component, private juce::ChangeListener
{
public:
    KickHost (License::Manager& m, KickBuilderPage& page) : manager (m), kick (page)
    {
        addAndMakeVisible (kick);
       #if OTFL_KICKPRO
        backBtn.onClick = [this] { showAccount = false; update(); };
        addChildComponent (backBtn);
       #endif
        manager.addChangeListener (this);
        update();
    }
    ~KickHost() override { manager.removeChangeListener (this); }

    void refresh() { kick.refresh(); update(); }

    // Bibliothek fuer die linke Leiste (nur wenn KICK PRO freigeschaltet ist und gerade gezeigt wird)
    juce::Component* sideBrowser()
    {
       #if OTFL_KICKPRO
        if (pro != nullptr && ! showAccount && manager.unlocked ("kickbuilder")) return &pro->sideBrowser();
       #endif
        return nullptr;
    }
    std::function<void()> onLayoutChanged;                 // Hauptfenster soll die linke Leiste neu anordnen

    void visibilityChanged() override
    {
       #if OTFL_KICKPRO
        if (! isVisible() && pro != nullptr) pro->pageHidden();   // Audio-Ausgang freigeben, wenn die Seite verlassen wird
       #endif
    }

    void resized() override
    {
        auto r = getLocalBounds();
        kick.setBounds (r);
       #if OTFL_KICKPRO
        if (pro != nullptr) pro->setBounds (r);
        backBtn.setBounds (r.getRight() - 196, 14, 180, 30);
       #endif
    }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { update(); }

    void update()
    {
       #if OTFL_KICKPRO
        bool on = manager.unlocked ("kickbuilder");
        if (on && pro == nullptr)
        {
            pro = std::make_unique<KickPro::Page>();
            pro->onAccount = [this] { showAccount = true; update(); };
            pro->setSideBrowserHosted (true);
            addChildComponent (*pro);
            resized();
        }
        // Lizenz abgelaufen (z. B. drei Tage ohne Internet): Seite sperren, aber behalten. Sonst waere der angefangene Kick weg
        if (! on && pro != nullptr) { pro->pageLocked(); showAccount = false; }
        bool showPro = on && pro != nullptr && ! showAccount;
        if (pro != nullptr) pro->setVisible (showPro);
        kick.setVisible (! showPro);
        backBtn.setVisible (pro != nullptr && showAccount);
        backBtn.toFront (false);
        if (onLayoutChanged) onLayoutChanged();
       #endif
    }

    License::Manager& manager;
    KickBuilderPage& kick;
   #if OTFL_KICKPRO
    std::unique_ptr<KickPro::Page> pro;
    juce::TextButton backBtn { juce::String::fromUTF8 ("Zurück zu KICK PRO") };
    bool showAccount = false;
   #endif
};
