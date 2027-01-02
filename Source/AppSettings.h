#pragma once
#include <JuceHeader.h>
#include "NanoConfig.h"
#include "FLLocator.h"
#include "Text.h"
#include "FLTheme.h"

struct OverlaySettings
{
    bool enabled = false;
    bool onlyWhenFront = true;       // nur zeigen, wenn FL das aktive Programm ist
    float scanlines = 0.25f;         // 0 = aus
    float vignette = 0.45f;
    int tint = 0;                    // 0 aus, 1 Pink, 2 Rot, 3 Blau, 4 Gruen, 5 Lila
    float tintAmount = 0.08f;
    bool border = true;              // leuchtender Rahmen
    bool watermark = true;
    int corner = 3;                  // 0 oben links, 1 oben rechts, 2 unten links, 3 unten rechts
    float watermarkSize = 0.16f;     // Anteil der Fensterbreite
    float watermarkOpacity = 0.35f;
    bool flicker = false;            // Roehren-Flackern (kostet etwas CPU)
    // Video / GIF / Link halbtransparent ueber FL (vor allem fuer den Mac, dort hat FL keinen HTML-Hintergrund)
    bool mediaOn = false;
    int mediaSource = 2;             // 2 wie im FL-Design, 10 Multichrome, 11 Holo Galaxy, 12 Liquid Glass (0/1 alt, ungenutzt)
    juce::String mediaFile, mediaLink;
    float mediaOpacity = 0.22f;

    static juce::Colour tintColour (int i)
    {
        const juce::uint32 c[] = { 0x00000000, 0xffe4066c, 0xffd0101e, 0xff1a5cff, 0xff10c060, 0xff8a2be2 };
        return juce::Colour (c[juce::jlimit (0, 5, i)]);
    }
};

struct AppSettings
{
    juce::File flPath;
    juce::String splashText;         // zusaetzlicher Text unter dem Logo
    bool showLogo = true;
    juce::String splashSubText = "FL STUDIO WIRD GELADEN";
    int splashBackground = 0;        // 0 eingebaut, 1 Bild, 2 Video/GIF-Datei, 3 Link, 4 Multichrome, 5 Holo Galaxy, 6 Liquid Glass
    juce::File splashImage;
    int splashImageMode = 0;         // eigenes Bild/GIF: 0 automatisch, 1 als Logo in der Mitte, 2 ganzer Hintergrund
    juce::String splashMediaFile, splashLink;
    juce::File sound;                // leer = eingebauter Startsound
    bool soundOn = true;
    int builtInSound = 0;            // eingebauter Bootsound (StartSound::builtInNames)
    // Auswahl fuer die Listen: 0..4 eingebaute Sounds, 5 eigene Datei, 6 aus
    static constexpr int soundChoiceFile = 5, soundChoiceOff = 6;
    int soundChoice() const { return ! soundOn ? soundChoiceOff : sound.existsAsFile() ? soundChoiceFile : juce::jlimit (0, 4, builtInSound); }
    void setSoundChoice (int c)
    {
        soundOn = c != soundChoiceOff;
        if (c >= 0 && c < soundChoiceFile) { builtInSound = c; sound = juce::File(); }
    }
    float volume = 0.8f;
    double seconds = 8.0;            // so lange bleibt der Startscreen mindestens
    bool fullscreen = false;
    bool glitch = true;
    bool closeAfterLaunch = true;    // ohne Overlay: Tool nach dem FL-Start schliessen
    bool keepScriptUpdated = true;
    bool novaPort = true;            // NovaStage legt seinen MIDI-Port selbst an (aus, wenn man ihn loescht)
    juce::String midiPorts;          // eigene virtuelle MIDI-Ports (MidiPorts::Manager::toString)
    int nanoDevices = 0;             // wie viele nanoKONTROL2: 0 automatisch, 1 bis 3
    bool blackTone = false;          // Oberflaeche: Anthrazit oder tiefes Schwarz
    bool glassTone = false;          // Oberflaeche: Liquid Glass (geht vor blackTone)
    bool compactSidebar = false;     // Seitenleiste nur mit Symbolen
    bool pinned = false;             // Pinnadel: Hauptfenster bleibt ueber FL
    bool nanoLive = true;            // Vorschau live auf dem echten nanoKONTROL2 (wenn FL nicht laeuft)
    int charmSide = 2;               // Fenster-Anhaenger: 0 aus, 1 links, 2 rechts
    int charmMotif = 0;              // 0 Original-Becher, 1 eigenes Bild
    bool charmRemoveBg = true;       // Hintergrund des eigenen Bilds entfernen
    juce::String charmImage;         // freigestelltes eigenes Motiv (PNG im App-Ordner)
    juce::File charmImageFile() const { return charmMotif == 1 && charmImage.isNotEmpty() ? juce::File (charmImage) : juce::File(); }
    juce::String language = "auto";  // "auto" (Systemsprache), "de", "en"

    bool wantsEnglish() const
    {
        if (language == "en") return true;
        if (language == "de") return false;
        return ! juce::SystemStats::getDisplayLanguage().startsWithIgnoreCase ("de");
    }
    OverlaySettings overlay;
    juce::int64 updateLastCheck = 0, updateSnoozeUntil = 0;   // Millisekunden seit 1970
    FLTheme theme;
    bool meterOn = false, meterWave = false;      // Mini-Meter ueber FL: an, Wellenform statt Spektrum
    juce::String meterBounds;
    bool splashBoxByUs = false;     // das FL Tool hat in FL "Show startup splash screen" eingeschaltet
    bool themeAutoInstall = false;   // Theme bei jedem FL-Start neu in FL schreiben
    Nano::Settings nano;

    // Quelle fuer den Startscreen-Hintergrund als Video/GIF/Link (leer = keiner)
    juce::String splashMediaSource() const
    {
        if (splashBackground == 2 && juce::File (splashMediaFile).existsAsFile()) return splashMediaFile;
        if (splashBackground == 3 && splashLink.trim().isNotEmpty()) return splashLink.trim();
        if (splashBackground == 4) return HoloFx::sourceFor (HoloFx::Effect::multichrome);
        if (splashBackground == 5) return HoloFx::sourceFor (HoloFx::Effect::holo);
        if (splashBackground == 6) return HoloFx::sourceFor (HoloFx::Effect::glass);
        return {};
    }

    // Quelle fuer das Overlay-Video
    juce::String overlayMediaSource() const
    {
        const auto& o = overlay;
        // Ueber FL laufen nur noch die eigenen Effekte (vom Tool selbst gezeichnet). Eine Web-Ansicht ueber FL
        // wurde auf dem Mac weiss und hat FL komplett verdeckt - Videos/Links laufen deshalb nur im Startbildschirm.
        if (o.mediaSource == 10) return HoloFx::sourceFor (HoloFx::Effect::multichrome);
        if (o.mediaSource == 11) return HoloFx::sourceFor (HoloFx::Effect::holo);
        if (o.mediaSource == 12) return HoloFx::sourceFor (HoloFx::Effect::glass);
        if (o.mediaSource == 2 && theme.effect() != HoloFx::Effect::none) return HoloFx::sourceFor (theme.effect());
        return {};
    }

    std::unique_ptr<juce::PropertiesFile> file;

    AppSettings()
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "OstlerTekkers FL Tool";
        o.folderName = "OstlerTekkers FL Tool";
        o.filenameSuffix = "settings";
        o.osxLibrarySubFolder = "Application Support";
        file = std::make_unique<juce::PropertiesFile> (o);
        // Vor der Umstellung auf die Sample-Zuweisungen (2.0.73) die bisherigen Einstellungen einmal sichern
        if (file->getFile().existsAsFile() && ! file->containsKey ("nano.samples"))
        {
            auto backup = file->getFile().getSiblingFile ("Sicherungen").getChildFile ("Einstellungen_vor_2.0.73.settings");
            if (! backup.existsAsFile() && backup.getParentDirectory().createDirectory()) file->getFile().copyFileTo (backup);
        }
        load();
    }

    void load()
    {
        auto& p = *file;
        flPath = juce::File (p.getValue ("fl.path"));
        if (! FLLocator::isValid (flPath)) flPath = FLLocator::find();
        splashText = p.getValue ("splash.text", splashText);
        showLogo = p.getBoolValue ("splash.logo", showLogo);
        splashSubText = p.getValue ("splash.subtext", splashSubText);
        splashImage = juce::File (p.getValue ("splash.image"));
        splashBackground = p.getIntValue ("splash.bg", splashImage.existsAsFile() ? 1 : 0);
        splashImageMode = juce::jlimit (0, 2, p.getIntValue ("splash.imageMode", 0));
        splashMediaFile = p.getValue ("splash.mediaFile");
        splashLink = p.getValue ("splash.link");
        sound = juce::File (p.getValue ("splash.sound"));
        soundOn = p.getBoolValue ("splash.soundOn", soundOn);
        builtInSound = juce::jlimit (0, 4, p.getIntValue ("splash.builtInSound", 0));
        volume = (float) p.getDoubleValue ("splash.volume", volume);
        seconds = p.getDoubleValue ("splash.seconds", seconds);
        fullscreen = p.getBoolValue ("splash.fullscreen", fullscreen);
        glitch = p.getBoolValue ("splash.glitch", glitch);
        closeAfterLaunch = p.getBoolValue ("closeAfterLaunch", closeAfterLaunch);
        keepScriptUpdated = p.getBoolValue ("nano.keepUpdated", keepScriptUpdated);
        nanoLive = p.getBoolValue ("nano.live", nanoLive);
        pinned = p.getBoolValue ("window.pinned", pinned);
        blackTone = p.getBoolValue ("ui.black", blackTone); glassTone = p.getBoolValue ("ui.glass", glassTone);
        compactSidebar = p.getBoolValue ("ui.compact", compactSidebar);
        Nano::Samples::store() = Nano::Samples::parse (juce::StringArray::fromLines (p.getValue ("nano.samples")));
        nanoDevices = juce::jlimit (0, 3, p.getIntValue ("nano.devices", nanoDevices));
        midiPorts = p.getValue ("midi.ports");
        novaPort = p.getBoolValue ("midi.novaPort", novaPort);
        charmSide = juce::jlimit (0, 2, p.getIntValue ("charm.side", charmSide));
        charmMotif = juce::jlimit (0, 1, p.getIntValue ("charm.motif", charmMotif));
        charmImage = p.getValue ("charm.image", charmImage);
        charmRemoveBg = p.getBoolValue ("charm.removeBg", charmRemoveBg);
        language = p.getValue ("language", language);

        auto& o = overlay;
        o.enabled = p.getBoolValue ("overlay.enabled", o.enabled);
        o.onlyWhenFront = p.getBoolValue ("overlay.onlyFront", o.onlyWhenFront);
        o.scanlines = (float) p.getDoubleValue ("overlay.scanlines", o.scanlines);
        o.vignette = (float) p.getDoubleValue ("overlay.vignette", o.vignette);
        o.tint = p.getIntValue ("overlay.tint", o.tint);
        o.tintAmount = (float) p.getDoubleValue ("overlay.tintAmount", o.tintAmount);
        o.border = p.getBoolValue ("overlay.border", o.border);
        o.watermark = p.getBoolValue ("overlay.watermark", o.watermark);
        o.corner = p.getIntValue ("overlay.corner", o.corner);
        o.watermarkSize = (float) p.getDoubleValue ("overlay.wmSize", o.watermarkSize);
        o.watermarkOpacity = (float) p.getDoubleValue ("overlay.wmOpacity", o.watermarkOpacity);
        o.flicker = p.getBoolValue ("overlay.flicker", o.flicker);
        o.mediaOn = p.getBoolValue ("overlay.mediaOn", o.mediaOn);
        o.mediaSource = p.getIntValue ("overlay.mediaSource", o.mediaSource);
        o.mediaFile = p.getValue ("overlay.mediaFile");
        o.mediaLink = p.getValue ("overlay.mediaLink");
        o.mediaOpacity = (float) p.getDoubleValue ("overlay.mediaOpacity", o.mediaOpacity);
        if (! p.getBoolValue ("overlay.noWebFix", false))      // einmalig: alte Einstellung, die FL weiss gemacht hat, abschalten
        {
            o.mediaOn = false;
            o.mediaSource = 2;
            p.setValue ("overlay.noWebFix", true);
        }
        if (o.mediaSource < 2 || (o.mediaSource > 2 && o.mediaSource < 10) || o.mediaSource > 12) o.mediaSource = 2;
        // Version 2: schlichter Aufbau - Farbfilter, Rahmen, Extra-Logo und Flackern gibt es nicht mehr
        o.tint = 0; o.border = false; o.watermark = false; o.flicker = false; o.onlyWhenFront = true;
        updateLastCheck = p.getValue ("update.lastCheck", "0").getLargeIntValue();
        updateSnoozeUntil = p.getValue ("update.snooze", "0").getLargeIntValue();
        // Werte begrenzen (z. B. aus einem geteilten Setup von jemand anderem)
        splashBackground = juce::jlimit (0, 6, splashBackground);
        volume = juce::jlimit (0.0f, 1.0f, volume);
        seconds = juce::jlimit (3.0, 30.0, seconds);
        if (language != "de" && language != "en") language = "auto";
        o.scanlines = juce::jlimit (0.0f, 1.0f, o.scanlines);
        o.vignette = juce::jlimit (0.0f, 1.0f, o.vignette);
        o.watermarkSize = juce::jlimit (0.02f, 0.5f, o.watermarkSize);
        o.watermarkOpacity = juce::jlimit (0.0f, 1.0f, o.watermarkOpacity);
        o.mediaOpacity = juce::jlimit (0.0f, 1.0f, o.mediaOpacity);
        o.corner = juce::jlimit (0, 3, o.corner);
        theme.load (p);
        meterOn = p.getBoolValue ("meter.on", false);
        meterWave = p.getBoolValue ("meter.wave", false);
        meterBounds = p.getValue ("meter.bounds");
        splashBoxByUs = p.getBoolValue ("fl.splashBoxByUs", false);
        themeAutoInstall = p.getBoolValue ("theme.autoInstall", themeAutoInstall);
        nano.load (p);
    }

    void save()
    {
        auto& p = *file;
        p.setValue ("fl.path", flPath.getFullPathName());
        p.setValue ("splash.text", splashText);
        p.setValue ("splash.logo", showLogo);
        p.setValue ("splash.subtext", splashSubText);
        p.setValue ("splash.image", splashImage.getFullPathName());
        p.setValue ("splash.imageMode", splashImageMode);
        p.setValue ("splash.bg", splashBackground);
        p.setValue ("splash.mediaFile", splashMediaFile);
        p.setValue ("splash.link", splashLink);
        p.setValue ("splash.sound", sound.getFullPathName());
        p.setValue ("splash.soundOn", soundOn);
        p.setValue ("splash.builtInSound", builtInSound);
        p.setValue ("splash.volume", (double) volume);
        p.setValue ("splash.seconds", seconds);
        p.setValue ("splash.fullscreen", fullscreen);
        p.setValue ("splash.glitch", glitch);
        p.setValue ("closeAfterLaunch", closeAfterLaunch);
        p.setValue ("nano.keepUpdated", keepScriptUpdated);
        p.setValue ("nano.live", nanoLive);
        p.setValue ("window.pinned", pinned);
        p.setValue ("ui.black", blackTone); p.setValue ("ui.glass", glassTone);
        p.setValue ("ui.compact", compactSidebar);
        p.setValue ("nano.devices", nanoDevices);
        p.setValue ("midi.ports", midiPorts);
        p.setValue ("midi.novaPort", novaPort);
        p.setValue ("nano.samples", Nano::Samples::lines (Nano::Samples::store()).joinIntoString ("\n"));
        p.setValue ("charm.side", charmSide);
        p.setValue ("charm.motif", charmMotif);
        p.setValue ("charm.image", charmImage);
        p.setValue ("charm.removeBg", charmRemoveBg);
        p.setValue ("language", language);
        p.setValue ("fl.splashBoxByUs", splashBoxByUs);
        p.setValue ("meter.on", meterOn);
        p.setValue ("meter.wave", meterWave);
        p.setValue ("meter.bounds", meterBounds);

        auto& o = overlay;
        p.setValue ("overlay.enabled", o.enabled);
        p.setValue ("overlay.onlyFront", o.onlyWhenFront);
        p.setValue ("overlay.scanlines", (double) o.scanlines);
        p.setValue ("overlay.vignette", (double) o.vignette);
        p.setValue ("overlay.tint", o.tint);
        p.setValue ("overlay.tintAmount", (double) o.tintAmount);
        p.setValue ("overlay.border", o.border);
        p.setValue ("overlay.watermark", o.watermark);
        p.setValue ("overlay.corner", o.corner);
        p.setValue ("overlay.wmSize", (double) o.watermarkSize);
        p.setValue ("overlay.wmOpacity", (double) o.watermarkOpacity);
        p.setValue ("overlay.flicker", o.flicker);
        p.setValue ("overlay.mediaOn", o.mediaOn);
        p.setValue ("overlay.mediaSource", o.mediaSource);
        p.setValue ("overlay.mediaFile", o.mediaFile);
        p.setValue ("overlay.mediaLink", o.mediaLink);
        p.setValue ("overlay.mediaOpacity", (double) o.mediaOpacity);
        p.setValue ("update.lastCheck", juce::String (updateLastCheck));
        p.setValue ("update.snooze", juce::String (updateSnoozeUntil));
        theme.save (p);
        p.setValue ("theme.autoInstall", themeAutoInstall);
        nano.save (p);
        p.saveIfNeeded();
    }
};
