#pragma once
#include <JuceHeader.h>
#include "Platform.h"
#include "Text.h"

// Im Hintergrund laufen: startet mit dem Rechner ohne Fenster und laeuft weiter, wenn das Fenster geschlossen wird.
// Nur auf ausdruecklichen Wunsch (Schalter), jederzeit abschaltbar. Die Wahrheit ist der Eintrag im System selbst:
// Mac: ~/Library/LaunchAgents, Windows: Autostart des Benutzers (Registry "Run").
namespace Background
{
    static const char* const argument = "--hintergrund";
    static const char* const runKey = "Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    static const char* const runName = "OstlerTekkers FL Tool";
    static const char* const agentLabel = "de.ostlertekker.fltool.hintergrund";

    inline juce::File& agentFolderForTests() { static juce::File f; return f; }
    inline juce::File agentFile()
    {
        auto dir = agentFolderForTests() != juce::File() ? agentFolderForTests()
                 : juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/LaunchAgents");
        return dir.getChildFile (juce::String (agentLabel) + ".plist");
    }
    // "open -g -j": startet verborgen und ohne nach vorn zu springen
    inline juce::String agentText (const juce::File& app)
    {
        return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
               "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
               "<plist version=\"1.0\"><dict>\n"
               "  <key>Label</key><string>" + juce::String (agentLabel) + "</string>\n"
               "  <key>AssociatedBundleIdentifiers</key><string>de.ostlertekker.fltool</string>\n"
               "  <key>ProgramArguments</key><array><string>/usr/bin/open</string><string>-g</string><string>-j</string><string>-a</string><string>"
               + std::unique_ptr<juce::XmlElement> (juce::XmlElement::createTextElement (app.getFullPathName()))->toString (juce::XmlElement::TextFormat().withoutHeader().singleLine()).trim()
               + "</string><string>--args</string><string>" + argument + "</string></array>\n"
               "  <key>RunAtLoad</key><true/>\n"
               "</dict></plist>\n";
    }
    inline juce::String runCommand (const juce::File& exe) { return "\"" + exe.getFullPathName() + "\" " + argument; }

    inline bool enabled()
    {
       #if JUCE_WINDOWS
        juce::String v; juce::uint32 t = 0;
        return Platform::regRead (runKey, runName, v, t) && v.isNotEmpty();
       #else
        return agentFile().existsAsFile();
       #endif
    }
    inline bool set (bool on)
    {
       #if JUCE_WINDOWS
        if (on) Platform::regWrite (runKey, runName, runCommand (juce::File::getSpecialLocation (juce::File::currentExecutableFile)), 1);
        else    Platform::regDelete (runKey, runName);
       #else
        if (on)
        {
            agentFile().getParentDirectory().createDirectory();
            agentFile().replaceWithText (agentText (juce::File::getSpecialLocation (juce::File::currentApplicationFile)), false, false, "\n");
        }
        else agentFile().deleteFile();
       #endif
        return enabled() == on;
    }

    // Symbol in der Menueleiste (Mac) bzw. im Infobereich (Windows), solange das Fenster zu ist
    class Tray : public juce::SystemTrayIconComponent
    {
    public:
        Tray (const juce::Image& icon, std::function<void()> openWindow, std::function<void()> quitApp)
            : open (std::move (openWindow)), quit (std::move (quitApp))
        {
            juce::Image mask (juce::Image::ARGB, 44, 44, true);                       // Mac: einfarbiges Symbol, passt sich Hell/Dunkel an
            {
                juce::Graphics g (mask);
                g.setColour (juce::Colours::black);
                const float h[] = { 14.0f, 30.0f, 22.0f, 34.0f, 18.0f };
                for (int i = 0; i < 5; ++i) g.fillRoundedRectangle (4.0f + (float) i * 7.6f, 22.0f - h[i] * 0.5f, 4.6f, h[i], 2.0f);
            }
            setIconImage (icon.isValid() ? icon.rescaled (64, 64, juce::Graphics::highResamplingQuality) : mask, mask);
            setIconTooltip ("OstlerTekkers FL Tool");
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
           #if JUCE_MAC
            juce::ignoreUnused (e);
            showDropdownMenu (menu());
           #else
            if (! e.mods.isPopupMenu()) { juce::MessageManager::callAsync (open); return; }
            juce::Process::makeForegroundProcess();
            menu().showMenuAsync (juce::PopupMenu::Options());
           #endif
        }
    private:
        juce::PopupMenu menu()
        {
            juce::PopupMenu m;
            m.addItem (de ("FL Tool öffnen"), [f = open] { juce::MessageManager::callAsync (f); });     // danach: dabei verschwindet dieses Symbol
            m.addSeparator();
            m.addItem (de ("Beenden"), [f = quit] { juce::MessageManager::callAsync (f); });
            return m;
        }
        std::function<void()> open, quit;
    };
}
