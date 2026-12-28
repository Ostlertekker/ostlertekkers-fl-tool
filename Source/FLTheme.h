#pragma once
#include <JuceHeader.h>
#include "Theme.h"
#include "Text.h"
#include "Media.h"
#include "LocalServer.h"
#include "FLLocator.h"
#include "FLMidiSetup.h"
#include "CharmImage.h"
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
    juce::Colour noteColours[16];       // Notenfarben (NoteColor0-15), nur geschrieben wenn useNoteColours
    bool useNoteColours = false;
    float waveSpots[6] { 0.0f, 0.15f, 0.3f, 0.475f, 0.9f, 1.0f };
    struct Grid { juce::Colour back; bool custom = false; int contrast = 100; };
    Grid pianoRoll, playlist, eventEditor;
    bool lightMode = false, clipsUseNoteColours = true;
    juce::Colour backColour { juce::Colours::black };

    // Hintergrund: 0-2 Logo-Wallpaper (Oel, Schwarz, Pink), 3 eigenes Bild, 4 nur Farbe,
    // 5 Video/GIF-Datei, 6 Link (YouTube, Vimeo, Giphy, direkte mp4/gif-Links),
    // 7.. animierte Effekte des Tools (7 Multichrome, 8 Holo Galaxy, 9 Liquid Glass, 10 Fluessiges Chrom, 11 Laser Bunker,
    // 12 Tunnel 666, 13 Plasma Rave, 14 Oelfilm, 15 Nordlicht, 16 Neon Raster, 17 Lava Bude, 18 Bass Welle)
    static constexpr int firstEffectSource = 7, lastSource = firstEffectSource + HoloFx::effectCount - 1;
    int backgroundSource = 0;
    float fxSpeed = 1.0f;              // Tempo der Animation (0,25 .. 3)
    bool fxThemeColours = false;       // Effekt in den Farben des Themes statt in seinen eigenen

    // FL-Bootlogo (Startbild in FL): Quelle 0 = OSTLERTEKKER-Logo, 1 = eigener Text, 2 = eigenes Bild.
    // Animation 0 Einblenden, 1 Glitch, 2 Chrome-Glanz, 3 Scanner, 4 Effekt-Fuellung, 5 Kick-Puls, 6 Zerfall
    int bootSource = 0, bootStyle = 2;
    bool bootBackdrop = true;          // animierter Effekt hinter dem Logo
    juce::String bootText;
    juce::File backgroundImage;
    // Eigenes FL-Startbild (ersetzt das FL-Studio-Logo beim Start). Steht im Theme als "SplashAnim=<Frames>-<Datei>":
    // ein waagerechter Streifen aus gleich breiten Einzelbildern (so machen es die Themes von Image-Line).
    bool flSplashOn = false;
    juce::File flSplashImage;
    bool bootCutout = true;            // Hintergrund des eigenen Bilds automatisch entfernen (wie beim Fenster-Anhaenger)
    juce::String backgroundMediaFile, backgroundLink;

    bool hasMovingBackground() const { return backgroundMediaSource().isNotEmpty(); }

    juce::String backgroundMediaSource() const
    {
        if (backgroundSource == 5 && juce::File (backgroundMediaFile).existsAsFile()) return backgroundMediaFile;
        if (backgroundSource == 6 && backgroundLink.trim().isNotEmpty()) return backgroundLink.trim();
        if (auto e = effect(); e != HoloFx::Effect::none) return HoloFx::sourceFor (e, fxSpeed, effectColours());
        return {};
    }

    HoloFx::Effect effect() const
    {
        return backgroundSource >= firstEffectSource ? HoloFx::byIndex (backgroundSource - firstEffectSource + 1) : HoloFx::Effect::none;
    }

    static int sourceForEffect (HoloFx::Effect e) { return firstEffectSource + (int) e - 1; }

    // Eigene Effekt-Farben (aus dem Theme) oder leer = Farben des Effekts
    juce::Array<juce::Colour> effectColours() const
    {
        if (! fxThemeColours) return {};
        return { selected, highlight, stepOdd, meters[4] };
    }
    std::vector<HoloFx::Rgb> effectPalette() const
    {
        auto e = effect();
        if (e == HoloFx::Effect::none) return HoloFx::palette (HoloFx::Effect::multichrome);
        return HoloFx::paletteFor (HoloFx::sourceFor (e, fxSpeed, effectColours()));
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
        for (auto* n : { "Quecksilber", "Laser Bunker", "Tunnel 666", "Plasma Rave", "Ölfilm Asphalt", "Nordlicht Tekk",
                         "Neon Raster 1999", "Lava Bude", "Bass Welle", "Rotlicht Bunker", "Giftmüll Plasma", "Eis-Tunnel",
                         "Goldchrom", "Mitternachts-Holo", "Blackout Club", "Säure Raster",
                         "◆ Liquid Prism", "◆ Holographic Ocean", "◆ Liquid Aurora", "◆ Oil Slick", "◆ Prism Chrome", "◆ Cyber Iridescent" })
            names.add (juce::String::fromUTF8 (n));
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
        auto notes = [&] (std::array<juce::uint32, 16> n) { for (int i = 0; i < 16; ++i) t.noteColours[i] = c (n[(size_t) i]); t.useNoteColours = true; };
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
            // ---------------- Theme-Pack: eigene animierte Themes (nur im FL Tool)
            case 9:  t.name = "OT Quecksilber"; t.hue = -20; t.saturation = -110; t.lightness = -90; t.contrast = 35; t.text = 20;
                     fill (0xcfd8ea, 0x7f9cc9, 0xf4f7ff, { 0x2a3340, 0x4b5a70, 0x7f9cc9, 0xb7c7e6, 0xe6eefc, 0xffffff },
                           { 0x4b5a70, 0x7f9cc9, 0xb7c7e6, 0xe6eefc, 0xffffff, 0xcfd8ea }, 0x0a0c10);
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::chrome); t.bootStyle = 2; break;
            case 10: t.name = "OT Laser Bunker"; t.hue = 30; t.saturation = -50; t.lightness = -110; t.contrast = 40; t.text = 15;
                     fill (0x18ff6a, 0xff1a4a, 0xeafff0, { 0x063a18, 0x0e7a32, 0x18ff6a, 0xb6ff00, 0xff8a1a, 0xff1a4a },
                           { 0x0e7a32, 0x18ff6a, 0x9dff70, 0xff1a4a, 0xffffff, 0xb6ff00 }, 0x040805);
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::laser); t.bootStyle = 3; break;
            case 11: t.name = "OT Tunnel 666"; t.hue = 0; t.saturation = -30; t.lightness = -110; t.contrast = 45; t.text = 10;
                     fill (0xff0a2a, 0xff6a00, 0xffeaea, { 0x3a0008, 0x800014, 0xd0001e, 0xff0a2a, 0xff6a00, 0xffd0a0 },
                           { 0x600010, 0xd0001e, 0xff0a2a, 0xff6a00, 0xffd0a0, 0xffffff }, 0x0a0204);
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::tunnel); t.bootStyle = 5; break;
            case 12: t.name = "OT Plasma Rave"; t.hue = 70; t.saturation = -10; t.lightness = -95; t.contrast = 25; t.text = 10;
                     fill (0xff1aa8, 0x00d8ff, 0xfff0fb, { 0x3a0048, 0x7a00b0, 0xff1aa8, 0x00d8ff, 0x7aff6a, 0xfff36a },
                           { 0x7a00b0, 0xff1aa8, 0x00d8ff, 0x7aff6a, 0xfff36a, 0xffffff }, 0x0a040e);
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::plasma); t.bootStyle = 4; break;
            case 13: t.name = juce::String::fromUTF8 ("OT Ölfilm"); t.hue = 10; t.saturation = -70; t.lightness = -105; t.contrast = 30; t.text = 15;
                     fill (0xb04cff, 0x00d8c0, 0xf2eeff, { 0x2a0a4a, 0x4a20a0, 0xb04cff, 0x00d8c0, 0xffc400, 0xff2a8a },
                           { 0x4a20a0, 0xb04cff, 0x00d8c0, 0xffc400, 0xff2a8a, 0xffffff }, 0x060608);
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::oil); t.bootStyle = 6; break;
            case 14: t.name = "OT Nordlicht"; t.hue = -40; t.saturation = -40; t.lightness = -100; t.contrast = 25; t.text = 10;
                     fill (0x1aff8a, 0x1a9cff, 0xeafff6, { 0x053a2a, 0x0a7050, 0x1aff8a, 0x1a9cff, 0x9a4cff, 0xff4c9a },
                           { 0x0a7050, 0x1aff8a, 0x1a9cff, 0x9a4cff, 0xff4c9a, 0xffffff }, 0x03060c);
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::aurora); t.fxSpeed = 0.7f; t.bootStyle = 0; break;
            case 15: t.name = "OT Neon Raster"; t.hue = 50; t.saturation = -20; t.lightness = -100; t.contrast = 30; t.text = 10;
                     fill (0xff1a9c, 0x1ae6ff, 0xfff0fa, { 0x40002a, 0x900060, 0xff1a9c, 0x9a3cff, 0x1ae6ff, 0xffffff },
                           { 0x900060, 0xff1a9c, 0x9a3cff, 0x1ae6ff, 0xffa01a, 0xffffff }, 0x08040c);
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::grid); t.bootStyle = 1; break;
            case 16: t.name = "OT Lava Bude"; t.hue = -5; t.saturation = -40; t.lightness = -105; t.contrast = 35; t.text = 10;
                     fill (0xff5a00, 0xffc21a, 0xfff2e6, { 0x3a0800, 0x901800, 0xff3a00, 0xff7a00, 0xffc21a, 0xfff0a0 },
                           { 0x901800, 0xff3a00, 0xff7a00, 0xffc21a, 0xfff0a0, 0xffffff }, 0x0c0402);
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::lava); t.fxSpeed = 0.8f; t.bootStyle = 4; break;
            case 17: t.name = "OT Bass Welle"; t.hue = -50; t.saturation = -40; t.lightness = -110; t.contrast = 40; t.text = 15;
                     fill (0x00ffd0, 0xff1a9c, 0xeafffb, { 0x004a3c, 0x00907a, 0x00ffd0, 0x9a4cff, 0xff1a9c, 0xffe63a },
                           { 0x00907a, 0x00ffd0, 0x9a4cff, 0xff1a9c, 0xffe63a, 0xffffff }, 0x020606);
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::bass); t.bootStyle = 5; break;
            case 18: t.name = "OT Rotlicht Bunker"; t.hue = 0; t.saturation = -60; t.lightness = -115; t.contrast = 50; t.text = 10;
                     fill (0xff0018, 0x8a0010, 0xffe6e6, { 0x200004, 0x500008, 0x900010, 0xd00018, 0xff0018, 0xff8080 },
                           { 0x500008, 0x900010, 0xff0018, 0xff5050, 0xffb0b0, 0xffffff }, 0x060102);
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::laser); t.fxThemeColours = true; t.fxSpeed = 1.4f; t.bootStyle = 1; break;
            case 19: t.name = juce::String::fromUTF8 ("OT Giftmüll"); t.hue = 45; t.saturation = -50; t.lightness = -105; t.contrast = 30; t.text = 5;
                     fill (0x7aff00, 0xd8ff3a, 0xf2ffe0, { 0x143a00, 0x2a7000, 0x4cc000, 0x7aff00, 0xd8ff3a, 0xffffa0 },
                           { 0x2a7000, 0x4cc000, 0x7aff00, 0xd8ff3a, 0x1affc0, 0xffffff }, 0x040802);
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::plasma); t.fxThemeColours = true; t.bootStyle = 6; break;
            case 20: t.name = "OT Eis-Tunnel"; t.hue = -60; t.saturation = -40; t.lightness = -105; t.contrast = 35; t.text = 15;
                     fill (0x3ad8ff, 0xd0f6ff, 0xf0fbff, { 0x042a3a, 0x0a5a80, 0x1aa0e0, 0x3ad8ff, 0xd0f6ff, 0xffffff },
                           { 0x0a5a80, 0x1aa0e0, 0x3ad8ff, 0xd0f6ff, 0xffffff, 0x9ae8ff }, 0x02060a);
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::tunnel); t.fxThemeColours = true; t.fxSpeed = 0.8f; t.bootStyle = 3; break;
            case 21: t.name = "OT Goldchrom"; t.hue = 15; t.saturation = -80; t.lightness = -100; t.contrast = 35; t.text = 15;
                     fill (0xffc63a, 0xfff0b0, 0xfffaea, { 0x3a2800, 0x7a5400, 0xc08a00, 0xffc63a, 0xfff0b0, 0xffffff },
                           { 0x7a5400, 0xc08a00, 0xffc63a, 0xfff0b0, 0xffffff, 0xffe080 }, 0x0a0804);
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::chrome); t.fxThemeColours = true; t.bootStyle = 2; break;
            case 22: t.name = "OT Mitternachts-Holo"; t.hue = -30; t.saturation = -70; t.lightness = -115; t.contrast = 30; t.text = 15;
                     fill (0xc9b6ff, 0x9fefff, 0xf6f2ff, { 0x2a1a5a, 0x4a3aa0, 0xc9b6ff, 0x9fefff, 0xff9bd8, 0xffffff },
                           { 0x4a3aa0, 0xc9b6ff, 0x9fefff, 0x9dffd6, 0xff9bd8, 0xffffff }, 0x05040a);
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::holo); t.fxSpeed = 0.5f; t.bootStyle = 4; break;
            case 23: t.name = "OT Blackout Club"; t.hue = 0; t.saturation = -128; t.lightness = -125; t.contrast = 70; t.text = 45;
                     fill (0xffffff, 0xff1a4a, 0xffffff, { 0x303030, 0x606060, 0x9a9a9a, 0xd0d0d0, 0xffffff, 0xff1a4a },
                           { 0x606060, 0x9a9a9a, 0xd0d0d0, 0xffffff, 0xff1a4a, 0xffffff }, 0x000000);
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::bass); t.fxThemeColours = true; t.bootStyle = 1; break;
            case 24: t.name = juce::String::fromUTF8 ("OT Säure Raster"); t.hue = 40; t.saturation = -30; t.lightness = -100; t.contrast = 30; t.text = 10;
                     fill (0xd8ff00, 0xff00d0, 0xfcffe0, { 0x2a3a00, 0x5a8000, 0xa0d000, 0xd8ff00, 0xff00d0, 0xffffff },
                           { 0x5a8000, 0xd8ff00, 0xff00d0, 0x00e0ff, 0xffffff, 0xa0d000 }, 0x060800);
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::grid); t.fxThemeColours = true; t.fxSpeed = 1.3f; t.bootStyle = 6; break;

            // ---------------- Holographic Liquid Theme Pack (Farben aus dem Holo Color Pack)
            case 25: t.name = "OT Liquid Prism"; t.hue = 20; t.saturation = -30; t.lightness = -112; t.contrast = 35; t.text = 15;
                     fill (0x2EF2FF, 0xFF1FB4, 0xEEF6FF, { 0x2D3CFF, 0x9B5CFF, 0xFF1FB4, 0xFFC94A, 0x2EF2FF, 0xFFFFFF },
                           { 0x2D3CFF, 0x2EF2FF, 0x9B5CFF, 0xFF6BD6, 0xFFE53D, 0xEEF6FF }, 0x07060D);
                     notes ({ 0x2EF2FF, 0x3D8BFF, 0x9B5CFF, 0xB13DFF, 0xFF1FB4, 0xFF6BD6, 0xFFC94A, 0xFFE53D, 0x00F0C8, 0x1F6BFF, 0xC8A8FF, 0xFF2E93, 0xFF7A1A, 0xF5FF5C, 0x7FFFF0, 0xEEF6FF });
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::holo); t.fxThemeColours = true; t.fxSpeed = 0.8f; t.bootStyle = 4; break;
            case 26: t.name = "OT Holographic Ocean"; t.hue = -60; t.saturation = -40; t.lightness = -110; t.contrast = 30; t.text = 15;
                     fill (0x00D9F5, 0x3D8BFF, 0xBDF4FF, { 0x0B1E6E, 0x0A4FB8, 0x1F6BFF, 0x00D9F5, 0x7FFFF0, 0xFFFFFF },
                           { 0x0A4FB8, 0x1F6BFF, 0x00D9F5, 0x00F0C8, 0xBDF4FF, 0xEEF6FF }, 0x050B1C);
                     notes ({ 0x00D9F5, 0x00F0C8, 0x7FFFF0, 0xBDF4FF, 0x1F6BFF, 0x3D8BFF, 0x0A4FB8, 0x2D3CFF, 0x45B6FF, 0x1FB8B0, 0x5CFFC8, 0x8FB4E8, 0x9EEBFF, 0x007E94, 0xA7AEBB, 0xC7CCD6 });
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::chrome); t.fxThemeColours = true; t.fxSpeed = 0.6f; t.bootStyle = 2; break;
            case 27: t.name = "OT Liquid Aurora"; t.hue = 60; t.saturation = -30; t.lightness = -110; t.contrast = 30; t.text = 15;
                     fill (0x9B5CFF, 0xFF6BD6, 0xF6F0FF, { 0x2A0B5C, 0x8A1CFF, 0x9B5CFF, 0xFF6BD6, 0x2EF2FF, 0xFFFFFF },
                           { 0x8A1CFF, 0x9B5CFF, 0xFF6BD6, 0x2EF2FF, 0xC8A8FF, 0xEEF6FF }, 0x0A0518);
                     notes ({ 0x9B5CFF, 0x8A1CFF, 0xB13DFF, 0xC8A8FF, 0xD89BFF, 0xFF6BD6, 0xFF1FB4, 0xFF8FB8, 0x2EF2FF, 0x00D9F5, 0x5CFFC8, 0x3D8BFF, 0xFFA8E8, 0x7FFFF0, 0xF2B6DA, 0xEEF6FF });
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::aurora); t.fxThemeColours = true; t.fxSpeed = 0.7f; t.bootStyle = 0; break;
            case 28: t.name = "OT Oil Slick"; t.hue = 0; t.saturation = -110; t.lightness = -125; t.contrast = 55; t.text = 25;
                     fill (0x00F0C8, 0xB13DFF, 0xE6E8EE, { 0x23252E, 0x1F6BFF, 0x00F0C8, 0xF5FF5C, 0xFF1FB4, 0xFFFFFF },
                           { 0x6B707C, 0x00F0C8, 0x1F6BFF, 0xB13DFF, 0xFF1FB4, 0xF5FF5C }, 0x0E0F16);
                     notes ({ 0x00F0C8, 0x1F6BFF, 0xB13DFF, 0xFF1FB4, 0xF5FF5C, 0xFF7A1A, 0x2EF2FF, 0x9B5CFF, 0xFF6BD6, 0xFFC94A, 0x5CFFC8, 0x3D8BFF, 0xD89BFF, 0xFF2448, 0xC6FF3D, 0xA7AEBB });
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::oil); t.fxSpeed = 0.7f; t.bootStyle = 6; break;
            case 29: t.name = "OT Prism Chrome"; t.hue = -10; t.saturation = -100; t.lightness = -95; t.contrast = 40; t.text = 20;
                     fill (0xC7CCD6, 0xFF6BD6, 0xF4F0EE, { 0x6B707C, 0xA7AEBB, 0xC7CCD6, 0x8FB4E8, 0xFF6BD6, 0xFFFFFF },
                           { 0x8A8F99, 0xA7AEBB, 0x8FB4E8, 0xF2B6DA, 0xEEF6FF, 0xFFFFFF }, 0x15161C);
                     notes ({ 0xC7CCD6, 0x8FB4E8, 0xF2B6DA, 0xFF6BD6, 0xEEF6FF, 0xA7AEBB, 0x3D8BFF, 0xD89BFF, 0xF4F0EE, 0x8A8F99, 0xBDF4FF, 0xFF8FB8, 0xC8A8FF, 0xD9B25E, 0x9EEBFF, 0xFFFFFF });
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::chrome); t.bootStyle = 2; break;
            case 30: t.name = "OT Cyber Iridescent"; t.hue = 40; t.saturation = -20; t.lightness = -112; t.contrast = 40; t.text = 10;
                     fill (0x1F6BFF, 0xFF1FB4, 0xEAF4FF, { 0x101A4A, 0x1F6BFF, 0x2EF2FF, 0x8A1CFF, 0xFF1FB4, 0xFFFFFF },
                           { 0x1F6BFF, 0x2EF2FF, 0x8A1CFF, 0xFF1FB4, 0xFF6BD6, 0xEEF6FF }, 0x060818);
                     notes ({ 0x1F6BFF, 0x2EF2FF, 0x8A1CFF, 0xFF1FB4, 0x00F0C8, 0x9B5CFF, 0xFF2E93, 0x45B6FF, 0x2D3CFF, 0xB13DFF, 0xFF6BD6, 0x00D9F5, 0x3D8BFF, 0xD89BFF, 0x7FFFF0, 0xEEF6FF });
                     t.backgroundSource = sourceForEffect (HoloFx::Effect::plasma); t.fxThemeColours = true; t.fxSpeed = 1.1f; t.bootStyle = 1; break;
        }
        if (index >= 6) t.flSplashOn = true;           // Spezial- und Pack-Themes bringen ihr animiertes FL-Bootlogo mit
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
        if (useNoteColours)
            for (int i = 0; i < 16; ++i)
                l.add ("NoteColor" + juce::String (i) + "=" + encode (noteColours[i], false));
        // BackMode wie in den Themes von Image-Line (FL Studio 2026 geprueft): 0 = Bild (BackPicFilename),
        // 2 = dynamischer Hintergrund / HTML-Dokument (BackHTMLFileName). Bewegt = HTML, sonst das Bild.
        add ("BackMode", htmlPath.isNotEmpty() ? "2" : "0");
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
            else if (k.startsWith ("NoteColor")) { int i = k.getTrailingIntValue(); if (i >= 0 && i < 16) { noteColours[i] = decode (v); useNoteColours = true; } }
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
        p.setValue ("theme.fxSpeed", fxSpeed);
        p.setValue ("theme.fxThemeColours", fxThemeColours);
        p.setValue ("theme.bootSource", bootSource);
        p.setValue ("theme.bootStyle", bootStyle);
        p.setValue ("theme.bootBackdrop", bootBackdrop);
        p.setValue ("theme.bootText", bootText);
        p.setValue ("theme.bootCutout", bootCutout);
    }

    void load (juce::PropertiesFile& p)
    {
        if (! p.containsKey ("theme.data")) return;
        name = p.getValue ("theme.name", name);
        fromFileText (p.getValue ("theme.data"));
        backgroundSource = juce::jlimit (0, lastSource, p.getIntValue ("theme.bgSource", backgroundSource));
        backgroundImage = juce::File (p.getValue ("theme.bgImage"));
        backgroundMediaFile = p.getValue ("theme.bgMedia");
        backgroundLink = p.getValue ("theme.bgLink");
        flSplashOn = p.getBoolValue ("theme.flSplashOn", false);
        flSplashImage = juce::File (p.getValue ("theme.flSplashImage"));
        fxSpeed = juce::jlimit (0.25f, 3.0f, (float) p.getDoubleValue ("theme.fxSpeed", 1.0));
        fxThemeColours = p.getBoolValue ("theme.fxThemeColours", false);
        // aeltere Versionen hatten nur "eigenes Bild"
        bootSource = juce::jlimit (0, 2, p.getIntValue ("theme.bootSource", flSplashImage.existsAsFile() ? 2 : 0));
        bootStyle = juce::jlimit (0, bootStyleCount - 1, p.getIntValue ("theme.bootStyle", bootSource == 2 ? 0 : 2));
        bootBackdrop = p.getBoolValue ("theme.bootBackdrop", bootSource != 2);
        bootText = p.getValue ("theme.bootText");
        bootCutout = p.getBoolValue ("theme.bootCutout", ! flSplashImage.existsAsFile());    // schon eingerichtete Bilder bleiben, wie sie sind
    }

    static constexpr int bootStyleCount = 7;
    static juce::StringArray bootStyleNames()
    {
        return { "Einblenden", "Glitch", "Chrome-Glanz", "Scanner", juce::String::fromUTF8 ("Effekt-Füllung"), "Kick-Puls", "Zerfall" };
    }

    // Eigenes FL-Bootlogo aktiv (beim eigenen Bild muss es die Datei geben)
    bool usesOwnFLSplash() const { return flSplashOn && (bootSource != 2 || flSplashImage.existsAsFile()); }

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

    // ---------- FL-Bootlogo-Generator
    // Eigenes Bild, auf Wunsch freigestellt. Das Ergebnis wird gemerkt (Vorschau und Schreiben brauchen es mehrmals).
    CharmImage::Cutout bootPicture() const
    {
        static juce::CriticalSection lock; static juce::String cachedFor; static CharmImage::Cutout cached;
        const juce::ScopedLock sl (lock);
        const auto key = flSplashImage.getFullPathName() + "|" + juce::String (flSplashImage.getLastModificationTime().toMilliseconds())
                       + "|" + juce::String (flSplashImage.getSize()) + (bootCutout ? "|frei" : "|ganz");
        if (key != cachedFor)
        {
            CharmImage::Cutout c;
            auto img = juce::ImageFileFormat::loadFrom (flSplashImage);
            if (bootCutout) c = CharmImage::cutout (img, 1600);
            // nichts freigestellt: das unveraenderte Bild (der Anhaenger rundet dann die Ecken, das passt hier nicht)
            if (! bootCutout || c.mode == CharmImage::Mode::Whole) { c = {}; c.image = img; c.mode = bootCutout ? CharmImage::Mode::Whole : CharmImage::Mode::Kept; }
            cached = c; cachedFor = key;
        }
        return cached;
    }
    juce::File bootStripFile() const { return themeFolder().getChildFile (fileStem() + "_Startbild.png"); }

    // Das Motiv: OSTLERTEKKER-Logo, eigener Text in Chrom-Schrift oder eigenes Bild (ARGB, durchsichtiger Rand bleibt)
    juce::Image bootArt (int maxW, int maxH) const
    {
        juce::Image src;
        if (bootSource == 2) src = bootPicture().image;
        else if (bootSource == 0) src = Theme::logo();
        if (bootSource == 1 || ! src.isValid())
        {
            auto txt = (bootSource == 1 && bootText.trim().isNotEmpty() ? bootText.trim() : name.trim()).toUpperCase();
            if (txt.isEmpty()) txt = "OSTLERTEKKER";
            juce::Font f (juce::FontOptions (160.0f, juce::Font::bold));
            int tw = juce::roundToInt (juce::GlyphArrangement::getStringWidth (f, txt)) + 60;
            src = juce::Image (juce::Image::ARGB, std::max (64, tw), 230, true);
            juce::Graphics g (src);
            juce::Path p; juce::GlyphArrangement ga;
            ga.addLineOfText (f, txt, 30.0f, 170.0f); ga.createPath (p);
            g.setColour (juce::Colours::black.withAlpha (0.85f));
            g.strokePath (p, juce::PathStrokeType (10.0f, juce::PathStrokeType::curved));
            juce::ColourGradient cg (juce::Colours::white, 0, 40, juce::Colour (0xff6a6f78), 0, 190, false);
            cg.addColour (0.48, juce::Colour (0xffe8ecf2)); cg.addColour (0.52, juce::Colour (0xff3a3e46)); cg.addColour (0.8, juce::Colour (0xffcfd5de));
            g.setGradientFill (cg); g.fillPath (p);
            g.setColour (selected.withAlpha (0.9f)); g.strokePath (p, juce::PathStrokeType (2.0f));
        }
        src = src.convertedToFormat (juce::Image::ARGB);
        double sc = std::min ({ 1.0 * maxW / src.getWidth(), 1.0 * maxH / src.getHeight(), 4.0 });
        int w = std::max (8, juce::roundToInt (src.getWidth() * sc)), h = std::max (8, juce::roundToInt (src.getHeight() * sc));
        auto scaled = src;
        while (scaled.getWidth() / 2 >= w && scaled.getHeight() / 2 >= h)
            scaled = scaled.rescaled (scaled.getWidth() / 2, scaled.getHeight() / 2, juce::Graphics::highResamplingQuality);
        return scaled.rescaled (w, h, juce::Graphics::highResamplingQuality);
    }

    static constexpr int bootW = 800, bootH = 450, bootFrames = 24;

    // Baut den animierten Bootlogo-Streifen (bootFrames Einzelbilder nebeneinander, wie die Image-Line-Themes).
    // Das letzte Bild zeigt das Logo immer sauber und voll sichtbar.
    juce::Image makeBootStrip (int& fw, int& fh) const
    {
        fw = bootW; fh = bootH;
        auto art = bootArt (bootBackdrop ? juce::roundToInt (fw * 0.74f) : fw - 20, bootBackdrop ? juce::roundToInt (fh * (bootSource == 2 && bootCutout ? 0.82f : 0.5f)) : fh - 20);
        if (! art.isValid()) return {};
        if (! bootBackdrop) { fw = art.getWidth() + 20; fh = art.getHeight() + 20; }
        auto e = effect() != HoloFx::Effect::none ? effect() : HoloFx::Effect::multichrome;
        auto pal = effect() != HoloFx::Effect::none ? effectPalette() : std::vector<HoloFx::Rgb> { { selected.getFloatRed(), selected.getFloatGreen(), selected.getFloatBlue() },
                                                                                                   { highlight.getFloatRed(), highlight.getFloatGreen(), highlight.getFloatBlue() },
                                                                                                   { 0.05f, 0.05f, 0.07f } };
        juce::Image strip (juce::Image::ARGB, fw * bootFrames, fh, true);
        juce::Graphics g (strip);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        juce::Random rnd (666);
        const int aw = art.getWidth(), ah = art.getHeight();
        for (int f = 0; f < bootFrames; ++f)
        {
            float t = (float) f / (bootFrames - 1), ease = 1.0f - std::pow (1.0f - t, 3.0f);
            juce::Rectangle<int> cell (f * fw, 0, fw, fh);
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (cell);
            if (bootBackdrop)
            {
                auto bg = HoloFx::render (e, fw, fh, false, 0.55f, &pal, t * 2.4f * fxSpeed);
                g.setOpacity (std::min (1.0f, 0.25f + 0.75f * ease));
                g.drawImageAt (bg, cell.getX(), 0);
                g.setOpacity (1.0f);
                juce::ColourGradient vig (juce::Colours::transparentBlack, (float) cell.getCentreX(), fh * 0.5f, juce::Colours::black.withAlpha (0.65f), (float) cell.getX(), 0, true);
                g.setGradientFill (vig); g.fillRect (cell);
            }
            auto centre = cell.getCentre().toFloat();
            auto place = [&] (float scale) { return juce::Rectangle<float> (aw * scale, ah * scale).withCentre (centre); };
            auto layer = art.createCopy();
            float alpha = 1.0f, scale = 1.0f;
            switch (bootStyle)
            {
                default:
                case 0: alpha = ease; scale = 0.9f + 0.1f * ease; break;
                case 1:   // Glitch: zerhackte Zeilen + RGB-Versatz, wird zum Ende ruhig
                {
                    float amt = f == bootFrames - 1 ? 0.0f : std::pow (1.0f - t, 1.5f);
                    alpha = std::min (1.0f, 0.3f + t * 2.0f);
                    if (amt > 0.01f)
                    {
                        auto r = place (1.0f);
                        for (int k = 0; k < 2; ++k)
                        {
                            g.setOpacity (0.5f * amt);
                            auto tint = layer.createCopy();
                            juce::Image::BitmapData d (tint, juce::Image::BitmapData::readWrite);
                            for (int y = 0; y < d.height; ++y) for (int x = 0; x < d.width; ++x) { auto c = d.getPixelColour (x, y); if (c.getAlpha()) d.setPixelColour (x, y, (k == 0 ? juce::Colour (0xffff0040) : juce::Colour (0xff00e5ff)).withAlpha (c.getAlpha())); }
                            g.drawImage (tint, r.translated ((k == 0 ? -1.0f : 1.0f) * 14.0f * amt, 0));
                        }
                        g.setOpacity (alpha);
                        int slices = 14;
                        for (int sl = 0; sl < slices; ++sl)
                        {
                            int y0 = ah * sl / slices, y1 = ah * (sl + 1) / slices;
                            float dx = (rnd.nextFloat() - 0.5f) * 90.0f * amt * (rnd.nextFloat() < 0.5f ? 1.0f : 0.2f);
                            g.drawImage (layer, juce::roundToInt (r.getX() + dx), juce::roundToInt (r.getY()) + y0, aw, y1 - y0, 0, y0, aw, y1 - y0);
                        }
                        g.setOpacity (1.0f);
                        continue;
                    }
                    break;
                }
                case 2:   // Chrome-Glanz: Logo da, ein heller Streifen faehrt diagonal drueber
                {
                    alpha = std::min (1.0f, t * 3.0f); scale = 0.96f + 0.04f * ease;
                    float pos = -0.3f + 1.6f * t;
                    juce::Image::BitmapData d (layer, juce::Image::BitmapData::readWrite);
                    for (int y = 0; y < d.height; ++y)
                        for (int x = 0; x < d.width; ++x)
                        {
                            auto c = d.getPixelColour (x, y); if (! c.getAlpha()) continue;
                            float u = (float) x / aw - (float) y / ah * 0.35f;
                            float band = std::exp (-std::pow ((u - pos) * 9.0f, 2.0f));
                            if (f == bootFrames - 1) band = 0;
                            d.setPixelColour (x, y, c.interpolatedWith (juce::Colours::white, band * 0.85f).withAlpha (c.getAlpha()));
                        }
                    break;
                }
                case 3:   // Scanner: von oben nach unten aufgebaut, heller Scan-Strich an der Kante
                {
                    float edge = ah * std::min (1.0f, t * 1.15f);
                    auto r = place (1.0f);
                    g.drawImage (layer, juce::roundToInt (r.getX()), juce::roundToInt (r.getY()), aw, juce::roundToInt (edge), 0, 0, aw, juce::roundToInt (edge));
                    if (edge < ah)
                    {
                        g.setColour (selected.withAlpha (0.9f)); g.fillRect (r.getX() - 30, r.getY() + edge - 1.5f, aw + 60.0f, 3.0f);
                        g.setColour (selected.withAlpha (0.25f)); g.fillRect (r.getX() - 30, r.getY() + edge - 10.0f, aw + 60.0f, 20.0f);
                    }
                    continue;
                }
                case 4:   // Effekt-Fuellung: das Logo schimmert in den Effektfarben, die durchlaufen
                {
                    alpha = ease;
                    juce::Image::BitmapData d (layer, juce::Image::BitmapData::readWrite);
                    for (int y = 0; y < d.height; ++y)
                        for (int x = 0; x < d.width; ++x)
                        {
                            auto c = d.getPixelColour (x, y); if (! c.getAlpha()) continue;
                            float u = (float) x / aw, v = (float) y / ah;
                            auto pc = HoloFx::sample (pal, 0.15f + u * 0.9f + v * 0.25f + t * 1.2f);
                            float lum = c.getPerceivedBrightness();
                            float sheen = std::pow (0.5f + 0.5f * std::sin ((u - v * 0.6f) * 9.0f - t * 12.0f), 10.0f) * 0.45f;
                            auto mixc = [&] (float ch) { return juce::jlimit (0.0f, 1.0f, ch * (0.45f + 0.75f * lum) + 0.2f * lum + sheen); };
                            d.setPixelColour (x, y, juce::Colour::fromFloatRGBA (mixc (pc.r), mixc (pc.g), mixc (pc.b), c.getFloatAlpha()));
                        }
                    break;
                }
                case 5:   // Kick-Puls: vier Kicks, das Logo springt im Takt
                {
                    float beat = t * 4.0f, ph = beat - std::floor (beat);
                    scale = f == bootFrames - 1 ? 1.0f : 1.0f + 0.12f * std::exp (-ph * 6.0f);
                    alpha = std::min (1.0f, 0.4f + t * 2.0f);
                    if (f < bootFrames - 1)
                    {
                        auto glow = place (1.25f + 0.35f * ph).expanded (30);
                        juce::ColourGradient gg (selected.withAlpha (0.45f * std::exp (-ph * 5.0f)), glow.getCentreX(), glow.getCentreY(),
                                                 selected.withAlpha (0.0f), glow.getRight(), glow.getCentreY(), true);
                        g.setGradientFill (gg);
                        g.fillEllipse (glow);
                    }
                    break;
                }
                case 6:   // Zerfall rueckwaerts: Bloecke fliegen zusammen
                {
                    float k = 1.0f - ease;
                    auto r = place (1.0f);
                    const int bs = std::max (6, aw / 40);
                    juce::Random br (42);
                    g.setOpacity (std::min (1.0f, 0.2f + t * 1.6f));
                    for (int by = 0; by < ah; by += bs)
                        for (int bx = 0; bx < aw; bx += bs)
                        {
                            float dx = (br.nextFloat() - 0.5f) * fw * 0.9f * k, dy = (br.nextFloat() - 0.5f) * fh * 0.9f * k;
                            g.drawImage (layer, juce::roundToInt (r.getX() + bx + dx), juce::roundToInt (r.getY() + by + dy), std::min (bs, aw - bx), std::min (bs, ah - by),
                                         bx, by, std::min (bs, aw - bx), std::min (bs, ah - by));
                        }
                    g.setOpacity (1.0f);
                    continue;
                }
            }
            // Schatten + Logo
            auto r = place (scale);
            g.setOpacity (alpha * 0.6f);
            {
                auto shadow = layer.createCopy();
                juce::Image::BitmapData d (shadow, juce::Image::BitmapData::readWrite);
                for (int y = 0; y < d.height; ++y) for (int x = 0; x < d.width; ++x) { auto c = d.getPixelColour (x, y); if (c.getAlpha()) d.setPixelColour (x, y, juce::Colours::black.withAlpha (c.getAlpha())); }
                g.drawImage (shadow, r.translated (4, 6));
            }
            g.setOpacity (alpha);
            g.drawImage (layer, r);
            g.setOpacity (1.0f);
        }
        // festes, dezentes Wasserzeichen im letzten Bild (wie im Hintergrund)
        if (bootBackdrop)
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion ((bootFrames - 1) * fw, 0, fw, fh);
            g.setOrigin ((bootFrames - 1) * fw, 0);
            Media::paintWatermark (g, juce::Rectangle<float> ((float) fw, (float) fh), 0.3f);
        }
        return strip;
    }

    // ---------- Installieren
    static juce::File themeFolder()
    {
        return FLMidiSetup::flUserDataFolder().getChildFile ("FL Studio/Settings/Themes");       // auch, wenn der Benutzerordner in FL verlegt wurde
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

    // ---------- Schonfassung fuer aeltere FL-Versionen
    // Nimmt aus einer Theme-Datei den bewegten HTML-Hintergrund und das eigene Startbild des FL Tools heraus.
    // Fremde Themes (andere HTML-Datei, anderes Startbild) bleiben unveraendert.
    static juce::String simplified (const juce::String& content)
    {
        auto lines = juce::StringArray::fromLines (content);
        bool ours = false;
        for (auto& l : lines)
            ours |= l.startsWith ("BackHTMLFileName=") && l.replaceCharacter ('\\', '/').trimEnd().endsWith ("_Hintergrund/index.html");
        juce::StringArray out;
        for (auto& l : lines)
        {
            if (l.startsWith ("SplashAnim=") && l.trimEnd().endsWith ("_Startbild.png")) continue;
            if (ours && l.startsWith ("BackMode=")) out.add ("BackMode=0");
            else if (ours && l.startsWith ("BackHTMLFileName=")) out.add ("BackHTMLFileName=Default.txt");
            else out.add (l);
        }
        return out.joinIntoString ("\r\n");
    }

    // Schon eingetragene Themes entschaerfen - auch "__current.flstheme" (das merkt sich FL als aktives Theme und
    // laedt es bei jedem Start wieder). Nur aufrufen, wenn FL nicht laeuft. Rueckgabe: Zahl der geaenderten Dateien.
    static int repairInstalled (const juce::File& dir)
    {
        int changed = 0;
        for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.flstheme"))
        {
            juce::MemoryBlock raw;
            if (! f.loadFileAsData (raw)) continue;
            const auto text = f.loadFileAsString();
            const auto fixed = simplified (text);
            if (juce::StringArray::fromLines (fixed) == juce::StringArray::fromLines (text)) continue;
            auto backups = dir.getChildFile ("_Sicherungen");
            backups.createDirectory();
            if (! f.copyFileTo (backups.getChildFile (f.getFileNameWithoutExtension() + "_" + juce::Time::getCurrentTime().formatted ("%Y-%m-%d_%H-%M-%S") + ".flstheme.bak"))) continue;
            juce::MemoryOutputStream o;
            const auto* b = static_cast<const juce::uint8*> (raw.getData());
            if (raw.getSize() >= 3 && b[0] == 0xef && b[1] == 0xbb && b[2] == 0xbf) o.write (b, 3);        // BOM behalten
            o << fixed;
            if (f.replaceWithData (o.getData(), o.getDataSize())) ++changed;
        }
        // Falls FL sich die Seite noch woanders gemerkt hat: Statt der Animation liegt dort jetzt ein stehendes Bild
        for (auto& d : dir.findChildFiles (juce::File::findDirectories, false, "*_Hintergrund"))
        {
            auto page = d.getChildFile ("index.html");
            if (! page.existsAsFile() || page.loadFileAsString().contains ("OTFL-STILL")) continue;
            page.replaceWithText ("<!doctype html><html><head><meta charset=\"utf-8\"><!-- OTFL-STILL --><style>html,body{margin:0;height:100%;overflow:hidden;background:#000}"
                                  "img{width:100%;height:100%}</style></head><body><img src=\"../" + d.getFileName() + ".png\" alt=\"\"></body></html>\n", false, false, "\n");
        }
        return changed;
    }

    // Schreibt Theme, Vorschaubild (thm<name>.jpg) und Hintergrund in den Theme-Ordner von FL
    juce::Result install (juce::Point<int> screenSize) const
    {
        auto dir = themeFolder();
        if (! dir.createDirectory()) return juce::Result::fail (de ("Theme-Ordner nicht beschreibbar: ") + dir.getFullPathName());
        auto stem = fileStem();
        const bool simple = FLLocator::simpleThemes();       // aeltere FL-Version: stehendes Bild, kein eigenes Startbild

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
        if (hasMovingBackground() && ! simple)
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
        if (usesOwnFLSplash() && ! simple)
        {
            int fw = 0, fh = 0;
            auto strip = makeBootStrip (fw, fh);
            if (! strip.isValid()) return juce::Result::fail (de ("Startbild konnte nicht gelesen werden: ") + flSplashImage.getFileName());
            if (! writePng (strip, splashFile)) return juce::Result::fail ("Startbild konnte nicht gespeichert werden.");
            splashAnim = juce::String (bootFrames) + "-" + splashFile.getFileName();
        }
        else splashFile.deleteFile();

        juce::MemoryOutputStream content;
        content.writeByte ((char) 0xef); content.writeByte ((char) 0xbb); content.writeByte ((char) 0xbf);   // UTF-8 BOM
        // Bild nur mit Dateinamen eintragen - so wie die Themes von Image-Line (liegt im selben Ordner).
        // Mit FL Studio 2026 fuer Mac direkt geprueft: Themes mit BackMode=2 (dynamisch/HTML) zeigen dort nur
        // einen grauen Hintergrund - egal ob HTML, Video-HTML oder FLs eigene .txt-Hintergruende, egal welcher Pfad.
        // Nur BackMode=0 mit Bild funktioniert. Auf dem Mac also immer das Bild (Standbild des Effekts),
        // unter Windows die HTML-Animation mit vollem Pfad (wie in den Themes von Image-Line).
       #if JUCE_MAC
        htmlPath = {};
       #endif
        content << toFileText (bg.getFileName(), htmlPath, splashAnim);
        auto file = dir.getChildFile (stem + ".flstheme");
        // Sicherung: ein vorhandenes Theme mit gleichem Namen wird vorher kopiert (Endung .bak - FL zeigt sie nicht an)
        juce::MemoryBlock old;
        if (file.existsAsFile() && file.loadFileAsData (old) && old != juce::MemoryBlock (content.getData(), content.getDataSize()))
        {
            auto backups = dir.getChildFile ("_Sicherungen");
            backups.createDirectory();
            file.copyFileTo (backups.getChildFile (stem + "_" + juce::Time::getCurrentTime().formatted ("%Y-%m-%d_%H-%M-%S") + ".flstheme.bak"));
        }
        if (! file.replaceWithData (content.getData(), content.getDataSize()))
            return juce::Result::fail ("Theme-Datei konnte nicht geschrieben werden.");
        return juce::Result::ok();
    }
};
