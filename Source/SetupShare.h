#pragma once
#include <JuceHeader.h>
#include "AppSettings.h"
#include "Text.h"

// "Setup teilen": Theme, Startbildschirm, Ebene ueber FL und nanoKONTROL2-Belegung als eine Datei (.otfl).
// Die Datei ist ein ZIP mit setup.xml und den benutzten Bildern/Videos/Toenen. Persoenliche Pfade kommen nicht hinein.
namespace SetupShare
{
    constexpr const char* extension = ".otfl";
    constexpr juce::int64 maxMediaBytes = 150LL * 1024 * 1024;

    // Einstellungen, die zu einem Setup gehoeren (alles mit diesen Anfaengen)
    inline bool belongs (const juce::String& key)
    {
        if (key.startsWith ("update.") || key == "fl.path" || key == "nano.live" || key == "nano.keepUpdated"
            || key == "closeAfterLaunch" || key == "overlay.noWebFix" || key == "theme.autoInstall" || key == "language"
            || key == "overlay.mediaFile" || key == "overlay.mediaLink")
            return false;
        return key.startsWith ("splash.") || key.startsWith ("theme.") || key.startsWith ("overlay.") || key == "nano.cfg";
    }

    // Diese Werte sind Dateien - sie wandern mit ins Paket
    inline bool isFileKey (const juce::String& key)
    {
        return key == "splash.image" || key == "splash.mediaFile" || key == "splash.sound"
            || key == "theme.bgImage" || key == "theme.flSplashImage" || key == "theme.bgMedia";
    }

    inline juce::Result exportTo (AppSettings& settings, juce::File target)
    {
        settings.save();
        auto& props = settings.file->getAllProperties();
        juce::XmlElement root ("OSTLERTEKKER_SETUP");
        root.setAttribute ("format", 1);
        root.setAttribute ("app", "OstlerTekkers FL Tool " + juce::String (JUCE_APPLICATION_VERSION_STRING));
        root.setAttribute ("name", settings.theme.name);

        juce::ZipFile::Builder zip;
        juce::int64 mediaBytes = 0;
        int n = 0;
        for (int i = 0; i < props.size(); ++i)
        {
            auto key = props.getAllKeys()[i];
            if (! belongs (key)) continue;
            auto value = props.getAllValues()[i];
            if (isFileKey (key))
            {
                juce::File f (value);
                if (value.isEmpty() || ! f.existsAsFile()) { value = {}; }
                else
                {
                    mediaBytes += f.getSize();
                    if (mediaBytes > maxMediaBytes)
                        return juce::Result::fail (de ("Die Medien sind zu groß (über 150 MB). Nimm ein kleineres Video oder GIF."));
                    auto name = "media/" + juce::String (++n) + f.getFileExtension();
                    zip.addFile (f, 6, name);
                    value = "@" + name;
                }
            }
            auto* e = root.createNewChildElement ("value");
            e->setAttribute ("key", key);
            e->setAttribute ("val", value);
        }
        juce::MemoryOutputStream xml;
        root.writeTo (xml);
        auto* data = new juce::MemoryInputStream (xml.getMemoryBlock(), true);
        zip.addEntry (data, 9, "setup.xml", juce::Time::getCurrentTime());

        target = target.withFileExtension (extension);
        target.deleteFile();
        juce::FileOutputStream out (target);
        if (! out.openedOk()) return juce::Result::fail (de ("Datei kann nicht gespeichert werden: ") + target.getFullPathName());
        if (! zip.writeToStream (out, nullptr)) return juce::Result::fail (de ("Datei konnte nicht geschrieben werden."));
        juce::Logger::writeToLog ("Setup exportiert: " + target.getFileName());
        return juce::Result::ok();
    }

    inline juce::Result importFrom (AppSettings& settings, const juce::File& source)
    {
        juce::ZipFile zip (source);
        auto* entry = zip.getEntry ("setup.xml");
        if (entry == nullptr) return juce::Result::fail (de ("Das ist keine Setup-Datei vom FL Tool."));
        // Schutz gegen manipulierte Dateien ("ZIP-Bombe"): Anzahl und entpackte Groesse begrenzen
        juce::int64 total = 0;
        for (int i = 0; i < zip.getNumEntries(); ++i) total += zip.getEntry (i)->uncompressedSize;
        if (zip.getNumEntries() > 64 || total > (juce::int64) 400 * 1024 * 1024)
            return juce::Result::fail (de ("Die Setup-Datei ist zu groß oder ungültig."));

        std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (*entry));
        juce::MemoryBlock xml; if (in != nullptr) in->readIntoMemoryBlock (xml, 2 * 1024 * 1024);        // echte Setups haben wenige KB
        auto root = juce::parseXML (xml.toString());
        if (root == nullptr || ! root->hasTagName ("OSTLERTEKKER_SETUP"))
            return juce::Result::fail (de ("Die Setup-Datei ist beschädigt."));

        // Medien in einen eigenen Ordner auspacken (nie ausserhalb davon)
        auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                       .getChildFile ("OstlerTekkers FL Tool/Setups")
                       .getChildFile (juce::File::createLegalFileName (source.getFileNameWithoutExtension())
                                      + "_" + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S"));
        dir.createDirectory();
        for (int i = 0; i < zip.getNumEntries(); ++i)
        {
            auto name = zip.getEntry (i)->filename;
            if (! name.startsWith ("media/") || name.contains ("..")) continue;
            // selbst schreiben statt uncompressEntry: nie Verknuepfungen anlegen, nie mehr Bytes als angegeben
            auto dest = dir.getChildFile (name); if (name.endsWithChar ('/') || name.containsChar ('\\') || ! dest.isAChildOf (dir)) continue;
            dest.getParentDirectory().createDirectory(); std::unique_ptr<juce::InputStream> data (zip.createStreamForEntry (i)); juce::FileOutputStream out (dest);
            if (data == nullptr || ! out.openedOk()) return juce::Result::fail (de ("Medien konnten nicht ausgepackt werden: ") + name);
            out.writeFromInputStream (*data, zip.getEntry (i)->uncompressedSize);
        }

        auto& p = *settings.file;
        int applied = 0;
        for (auto* e : root->getChildWithTagNameIterator ("value"))
        {
            auto key = e->getStringAttribute ("key");
            auto val = e->getStringAttribute ("val");
            if (! belongs (key)) continue;                         // nur Setup-Werte, nie Pfade zu FL o. ae.
            if (isFileKey (key) && val.startsWith ("@media/"))
                val = dir.getChildFile (val.substring (1)).getFullPathName();
            else if (isFileKey (key))
                val = {};
            p.setValue (key, val);
            ++applied;
        }
        if (applied == 0) return juce::Result::fail (de ("In der Datei sind keine Einstellungen."));
        settings.load();
        settings.save();
        juce::Logger::writeToLog ("Setup importiert: " + source.getFileName() + " (" + juce::String (applied) + " Werte)");
        return juce::Result::ok();
    }
}
