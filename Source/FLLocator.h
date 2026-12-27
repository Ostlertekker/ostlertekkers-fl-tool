#pragma once
#include <JuceHeader.h>

// Sucht FL Studio auf Mac (/Programme) und Windows (Program Files\Image-Line)
namespace FLLocator
{
    inline juce::Array<juce::File> candidates()
    {
        juce::Array<juce::File> found;
       #if JUCE_MAC
        for (auto dir : { juce::File ("/Applications"),
                          juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Applications") })
            for (auto& f : dir.findChildFiles (juce::File::findDirectories, false, "FL Studio*.app"))
                found.add (f);
       #elif JUCE_WINDOWS
        juce::Array<juce::File> bases { juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory),
                                        juce::File::getSpecialLocation (juce::File::globalApplicationsDirectoryX86) };
        static const auto drives = [] { juce::Array<juce::File> d, all; juce::File::findFileSystemRoots (all); for (auto& r : all) if (r.isOnHardDisk()) d.add (r); return d; }();
        for (auto& r : drives) { bases.addIfNotAlreadyThere (r.getChildFile ("Program Files")); bases.addIfNotAlreadyThere (r); }       // FL auf D:, E: ...
        for (auto& base : bases)
            for (auto& dir : base.getChildFile ("Image-Line").findChildFiles (juce::File::findDirectories, false, "FL Studio*"))
                for (auto name : { "FL64.exe", "FL.exe" })
                    if (dir.getChildFile (name).existsAsFile()) { found.add (dir.getChildFile (name)); break; }
       #endif
        // neueste Version zuerst (z.B. "FL Studio 2025" vor "FL Studio 21")
        std::sort (found.begin(), found.end(), [] (const juce::File& a, const juce::File& b)
        {
            auto year = [] (const juce::File& f)
            {
                auto n = f.getFullPathName().fromLastOccurrenceOf ("FL Studio", false, true).getIntValue();
                return n > 0 && n < 100 ? n + 2000 : n;     // 21 -> 2021
            };
            return year (a) > year (b);
        });
        return found;
    }

    inline juce::File find()
    {
        auto c = candidates();
        return c.isEmpty() ? juce::File() : c.getFirst();
    }

    inline bool isValid (const juce::File& f)
    {
       #if JUCE_MAC
        return f.isDirectory() && f.hasFileExtension ("app");
       #else
        return f.existsAsFile();
       #endif
    }

    // Hat der Nutzer beim Auswaehlen wirklich FL Studio getroffen?
    inline bool looksLikeFL (const juce::File& f)
    {
       #if JUCE_MAC
        return isValid (f) && f.getFileName().containsIgnoreCase ("FL Studio");
       #else
        return isValid (f) && f.getFileName().startsWithIgnoreCase ("FL");
       #endif
    }

    // Hauptversion als zweistellige Zahl (21, 24, 25, 26), 0 = unbekannt. "2024" und "24.2.0.4503" sind beide 24.
    inline int majorFrom (const juce::String& version)
    {
        const int n = version.trim().getIntValue();
        return n >= 2000 ? n - 2000 : n;
    }
    inline int majorOf (const juce::File& f)
    {
        if (const int v = majorFrom (f.getVersion()); v > 0) return v;                                    // Versionsangabe der Datei / der App
        return majorFrom (f.getFullPathName().fromLastOccurrenceOf ("FL Studio", false, true));           // sonst aus dem Ordnernamen
    }

    // Aeltere FL-Versionen haengen sich mit bewegtem HTML-Hintergrund auf (Image-Line raet dort selbst davon ab), und das
    // eigene FL-Startbild ist nur mit FL 2026 geprueft. Alle Versionen teilen sich denselben Theme-Ordner - darum zaehlt
    // die aelteste installierte. Unbekannt gilt als alt.
    static constexpr int firstFullThemeMajor = 26;
    inline bool simpleThemesFor (const std::vector<int>& majors)
    {
        for (int m : majors) if (m < firstFullThemeMajor) return true;
        return majors.empty();
    }
    inline juce::File& chosen() { static juce::File f; return f; }              // in den Einstellungen gewaehltes FL
    inline int& simpleThemesOverride() { static int v = -1; return v; }          // nur fuer Tests: 0 / 1
    inline bool simpleThemes()
    {
        if (simpleThemesOverride() >= 0) return simpleThemesOverride() != 0;
        auto all = candidates();
        if (isValid (chosen())) all.addIfNotAlreadyThere (chosen());
        std::vector<int> majors;
        for (auto& f : all) majors.push_back (majorOf (f));
        return simpleThemesFor (majors);
    }

    inline juce::String wildcard()
    {
       #if JUCE_MAC
        return "*.app";
       #elif JUCE_WINDOWS
        return "*.exe";
       #else
        return "*";
       #endif
    }

    inline bool launch (const juce::File& f)
    {
        return isValid (f) && f.startAsProcess();
    }
}
