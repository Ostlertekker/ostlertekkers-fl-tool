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
        for (auto base : { juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory),
                           juce::File::getSpecialLocation (juce::File::globalApplicationsDirectoryX86) })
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
