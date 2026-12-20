#pragma once
#include <JuceHeader.h>
#include "Theme.h"
#include "Text.h"
#include "Media.h"
#include "LocalServer.h"
#include <array>

// FL-Studio-Theme (.flstheme): Textdatei mit Key=Value, UTF-8 mit BOM, CRLF.
// Farben sind Delphi-Farbwerte: unterste 24 Bit = Blau/Gruen/Rot, oberstes Byte meist FF.
// Aufbau wie in echten FL-Themes (z. B. dem Dracula-Theme fuer FL Studio 21).
struct FLTheme
{
    juce::String name = "OSTLERTEKKER";

    int hue = 0, saturation = 0, lightness = 0, contrast = 0, text = 0;     // Regler -128 .. 128
    juce::Colour selected, highlight, mute, option, stepEven, stepOdd, textColour;
    juce::Colour meters[6];
    juce::Colour waveColours[6];
    float waveSpots[6] { 0.0f, 0.15f, 0.3f, 0.475f, 0.9f, 1.0f };
    struct Grid { juce::Colour back; bool custom = false; int contrast = 100; };
    Grid pianoRoll, playlist, eventEditor;
    bool lightMode = false, clipsUseNoteColours = true;
    juce::Colour backColour { juce::Colours::black };

    // Hintergrund: 0-2 Logo-Wallpaper (Oel, Schwarz, Pink), 3 eigenes Bild, 4 nur Farbe,
    // 5 Video/GIF-Datei, 6 Link (YouTube, Vimeo, Giphy, direkte mp4/gif-Links), 7 Multichrome, 8 Holo Galaxy, 9 Liquid Glass
    int backgroundSource = 0;
    juce::File backgroundImage;
    // Eigenes FL-Startbild (ersetzt das FL-Studio-Logo beim Start). Steht im Theme als "SplashAnim=<Frames>-<Datei>":
    // ein waagerechter Streifen aus gleich breiten Einzelbildern (so machen es die Themes von Image-Line).
    bool flSplashOn = false;
    juce::File flSplashImage;
    juce::String backgroundMediaFile, backgroundLink;

    bool hasMovingBackground() const { return backgroundMediaSource().isNotEmpty(); }

    juce::String backgroundMediaSource() const
    {
        if (backgroundSource == 5 && juce::File (backgroundMediaFile).existsAsFile()) return backgroundMediaFile;
        if (backgroundSource == 6 && backgroundLink.trim().isNotEmpty()) return backgroundLink.trim();
        if (auto e = effect(); e != HoloFx::Effect::none) return HoloFx::sourceFor (e);
        return {};
    }

    HoloFx::Effect effect() const
    {
        return backgroundSource == 7 ? HoloFx::Effect::multichrome : backgroundSource == 8 ? HoloFx::Effect::holo
             : backgroundSource == 9 ? HoloFx::Effect::glass : HoloFx::Effect::none;
    }

    struct Blank {};
    explicit FLTheme (Blank) {}
    FLTheme() { *this = preset (0); }

    static juce::StringArray presetNames()
    {
        juce::StringArray names { "OSTLERTEKKER Pink", "Blutrot", "Chrome", "Toxic Green", "Eisblau", "Lila Rave" };
        names.add (de ("★ Multichrome (Special)"));
        names.add (de ("★ Holo Galaxy (Special)"));
        names.add (de ("★ LIVEGIG – Club (Liquid Glass)"));
        return names;
    }

    static FLTheme preset (int index)
    {
        FLTheme t { Blank{} };
        auto c = [] (juce::uint32 rgb) { return juce::Colour (0xff000000 | rgb); };
        auto fill = [&] (juce::uint32 a, juce::uint32 b, juce::uint32 cText, std::array<juce::uint32, 6> m,
                         std::array<juce::uint32, 6> w, juce::uint32 grid)
        {
            t.selected = c (a); t.highlight = c (b); t.mute = c (a); t.option = c (b);
            t.stepEven = c (a); t.stepOdd = c (b); t.textColour = c (cText);
            for (int i = 0; i < 6; ++i) { t.meters[i] = c (m[(size_t) i]); t.waveColours[i] = c (w[(size_t) i]); }
            for (auto* g : { &t.pianoRoll, &t.playlist, &t.eventEditor }) { g->back = c (grid); g->custom = true; }
            t.pianoRoll.contrast = 60; t.playlist.contrast = 40; t.eventEditor.contrast = 60;
        };
        switch (index)
        {
            default:
            case 0: // Pink + Chrome auf Schwarz
                t.name = "OSTLERTEKKER"; t.hue = -10; t.saturation = -70; t.lightness = -80; t.contrast = 20; t.text = 10;
                fill (0xe4066c, 0xd8dce3, 0xf2f2f5, { 0x5a0230, 0x9c0450, 0xe4066c, 0xff4d9e, 0xffb3d6, 0xffffff },
                      { 0x7a0338, 0xe4066c, 0xff4d9e, 0xd8dce3, 0xffffff, 0xffb3d6 }, 0x0e0e12);
                t.backgroundSource = 0; break;
            case 1: // Blutrot
                t.name = "OSTLERTEKKER Blutrot"; t.hue = 0; t.saturation = -40; t.lightness = -90; t.contrast = 25; t.text = 5;
                fill (0xd0101e, 0xff5a3c, 0xf0e6e6, { 0x3a0508, 0x700a10, 0xb0101c, 0xd0101e, 0xff5a3c, 0xffd0c0 },
                      { 0x500008, 0xb0101c, 0xff3030, 0xff8060, 0xffd0c0, 0xffffff }, 0x120608);
                t.backgroundSource = 0; break;
            case 2: // Chrome
                t.name = "OSTLERTEKKER Chrome"; t.hue = 0; t.saturation = -128; t.lightness = -60; t.contrast = 35; t.text = 20;
                fill (0xd8dce3, 0x8a8f99, 0xffffff, { 0x3a3d44, 0x5a5e66, 0x8a8f99, 0xb9bec8, 0xe9edf3, 0xffffff },
                      { 0x4b4f58, 0x8a8f99, 0xb9bec8, 0xe9edf3, 0xffffff, 0xd8dce3 }, 0x141518);
                t.backgroundSource = 1; break;
            case 3: // Toxic Green
                t.name = "OSTLERTEKKER Toxic"; t.hue = 40; t.saturation = -60; t.lightness = -95; t.contrast = 20; t.text = 0;
                fill (0x39ff14, 0xb6ff00, 0xe8ffe0, { 0x0a3a05, 0x147010, 0x22b014, 0x39ff14, 0xb6ff00, 0xffff80 },
                      { 0x0a5005, 0x22b014, 0x39ff14, 0xb6ff00, 0xffff80, 0xffffff }, 0x060c06);
                t.backgroundSource = 1; break;
            case 4: // Eisblau
                t.name = "OSTLERTEKKER Ice"; t.hue = -60; t.saturation = -30; t.lightness = -85; t.contrast = 20; t.text = 10;
                fill (0x1ad1ff, 0x9ce8ff, 0xeaf8ff, { 0x052a3a, 0x0a5070, 0x1090c0, 0x1ad1ff, 0x9ce8ff, 0xffffff },
                      { 0x053050, 0x1090c0, 0x1ad1ff, 0x9ce8ff, 0xffffff, 0xd0f4ff }, 0x060a10);
                t.backgroundSource = 1; break;
            case 5: // Lila Rave
                t.name = "OSTLERTEKKER Rave"; t.hue = 60; t.saturation = -20; t.lightness = -85; t.contrast = 25; t.text = 10;
                fill (0x8a2be2, 0xe4066c, 0xf4ecff, { 0x200840, 0x401080, 0x8a2be2, 0xc060ff, 0xe4066c, 0xffffff },
                      { 0x300a60, 0x8a2be2, 0xc060ff, 0xe4066c, 0xff80c0, 0xffffff }, 0x0c0614);
                t.backgroundSource = 2; break;
            case 6: // Multichrome: Flip-Flop-Lack violett -> blau -> tuerkis -> gruen -> gold
                t.name = "OSTLERTEKKER Multichrome"; t.hue = 30; t.saturation = -40; t.lightness = -92; t.contrast = 25; t.text = 10;
                fill (0x00d8d0, 0xa04cff, 0xeef6ff, { 0x6a00ff, 0x2050ff, 0x00d0e0, 0x5cff6a, 0xffc400, 0xff2a8a },
                      { 0x6a00ff, 0x2050ff, 0x00d0e0, 0x5cff6a, 0xffc400, 0xff2a8a }, 0x07060c);
                t.stepOdd = c (0x2050ff); t.mute = c (0xffc400);
                t.backgroundSource = 7; break;
            case 7: // Holo: holografische Regenbogenfolie
                t.name = "OSTLERTEKKER Holo"; t.hue = -30; t.saturation = -60; t.lightness = -85; t.contrast = 20; t.text = 12;
                fill (0xff9bd8, 0x9fefff, 0xf6f2ff, { 0xc9b6ff, 0x9fefff, 0x9dffd6, 0xfff3a8, 0xffb8a0, 0xffffff },
                      { 0xff9bd8, 0xc9b6ff, 0x9fefff, 0x9dffd6, 0xfff3a8, 0xffffff }, 0x0b0a12);
                t.stepOdd = c (0xc9b6ff); t.mute = c (0x9dffd6);
                t.backgroundSource = 8; break;
            case 8: // LIVEGIG: fuer dunkle Clubs - fast schwarz, maximaler Kontrast, grosse Lesbarkeit, Liquid Glass
                t.name = "OSTLERTEKKER LIVEGIG"; t.hue = 0; t.saturation = -128; t.lightness = -118; t.contrast = 60; t.text = 40;
                fill (0x2ee6ff, 0xffffff, 0xffffff, { 0x00c853, 0x64dd17, 0xc6ff00, 0xffea00, 0xff9100, 0xff1744 },
                      { 0x2ee6ff, 0x80f0ff, 0xffffff, 0xff4fd8, 0xffffff, 0xd0f8ff }, 0x030304);
                t.stepOdd = c (0xff4fd8); t.mute = c (0xff1744); t.option = c (0x2ee6ff);
                t.pianoRoll.contrast = 90; t.playlist.contrast = 70; t.eventEditor.contrast = 90;
                t.backgroundSource = 9; break;
        }
        t.backColour = juce::Colours::black;
        return t;
    }

    // ---------- Kodierung der Farben
    static juce::String encode (juce::Colour c, bool opaque)
    {
        juce::uint32 v = (opaque ? 0xff000000u : 0u) | ((juce::uint32) c.getBlue() << 16)
                       | ((juce::uint32) c.getGreen() << 8) | (juce::uint32) c.getRed();
        return juce::String ((juce::int32) v);
    }

    static juce::Colour decode (const juce::String& s)
    {
        auto v = (juce::uint32) (juce::int32) s.getLargeIntValue();
        return juce::Colour ((juce::uint8) (v & 0xff), (juce::uint8) ((v >> 8) & 0xff), (juce::uint8) ((v >> 16) & 0xff));
    }

    // ---------- Datei schreiben
    juce::String toFileText (const juce::String& backgroundPath, const juce::String& htmlPath = {}, const juce::String& splashAnim = {}) const
    {
        juce::StringArray l;
        auto add = [&l] (const char* k, const juce::String& v) { l.add (juce::String (k) + "=" + v); };
        add ("Hue", juce::String (hue));
        add ("Saturation", juce::String (saturation));
        add ("Lightness", juce::String (lightness));
        add ("Contrast", juce::String (contrast));
        add ("Text", juce::String (text));
        add ("Selected", encode (selected, true));
        add ("Highlight", encode (highlight, true));
        add ("Mute", encode (mute, true));
        add ("Option", encode (option, true));
        add ("StepEven", encode (stepEven, true));
        add ("StepOdd", encode (stepOdd, true));
        add ("Lightmode", lightMode ? "1" : "0");
        add ("OverrideClips", clipsUseNoteColours ? "1" : "0");
        add ("TextColor", encode (textColour, false));
        for (int i = 0; i < 6; ++i)
            l.add ("Meter" + juce::String (i) + "=" + encode (meters[i], true));
        for (int i = 0; i < 6; ++i)
        {
            l.add ("WaveClr" + juce::String (i) + "=" + encode (waveColours[i], true));
            l.add ("WaveSpc" + juce::String (i) + "=" + juce::String (waveSpots[i], 3).trimCharactersAtEnd ("0").trimCharactersAtEnd ("."));
        }
        auto grid = [&] (const char* p, const Grid& g)
        {
            l.add (juce::String (p) + "Gridback=" + encode (g.back, false));
            l.add (juce::String (p) + "GridCustom=" + (g.custom ? "1" : "0"));
            l.add (juce::String (p) + "GridContrast=" + juce::String (g.contrast));
        };
        grid ("PR", pianoRoll);
        grid ("PL", playlist);
        grid ("EE", eventEditor);
        add ("BackMode", "2");                         // 2 = Bild (wie in echten Themes)
        add ("BackPicFilename", backgroundPath);
        add ("BackHTMLFileName", htmlPath.isNotEmpty() ? htmlPath : juce::String ("Default.txt"));
        if (splashAnim.isNotEmpty()) add ("SplashAnim", splashAnim);
        add ("BackColor", encode (backColour, true));
        return l.joinIntoString ("\r\n") + "\r\n";
    }

    // ---------- Datei lesen (eigene oder fremde Themes)
    void fromFileText (const juce::String& content)
    {
        for (auto line : juce::StringArray::fromLines (content))
        {
            line = line.trim();
            if (line.startsWithChar (0xfeff)) line = line.substring (1);
            auto k = line.upToFirstOccurrenceOf ("=", false, false).trim();
            auto v = line.fromFirstOccurrenceOf ("=", false, false).trim();
            if (k.isEmpty()) continue;
            auto num = [&] { return juce::jlimit (-128, 128, v.getIntValue()); };
            if (k == "Hue") hue = num();               else if (k == "Saturation") saturation = num();
            else if (k == "Lightness") lightness = num(); else if (k == "Contrast") contrast = num();
            else if (k == "Text") text = num();
            else if (k == "Selected") selected = decode (v);   else if (k == "Highlight") highlight = decode (v);
            else if (k == "Mute") mute = decode (v);           else if (k == "Option") option = decode (v);
            else if (k == "StepEven") stepEven = decode (v);   else if (k == "StepOdd") stepOdd = decode (v);
            else if (k == "TextColor") textColour = decode (v);
            else if (k == "Lightmode") lightMode = v == "1";
            else if (k == "OverrideClips") clipsUseNoteColours = v == "1";
            else if (k == "BackColor") backColour = decode (v);
            else if (k.startsWith ("Meter")) { int i = k.getTrailingIntValue(); if (i >= 0 && i < 6) meters[i] = decode (v); }
            else if (k.startsWith ("WaveClr")) { int i = k.getTrailingIntValue(); if (i >= 0 && i < 6) waveColours[i] = decode (v); }
            else if (k.startsWith ("WaveSpc")) { int i = k.getTrailingIntValue(); if (i >= 0 && i < 6) waveSpots[i] = (float) v.getDoubleValue(); }
            else
            {
                for (auto [prefix, g] : { std::pair<const char*, Grid*> { "PR", &pianoRoll }, { "PL", &playlist }, { "EE", &eventEditor } })
                {
                    if (k == juce::String (prefix) + "Gridback") g->back = decode (v);
                    else if (k == juce::String (prefix) + "GridCustom") g->custom = v == "1";
                    else if (k == juce::String (prefix) + "GridContrast") g->contrast = juce::jlimit (0, 100, v.getIntValue());
                }
            }
        }
    }

    // Einstellungen des Launchers merken
    void save (juce::PropertiesFile& p) const
    {
        p.setValue ("theme.name", name);
        p.setValue ("theme.data", toFileText ({}));
        p.setValue ("theme.bgSource", backgroundSource);
        p.setValue ("theme.bgImage", backgroundImage.getFullPathName());
        p.setValue ("theme.bgMedia", backgroundMediaFile);
        p.setValue ("theme.bgLink", backgroundLink);
        p.setValue ("theme.flSplashOn", flSplashOn);
        p.setValue ("theme.flSplashImage", flSplashImage.getFullPathName());
    }

    void load (juce::PropertiesFile& p)
    {
        if (! p.containsKey ("theme.data")) return;
        name = p.getValue ("theme.name", name);
        fromFileText (p.getValue ("theme.data"));
        backgroundSource = juce::jlimit (0, 9, p.getIntValue ("theme.bgSource", backgroundSource));
        backgroundImage = juce::File (p.getValue ("theme.bgImage"));
        backgroundMediaFile = p.getValue ("theme.bgMedia");
        backgroundLink = p.getValue ("theme.bgLink");
        flSplashOn = p.getBoolValue ("theme.flSplashOn", false);
        flSplashImage = juce::File (p.getValue ("theme.flSplashImage"));
    }

    bool usesOwnFLSplash() const { return flSplashOn && flSplashImage.existsAsFile(); }

    // Groesse eines Einzelbilds: das Bild wird proportional in diesen Rahmen eingepasst (wie die Image-Line-Themes,
    // deren Startbilder etwa 400 x 570 bzw. 800 x 400 Pixel gross sind).
    static constexpr int splashMaxW = 800, splashMaxH = 570, splashFrames = 24;

    // Baut den Startbild-Streifen: jedes Bild (PNG, JPG, GIF – erstes Bild) wird automatisch skaliert und
    // in splashFrames Schritten weich eingeblendet (leicht wachsend). Durchsichtige Bereiche bleiben durchsichtig.
    static juce::Image makeSplashStrip (const juce::File& source, int& frameW, int& frameH)
    {
        auto img = juce::ImageFileFormat::loadFrom (source);
        if (! img.isValid()) return {};
        img = img.convertedToFormat (juce::Image::ARGB);
        double scale = std::min ({ 1.0 * splashMaxW / img.getWidth(), 1.0 * splashMaxH / img.getHeight(), 4.0 });
        frameW = std::max (16, juce::roundToInt (img.getWidth() * scale));
        frameH = std::max (16, juce::roundToInt (img.getHeight() * scale));
        // hochwertig verkleinern: in Schritten halbieren, dann auf Endgroesse
        auto scaled = img;
        while (scaled.getWidth() / 2 >= frameW && scaled.getHeight() / 2 >= frameH)
            scaled = scaled.rescaled (scaled.getWidth() / 2, scaled.getHeight() / 2, juce::Graphics::highResamplingQuality);
        scaled = scaled.rescaled (frameW, frameH, juce::Graphics::highResamplingQuality);
        juce::Image strip (juce::Image::ARGB, frameW * splashFrames, frameH, true);
        juce::Graphics g (strip);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        for (int f = 0; f < splashFrames; ++f)
        {
            float t = (float) f / (splashFrames - 1);
            float ease = 1.0f - std::pow (1.0f - t, 3.0f);
            float z = 0.9f + 0.1f * ease;
            auto dst = juce::Rectangle<float> ((float) f * frameW, 0, (float) frameW, (float) frameH)
                           .withSizeKeepingCentre (frameW * z, frameH * z);
            g.setOpacity (ease);
            g.drawImage (scaled, dst);
        }
        return strip;
    }

    // ---------- Installieren
    static juce::File themeFolder()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Image-Line/FL Studio/Settings/Themes");
    }

    juce::String fileStem() const
    {
        juce::String s;
        for (auto ch : name)
            if (juce::CharacterFunctions::isLetterOrDigit (ch) || ch == '-' || ch == '_' || ch == ' ')
                s += juce::String::charToString (ch);
        s = s.trim().replaceCharacter (' ', '_');
        return s.isEmpty() ? "OSTLERTEKKER" : s;
    }

    // Logo-Wallpaper (Oel, Schwarz, Pink-Glow)
    static juce::Image renderWallpaper (int w, int h, int style, bool scanlines, juce::Colour accent = Theme::red)
    {
        juce::Image img (juce::Image::RGB, juce::jmax (1, w), juce::jmax (1, h), true);
        juce::Graphics g (img);
        auto r = img.getBounds().toFloat();
        Theme::paintOil (g, r, 3.7f, style);
        auto logo = Theme::logo();
        auto area = r.withSizeKeepingCentre (r.getWidth() * 0.5f, r.getHeight() * 0.3f);
        if (style == 2)
        {
            g.setColour (accent.withAlpha (0.2f));
            g.drawImage (logo, area.expanded (r.getWidth() * 0.01f), juce::RectanglePlacement::centred, true);
        }
        g.setOpacity (0.92f);
        g.drawImage (logo, area, juce::RectanglePlacement::centred);
        g.setOpacity (1.0f);
        if (scanlines)
        {
            g.setColour (juce::Colours::black.withAlpha (0.18f));
            int step = juce::jmax (3, h / 360);
            for (int y = 0; y < h; y += step) g.fillRect (0, y, w, juce::jmax (1, step / 3));
        }
        juce::ColourGradient vig (juce::Colours::transparentBlack, r.getCentreX(), r.getCentreY(),
                                  juce::Colours::black.withAlpha (0.7f), 0, 0, true);
        g.setGradientFill (vig);
        g.fillRect (r);
        return img;
    }

    juce::Image backgroundPicture (int w, int h) const
    {
        if (backgroundSource <= 2)
            return renderWallpaper (w, h, backgroundSource, true, selected);
        if (auto e = effect(); e != HoloFx::Effect::none)
            return HoloFx::render (e, w, h, true);
        if (backgroundSource == 3 && backgroundImage.existsAsFile())
            return juce::ImageFileFormat::loadFrom (backgroundImage);
        if (backgroundSource == 5 || backgroundSource == 6)
        {
            // Standbild fuer FL auf dem Mac: erstes Bild eines GIFs, sonst das Logo-Wallpaper
            if (backgroundSource == 5 && Media::kindOf (backgroundMediaFile) == Media::Kind::gif)
            {
                auto first = juce::ImageFileFormat::loadFrom (juce::File (backgroundMediaFile));
                if (first.isValid()) return first;
            }
            return renderWallpaper (w, h, 0, true, selected);
        }
        juce::Image img (juce::Image::RGB, juce::jmax (1, w), juce::jmax (1, h), false);
        img.clear (img.getBounds(), backColour);
        return img;
    }

    static bool writePng (const juce::Image& img, const juce::File& f)
    {
        f.deleteFile();
        juce::FileOutputStream out (f);
        return out.openedOk() && juce::PNGImageFormat().writeImageToStream (img, out);
    }

    // Schreibt Theme, Vorschaubild (thm<name>.jpg) und Hintergrund in den Theme-Ordner von FL
    juce::Result install (juce::Point<int> screenSize) const
    {
        auto dir = themeFolder();
        if (! dir.createDirectory()) return juce::Result::fail (de ("Theme-Ordner nicht beschreibbar: ") + dir.getFullPathName());
        auto stem = fileStem();

        auto bg = dir.getChildFile (stem + "_Hintergrund.png");
        auto pic = backgroundPicture (screenSize.x, screenSize.y);
        if (! pic.isValid())
            return juce::Result::fail ("Hintergrundbild konnte nicht erstellt werden.");
        pic = pic.convertedToFormat (juce::Image::RGB);
        {
            juce::Graphics g (pic);
            Media::paintWatermark (g, pic.getBounds().toFloat(), 0.3f);     // festes Wasserzeichen
        }
        if (! writePng (pic, bg))
            return juce::Result::fail ("Hintergrundbild konnte nicht gespeichert werden.");

        // Bewegter Hintergrund: HTML-Seite (FL unter Windows: View -> Background -> HTML document)
        juce::String htmlPath;
        if (hasMovingBackground())
        {
            Media::Options mo;
            mo.background = backColour;
            auto source = backgroundMediaSource();
            auto kind = Media::kindOf (source);
            auto localDir = dir.getChildFile (stem + "_Hintergrund");
            if (kind == Media::Kind::youtube || kind == Media::Kind::vimeo)
            {
                // YouTube/Vimeo brauchen eine Web-Adresse: Seite kommt vom FL Tool (laeuft neben FL im Hintergrund)
                auto served = Media::writePage (LocalServer::root().getChildFile ("flbg"), source, mo);
                auto url = Media::pageUrl (served);
                localDir.createDirectory();
                localDir.getChildFile ("index.html").replaceWithText (
                    "<!doctype html><html><head><meta charset=\"utf-8\"><meta http-equiv=\"refresh\" content=\"0; url=" + url + "\">"
                    "<style>html,body{margin:0;background:#000}</style></head><body><script>location.replace('" + url + "');</script></body></html>\n");
                htmlPath = localDir.getChildFile ("index.html").getFullPathName();
            }
            else
            {
                htmlPath = Media::writePage (localDir, source, mo).getFullPathName();
            }
        }

        // Vorschaubild fuer die Theme-Auswahl in FL (Groesse wie bei echten Themes)
        juce::Image badge (juce::Image::RGB, 259, 146, true);
        {
            juce::Graphics g (badge);
            g.drawImage (pic, badge.getBounds().toFloat(), juce::RectanglePlacement::fillDestination);
            for (int i = 0; i < 6; ++i)
            {
                g.setColour (meters[i]);
                g.fillRect (10 + i * 14, 120, 10, 16);
            }
            g.setColour (selected);
            g.fillRect (0, 0, 259, 4);
        }
        auto badgeFile = dir.getChildFile ("thm" + stem + ".jpg");
        badgeFile.deleteFile();
        {
            juce::FileOutputStream out (badgeFile);
            juce::JPEGImageFormat jpg;
            jpg.setQuality (0.9f);
            if (out.openedOk()) jpg.writeImageToStream (badge, out);
        }

        // Eigenes FL-Startbild
        juce::String splashAnim;
        auto splashFile = dir.getChildFile (stem + "_Startbild.png");
        if (usesOwnFLSplash())
        {
            int fw = 0, fh = 0;
            auto strip = makeSplashStrip (flSplashImage, fw, fh);
            if (! strip.isValid()) return juce::Result::fail (de ("Startbild konnte nicht gelesen werden: ") + flSplashImage.getFileName());
            if (! writePng (strip, splashFile)) return juce::Result::fail ("Startbild konnte nicht gespeichert werden.");
            splashAnim = juce::String (splashFrames) + "-" + splashFile.getFileName();
        }
        else splashFile.deleteFile();

        juce::MemoryOutputStream content;
        content.writeByte ((char) 0xef); content.writeByte ((char) 0xbb); content.writeByte ((char) 0xbf);   // UTF-8 BOM
        // Bild nur mit Dateinamen eintragen - so wie die Themes von Image-Line (liegt im selben Ordner).
        // HTML-Hintergrund kann nur FL fuer Windows; FL fuer Mac wird davon komplett weiss.
       #if JUCE_WINDOWS
        content << toFileText (bg.getFileName(), htmlPath, splashAnim);
       #else
        juce::ignoreUnused (htmlPath);
        content << toFileText (bg.getFileName(), {}, splashAnim);
       #endif
        auto file = dir.getChildFile (stem + ".flstheme");
        if (! file.replaceWithData (content.getData(), content.getDataSize()))
            return juce::Result::fail ("Theme-Datei konnte nicht geschrieben werden.");
        return juce::Result::ok();
    }
};
