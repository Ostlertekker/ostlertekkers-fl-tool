#pragma once
#include <JuceHeader.h>
#include "Text.h"
#include "Updater.h"

// "Problem melden": schickt eine kurze Beschreibung + das Protokoll an den OSTLERTEKKER-Server.
// Der Server legt den Bericht im Admin-Dashboard ab und leitet ihn in einen privaten Discord-Kanal weiter.
// Persoenliche Pfade (Benutzername im Home-Ordner) werden vorher unkenntlich gemacht.
namespace Report
{
    constexpr const char* endpoint = "https://fltool-downloads.fatbroslife.workers.dev/api/report";

    inline juce::String scrub (juce::String text)
    {
        auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getFullPathName();
        if (home.isNotEmpty()) text = text.replace (home, "~");
        // nur den Benutzernamen in Pfaden ersetzen (z. B. /Users/name, C:\Users\name) - nicht ueberall im Text
        auto user = juce::SystemStats::getLogonName();
        if (user.length() > 2)
            for (auto prefix : { "/Users/", "/home/", "\\Users\\", "/users/" })
                text = text.replace (juce::String (prefix) + user, juce::String (prefix) + "<benutzer>", true);
        return text;
    }

    inline juce::String logTail()
    {
        auto* l = dynamic_cast<juce::FileLogger*> (juce::Logger::getCurrentLogger());
        if (l == nullptr) return {};
        auto text = l->getLogFile().loadFileAsString();
        if (text.length() > 120000) text = text.getLastCharacters (120000);
        return scrub (text);
    }

    inline juce::String systemText()
    {
        return juce::SystemStats::getOperatingSystemName() + " - " + juce::SystemStats::getCpuModel().upToFirstOccurrenceOf ("@", false, false).trim();
    }

    // Laeuft im Hintergrund, meldet das Ergebnis im Haupt-Thread
    inline void send (const juce::String& message, bool withLog, std::function<void (bool, juce::String)> done)
    {
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("version", UpdateConfig::installedVersion());
        o->setProperty ("os", systemText());
        o->setProperty ("lang", juce::SystemStats::getUserLanguage());
        o->setProperty ("message", scrub (message));
        o->setProperty ("log", withLog ? logTail() : juce::String());
        auto body = juce::JSON::toString (juce::var (o.get()), true);

        juce::Thread::launch ([body, done]
        {
            int status = 0;
            auto stream = juce::URL (endpoint).withPOSTData (body)
                              .createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                                                      .withExtraHeaders ("Content-Type: application/json\r\nUser-Agent: OstlerTekkersFLTool")
                                                      .withConnectionTimeoutMs (10000)
                                                      .withStatusCode (&status));
            auto answer = stream != nullptr ? stream->readEntireStreamAsString() : juce::String();
            auto parsed = juce::JSON::parse (answer);
            bool ok = status == 200 && (bool) parsed.getProperty ("ok", false);
            juce::String why = ok ? juce::String()
                             : status == 0 ? de ("Keine Verbindung zum Server.")
                             : parsed.getProperty ("error", "Fehler " + juce::String (status)).toString();
            juce::Logger::writeToLog ("Problembericht gesendet: " + juce::String (ok ? "ja" : "nein (" + why + ")"));
            juce::MessageManager::callAsync ([done, ok, why] { done (ok, why); });
        });
    }

    // Dialog: Beschreibung eingeben, Protokoll mitsenden (an), Senden
    inline void showDialog (juce::Component* parent)
    {
        auto* w = new juce::AlertWindow (de ("Problem melden"),
                                         de ("Beschreib kurz, was passiert ist (z. B. was du geklickt hast und was dann kam).\n"
                                             "Das Protokoll hilft OSTLERTEKKER beim Finden des Fehlers. Persönliche Pfade werden unkenntlich gemacht."),
                                         juce::MessageBoxIconType::NoIcon, parent);
        auto* edit = new juce::TextEditor();                 // eigenes, mehrzeiliges Feld (AlertWindow kann nur einzeilig)
        edit->setMultiLine (true, true);
        edit->setReturnKeyStartsNewLine (true);
        edit->setTextToShowWhenEmpty (de ("Was ist passiert?"), juce::Colour (0xff9a9aa3));
        edit->setSize (460, 120);
        w->addCustomComponent (edit);
        auto* withLog = new juce::ToggleButton();            // ohne Namen, sonst zeigt das Fenster ihn doppelt
        withLog->setButtonText (de ("Protokoll mitschicken"));
        withLog->setToggleState (true, juce::dontSendNotification);
        withLog->setSize (300, 28);
        w->addCustomComponent (withLog);
        w->addButton (de ("Senden"), 1, juce::KeyPress (juce::KeyPress::returnKey, juce::ModifierKeys::commandModifier, 0));
        w->addButton (de ("Abbrechen"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        Motion::MenuGrow::pop (*w); w->enterModalState (true, juce::ModalCallbackFunction::create ([edit, withLog] (int result)
        {
            std::unique_ptr<juce::ToggleButton> ownedToggle (withLog);
            std::unique_ptr<juce::TextEditor> ownedEdit (edit);
            if (result != 1) return;
            auto text = edit->getText().trim();
            send (text, withLog->getToggleState(), [] (bool ok, juce::String why)
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon,
                    ok ? de ("Danke!") : de ("Nicht gesendet"),
                    ok ? de ("Dein Bericht ist bei OSTLERTEKKER angekommen.")
                       : why + de ("\nVersuch es später nochmal oder schreib im BWK-Discord."));
            });
        }), true);
    }
}
