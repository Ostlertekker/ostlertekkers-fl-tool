#pragma once
#include "FLMidiSetup.h"

// Sorgt dafuer, dass FL das eigene Bootlogo auch wirklich zeigt. Der Eintrag "SplashAnim" im Theme reicht dafuer nicht:
//  - FL merkt sich das Startbild getrennt in seinen Einstellungen (General\SplashImage = "<Bilder>-<Datei>") - und nur dann,
//    wenn das Theme in FL angeklickt wird. In der Datei des aktiven Themes (__current.flstheme) steht es nicht.
//  - Ist "Show startup splash screen" in FL aus (General\MIDIForm\SplashBox = 0), kommt gar kein Startbild.
// Beides so auf einem Mac mit FL 26.2.2 gefunden. Gesetzt wird nur, wenn FL nicht laeuft (FL schreibt beim Beenden zurueck).
namespace FLBootLogo
{
    // strip = Bilderstreifen; nicht gesetzt = Bootlogo ist im FL Tool aus, dann eigene Eintraege zuruecknehmen.
    // boxByUs merkt sich, ob das FL Tool den Schalter in FL angemacht hat (nur dann wird er wieder ausgemacht).
    inline bool apply (FLMidiSetup::Store& s, const juce::File& strip, int frames, bool& boxByUs)
    {
        bool changed = false, stillOn = false, sawBox = false;
        const bool on = strip != juce::File();
        for (auto& ver : s.subKeys (FLMidiSetup::base()))
        {
            if (! ver.startsWith ("FL Studio") || FLLocator::majorFrom (ver.fromLastOccurrenceOf ("FL Studio", false, true)) < FLLocator::firstFullThemeMajor) continue;
            const auto general = FLMidiSetup::base() + "\\" + ver + "\\General", form = general + "\\MIDIForm";
            if (! s.subKeys (FLMidiSetup::base() + "\\" + ver).contains ("General")) continue;       // FL war noch nie offen
            juce::String v; juce::uint32 t = 0;
            const bool had = s.read (general, "SplashImage", v, t);
            const auto want = on ? juce::String (frames) + "-" + strip.getFullPathName() : juce::String();
            if (on ? (! had || v != want) : (had && v.endsWith ("_Startbild.png")))
                changed |= s.write (general, "SplashImage", want, had ? t : FLMidiSetup::typeString);
            if (s.read (form, "SplashBox", v, t))
            {
                sawBox = true;
                if (on && v.getIntValue() == 0 && s.write (form, "SplashBox", "1", t)) { changed = true; stillOn = true; }
                if (! on && boxByUs && v.getIntValue() != 0) changed |= s.write (form, "SplashBox", "0", t);
            }
        }
        if (sawBox) boxByUs = on && (boxByUs || stillOn);
        return changed;
    }

    inline bool applyToXmlFile (const juce::File& f, const juce::File& strip, int frames, bool& boxByUs)
    {
        auto xml = juce::XmlDocument::parse (f);
        if (xml == nullptr || ! xml->hasTagName ("XMLReg")) return false;
        FLMidiSetup::XmlStore store (std::move (xml));
        bool mine = boxByUs;
        if (! apply (store, strip, frames, mine) || ! store.dirty) { boxByUs = mine; return false; }
        auto backup = f.getSiblingFile (f.getFileName() + ".fltool-backup");
        if (! backup.exists()) f.copyFileTo (backup);
        juce::XmlElement::TextFormat fmt; fmt.customEncoding = "utf-8";
        if (! store.root->writeTo (f, fmt)) return false;
        boxByUs = mine;
        return true;
    }

    enum class Outcome { done, unchanged, flRunning, notReady };
    inline Outcome applyNow (const FLTheme& theme, bool& boxByUs)
    {
        const bool on = theme.usesOwnFLSplash() && ! FLLocator::simpleThemes();
        const auto strip = on ? theme.bootStripFile() : juce::File();
        if (on && ! strip.existsAsFile()) return Outcome::notReady;             // Theme noch nicht in FL uebernommen
        bool changed = false;
       #if JUCE_WINDOWS || JUCE_MAC
        if (Platform::findFL().running) return Outcome::flRunning;
       #endif
       #if JUCE_WINDOWS
        FLMidiSetup::RegistryStore store;
        changed = apply (store, strip, FLTheme::bootFrames, boxByUs);
       #elif JUCE_MAC
        if (FLMidiSetup::macRegFile().existsAsFile()) changed = applyToXmlFile (FLMidiSetup::macRegFile(), strip, FLTheme::bootFrames, boxByUs);
       #else
        juce::ignoreUnused (boxByUs);
       #endif
        return changed ? Outcome::done : Outcome::unchanged;
    }

    // Gewaehltes Bild in den eigenen Ordner kopieren: bleibt so erhalten, auch wenn das Original verschoben oder geloescht wird
    inline juce::File keepCopy (const juce::File& source)
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("OstlerTekkers FL Tool").getChildFile ("Bootlogo");
        if (source.getParentDirectory() == dir) return source;
        auto target = dir.getChildFile (source.getFileName());
        if (! dir.createDirectory() || ! source.copyFileTo (target)) return source;
        for (auto& old : dir.findChildFiles (juce::File::findFiles, false)) if (old != target) old.deleteFile();
        return target;
    }
}
