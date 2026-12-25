#pragma once
#include <JuceHeader.h>
#include "NanoConfig.h"
#include "FLLocator.h"
#include "Text.h"
#include "FLTheme.h"

// Eigenes Bild im Channel Rack (FL-Design -> Channel Rack Background)
struct RackBackgroundSettings
{
    bool on = false;
    juce::File image;                // Kopie im Ordner des FL Tools
    juce::String imageName;          // Name der Originaldatei (Anzeige)
    float transparency = 0.4f;       // 0 = voll sichtbar, 1 = unsichtbar
    float size = 1.0f;               // 1 = fuellt das Rack
    float posX = 0.5f, posY = 0.5f;  // 0..1
};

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
    bool nanoLive = true;            // Vorschau live auf dem echten nanoKONTROL2 (wenn FL nicht laeuft)
    RackBackgroundSettings rackBackground;
    std::function<void()> onRackBackgroundChanged;       // setzt Main.cpp (Verbindung zum laufenden Hintergrund)
    std::function<int()> rackBackgroundState;            // RackBg::State als Zahl, fuer die Anzeige
    int charmSide = 2;               // Fenster-Anhaenger: 0 aus, 1 links, 2 rechts
    int charmMotif = 0;              // 0 Original-Becher, 1 eigenes Bild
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
        charmSide = juce::jlimit (0, 2, p.getIntValue ("charm.side", charmSide));
        {
            auto& r = rackBackground;
            r.on = p.getBoolValue ("rack.on", r.on);
            r.image = juce::File::isAbsolutePath (p.getValue ("rack.image")) ? juce::File (p.getValue ("rack.image")) : juce::File();
            r.imageName = p.getValue ("rack.imageName");
            r.transparency = juce::jlimit (0.0f, 1.0f, (float) p.getDoubleValue ("rack.transparency", r.transparency));
            r.size = juce::jlimit (0.25f, 3.0f, (float) p.getDoubleValue ("rack.size", r.size));
            r.posX = juce::jlimit (0.0f, 1.0f, (float) p.getDoubleValue ("rack.posX", r.posX));
            r.posY = juce::jlimit (0.0f, 1.0f, (float) p.getDoubleValue ("rack.posY", r.posY));
        }
        charmMotif = juce::jlimit (0, 1, p.getIntValue ("charm.motif", charmMotif));
        charmImage = p.getValue ("charm.image", charmImage);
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
        p.setValue ("charm.side", charmSide);
        p.setValue ("rack.on", rackBackground.on);
        p.setValue ("rack.image", rackBackground.image.getFullPathName());
        p.setValue ("rack.imageName", rackBackground.imageName);
        p.setValue ("rack.transparency", (double) rackBackground.transparency);
        p.setValue ("rack.size", (double) rackBackground.size);
        p.setValue ("rack.posX", (double) rackBackground.posX);
        p.setValue ("rack.posY", (double) rackBackground.posY);
        p.setValue ("charm.motif", charmMotif);
        p.setValue ("charm.image", charmImage);
        p.setValue ("language", language);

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
