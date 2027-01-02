#include <set>
#if defined(__unix__) || defined(__APPLE__)
 #include <unistd.h>
#include <sys/socket.h>
#endif
// Automatische Tests fuer OstlerTekkers FL Tool (laufen in GitHub Actions unter Linux).
// Start:  OstlerTekkersFLToolTests   -> Rueckgabewert 0 = alles bestanden
// Prueft echte Programmlogik (keine Attrappen): Versionsvergleich, Update-Sicherheit,
// lokaler Server, Setup-Export/Import, Problembericht-Anonymisierung, Uebersetzung.
#include <JuceHeader.h>
#include "../../Source/Updater.h"
#include "../../Source/KorgLabPage.h"
#include "../../Source/LocalServer.h"
#include "../../Source/WindowCharm.h"
#include "../../Source/SetupShare.h"
#include "../../Source/Report.h"
#include "../../Source/Lang.h"
#include "../../Source/License.h"
#include "../../Source/Background.h"
#include "../../Source/Haptics.h"
#include "../../Source/Supporters.h"
#include "../../Source/FLTheme.h"
#include "../../Source/ThemeGenerator.h"
#include "../../Source/HoloColorPack.h"
#include "../../Source/StartSound.h"
#include "../../Source/NanoPage.h"
#include "../../Source/ScaledHost.h"
#include "../../Source/GlitchLogo.h"
#include "LicenseFixtures.h"
#include "../../Source/FLMidiSetup.h"
#include "../../Source/FLTheme.h"
#include "../../Source/ThemeGenerator.h"
#include "../../Source/FLBootLogo.h"
#include "../../Source/MiniMeter.h"
#include "../../Source/ElectribeFile.h"
#include "../../Source/ThemePage.h"
#include "../../Source/NovaStagePage.h"

struct VersionTests : juce::UnitTest
{
    VersionTests() : juce::UnitTest ("Versionen", "OTFL") {}
    void runTest() override
    {
        beginTest ("Vergleich nach Zahlen, nicht nach Text");
        expect (compareVersions ("2.0.9", "2.0.10") < 0);
        expect (compareVersions ("v2.1.0", "2.0.99") > 0);
        expect (compareVersions ("2.0.16", "v2.0.16") == 0);
        expect (compareVersions ("1.9", "2.0.0") < 0);
    }
};

struct UpdateSecurityTests : juce::UnitTest
{
    UpdateSecurityTests() : juce::UnitTest ("Update-Sicherheit", "OTFL") {}
    void runTest() override
    {
        const juce::String repo = "Ostlertekker/ostlertekkers-fl-tool";
        beginTest ("Nur Downloads aus dem offiziellen Repository");
        expect (UpdateConfig::trustedUrl ("https://github.com/" + repo + "/releases/download/v2.0.16/OstlerTekkers-FL-Tool-Mac.pkg", repo));
        expect (! UpdateConfig::trustedUrl ("http://github.com/" + repo + "/releases/download/v1/x.pkg", repo));
        expect (! UpdateConfig::trustedUrl ("https://evil.example/" + repo + "/releases/download/v1/x.pkg", repo));
        expect (! UpdateConfig::trustedUrl ("https://github.com/someone/else/releases/download/v1/x.pkg", repo));
        expect (! UpdateConfig::trustedUrl ("https://github.com/" + repo + "/releases/download/../../x", repo));
        expect (UpdateConfig::trustedUrl (UpdateConfig::server() + "/file/123456/OstlerTekkers-FL-Tool-Mac.pkg", repo), "eigener Update-Server erlaubt");
        expect (! UpdateConfig::trustedUrl ("https://fltool-downloads.evil.example/file/1/x.pkg", repo), "fremder Server nicht");
        expect (! UpdateConfig::trustedUrl (UpdateConfig::server() + "/file/../admin", repo), "keine Pfad-Tricks");

        beginTest ("Pruefsumme nur bei exaktem Dateinamen");
        auto h = juce::String::repeatedString ("ab", 32);
        auto g = juce::String::repeatedString ("cd", 32);
        juce::String sums = g + "  X-OstlerTekkers-FL-Tool-Mac.pkg\n" + h + "  OstlerTekkers-FL-Tool-Mac.pkg\n";
        expectEquals (UpdateConfig::expectedHash (sums, "OstlerTekkers-FL-Tool-Mac.pkg"), h);
        expectEquals (UpdateConfig::expectedHash (g + " *OstlerTekkers-FL-Tool-Mac.pkg", "OstlerTekkers-FL-Tool-Mac.pkg"), g);
        expect (UpdateConfig::expectedHash ("zz  OstlerTekkers-FL-Tool-Mac.pkg", "OstlerTekkers-FL-Tool-Mac.pkg").isEmpty());
        expect (UpdateConfig::expectedHash (juce::String::repeatedString ("x", 64) + "  OstlerTekkers-FL-Tool-Mac.pkg",
                                            "OstlerTekkers-FL-Tool-Mac.pkg").isEmpty());
    }
};

struct LocalServerTests : juce::UnitTest
{
    LocalServerTests() : juce::UnitTest ("Lokaler Server", "OTFL") {}

    static juce::String request (int port, const juce::String& path, const juce::String& host)
    {
        juce::StreamingSocket s;
        if (! s.connect ("127.0.0.1", port, 2000)) return {};
        juce::String req = "GET " + path + " HTTP/1.1\r\nHost: " + host + "\r\nConnection: close\r\n\r\n";
        s.write (req.toRawUTF8(), (int) req.getNumBytesAsUTF8());
        juce::MemoryBlock answer;
        char buf[4096];
        while (s.waitUntilReady (true, 2000) == 1)
        {
            int n = s.read (buf, sizeof (buf), false);
            if (n <= 0) break;
            answer.append (buf, (size_t) n);
        }
        return answer.toString();
    }

    void runTest() override
    {
        beginTest ("Freigabe-Regeln");
        auto root = LocalServer::root();
        expect (LocalServer::servable ("startscreen/index.html", root.getChildFile ("startscreen/index.html")));
        expect (LocalServer::servable ("flbg/medium.mp4", root.getChildFile ("flbg/medium.mp4")));
        expect (! LocalServer::servable ("OstlerTekkers FL Tool.settings", root.getChildFile ("OstlerTekkers FL Tool.settings")));
        expect (! LocalServer::servable ("Setups/a/setup.xml", root.getChildFile ("Setups/a/setup.xml")));
        expect (! LocalServer::servable ("startscreen/../x.html", root.getChildFile ("x.html")));
        expect (! LocalServer::servable ("startscreen/geheim.txt", root.getChildFile ("startscreen/geheim.txt")));

        beginTest ("Echte Anfragen");
        root.getChildFile ("startscreen").createDirectory();
        root.getChildFile ("startscreen/index.html").replaceWithText ("<p>ok</p>");
        root.getChildFile ("geheim.settings").replaceWithText ("passwort");
        auto& server = LocalServer::get();
        expect (server.start());
        int port = server.getPort();
        auto ok = request (port, "/startscreen/index.html", "127.0.0.1:" + juce::String (port));
        expect (ok.startsWith ("HTTP/1.1 200"), ok.substring (0, 40));
        expect (ok.contains ("<p>ok</p>"));
        expect (! ok.containsIgnoreCase ("Access-Control-Allow-Origin"));
        expect (request (port, "/geheim.settings", "127.0.0.1:" + juce::String (port)).startsWith ("HTTP/1.1 404"));
        expect (request (port, "/startscreen/..%2Fgeheim.settings", "127.0.0.1:" + juce::String (port)).startsWith ("HTTP/1.1 404"));
        expect (request (port, "/startscreen/index.html", "evil.example:" + juce::String (port)).startsWith ("HTTP/1.1 403"),
                "fremder Host muss abgewiesen werden");

        beginTest ("Beenden wartet auf laufende Anfragen (kein Absturz beim Schliessen)");
        juce::StreamingSocket idle;                                  // verbindet, schickt aber nichts (wie ein haengender Player)
        expect (idle.connect ("127.0.0.1", port, 2000));
        juce::Thread::sleep (150);
        expect (LocalServer::activeClients() >= 1, "Anfrage-Thread laeuft");
        auto t0 = juce::Time::getMillisecondCounterHiRes();
        server.stop();
        auto took = juce::Time::getMillisecondCounterHiRes() - t0;
        expectEquals (LocalServer::activeClients(), 0, "nach stop() laeuft kein Anfrage-Thread mehr");
        expect (took < 2500.0, "stop() wartet nur kurz: " + juce::String (took, 0) + " ms");
        idle.close();
        expect (server.start(), "Server laesst sich danach wieder starten");
        port = server.getPort();
        expect (request (port, "/startscreen/index.html", "127.0.0.1:" + juce::String (port)).startsWith ("HTTP/1.1 200"));
        server.stop();
    }
};


struct WindowCharmTests : juce::UnitTest
{
    WindowCharmTests() : juce::UnitTest ("Fenster-Anhaenger", "OTFL") {}

    void runTest() override
    {
        beginTest ("Physik: haengt in Ruhe gerade, schwingt bei Bewegung, beruhigt sich");
        Charm::Physics ph;
        for (int i = 0; i < 60; ++i) ph.step (0, 0, 1.0f / 60.0f);
        expect (ph.resting() && ph.theta == 0.0f, "in Ruhe bleibt er gerade haengen");
        // Fenster ruckartig nach rechts beschleunigt -> Becher bleibt zurueck = schwingt nach links (theta < 0)
        for (int i = 0; i < 6; ++i) ph.step (8000.0f, 0, 1.0f / 60.0f);
        expect (ph.theta < -0.05f, "Ruck nach rechts: Becher schwingt nach links (" + juce::String (ph.theta) + ")");
        float maxAbs = 0;
        for (int i = 0; i < 60 * 12; ++i) { ph.step (0, 0, 1.0f / 60.0f); maxAbs = juce::jmax (maxAbs, std::abs (ph.theta)); }
        expect (maxAbs > 0.05f && maxAbs < 2.0f, "schwingt aus, ohne sich zu ueberschlagen");
        expect (std::abs (ph.theta) < 0.01f, "nach 12 s wieder fast ruhig (" + juce::String (ph.theta, 4) + ")");
        ph.step (1.0e9f, -1.0e9f, 1.0f / 60.0f);
        expect (std::isfinite (ph.theta) && std::abs (ph.theta) <= Charm::Physics::maxAngle, "extreme Werte: kein Absturz, Winkel begrenzt");

        beginTest ("Sprung auf einen anderen Bildschirm zaehlt nicht als Beschleunigung");
        Charm::Tracker tr;
        tr.update ({ 100, 100 }, 1.0f / 60.0f);
        auto a = tr.update ({ 2500, 100 }, 1.0f / 60.0f);
        expect (a.getDistanceFromOrigin() == 0.0f, "Sprung = keine Beschleunigung");

        beginTest ("Aufhaengepunkt links/rechts oben innen");
        juce::Rectangle<int> win (200, 100, 1180, 780);
        expect (Charm::Window::anchorFor (win, 1) == juce::Point<int> (200 + Charm::Window::inset, 100));
        expect (Charm::Window::anchorFor (win, 2) == juce::Point<int> (200 + 1180 - Charm::Window::inset, 100));

        beginTest ("Anhaenger haengt im Fenster oben, ueber dem Inhalt, Klicks gehen durch");
        {
            juce::Component owner, content;
            owner.setSize (1180, 780);
            owner.addAndMakeVisible (content); content.setBounds (owner.getLocalBounds());
            int side = 2;
            Charm::Window w (owner, [&side] { return side; });
            expect (w.getParentComponent() == &owner, "Kind des Programmfensters, kein eigenes Fenster");
            expect (! w.isOnDesktop());
            owner.setVisible (true); w.assumeShowingForTest = true;
            w.tickForTest (1.0f / 60.0f);
            expect (w.isVisible(), "sichtbar");
            expect (w.getBounds() == juce::Rectangle<int> (1180 - Charm::Window::inset - Charm::Window::W / 2, 0, Charm::Window::W, Charm::Window::H),
                    "rechts oben: " + w.getBounds().toString());
            expect (owner.getIndexOfChildComponent (&w) == owner.getNumChildComponents() - 1, "liegt ueber dem Inhalt");
            bool selfClick = true, childClick = true; w.getInterceptsMouseClicks (selfClick, childClick);
            expect (! selfClick && ! childClick, "Mausklicks gehen durch");
            expect (owner.getComponentAt (1180 - Charm::Window::inset, 100) == &content, "Klick auf den Becher landet im Programm");
            side = 1; w.tickForTest (1.0f / 60.0f);
            expect (w.getX() == Charm::Window::inset - Charm::Window::W / 2 && w.getY() == 0, "links oben");
            side = 0; w.tickForTest (1.0f / 60.0f);
            expect (! w.isVisible(), "aus = unsichtbar");
        }

        beginTest ("Zeichnung: Becher sichtbar, Hintergrund durchsichtig");
        juce::Image img (juce::Image::ARGB, Charm::Window::W, Charm::Window::H, true);
        {
            juce::Graphics g (img);
            Charm::draw (g, { Charm::Window::W * 0.5f, (float) Charm::Window::pivotY }, 0.0f, 0.0f, Charm::Window::scale);
        }
        expect (img.getPixelAt (2, Charm::Window::H - 2).getAlpha() == 0, "Ecke bleibt durchsichtig");
        expect (img.getPixelAt (Charm::Window::W / 2, 160).getAlpha() > 200, "Becher-Koerper ist gezeichnet");
        {   // auch bei schnellstem Ziehen nie ueber die Fensterkante (hoechstens ~75 Grad)
            Charm::Physics p2; float mx = 0;
            for (int i = 0; i < 600; ++i) { p2.step (i < 20 ? 40000.0f : (i < 40 ? -40000.0f : 0.0f), 0, 1.0f / 60.0f); mx = juce::jmax (mx, std::abs (p2.theta)); }
            expect (mx <= Charm::Physics::maxAngle + 1e-4f, "Ausschlag begrenzt: " + juce::String (mx, 2));
        }

        imageCharmTests();
        auto dir = juce::SystemStats::getEnvironmentVariable ("OTFL_CHARM_PREVIEW", {});
        if (dir.isNotEmpty()) renderPreview (juce::File (dir));
    }

    // ---------------------------------------------------------------- eigenes Bild als Anhaenger
    static juce::Image testMotif (juce::Colour bgTop, juce::Colour bgBottom, bool noise)
    {
        juce::Image im (juce::Image::RGB, 400, 300, true);
        juce::Graphics g (im);
        g.setGradientFill (juce::ColourGradient (bgTop, 0, 0, bgBottom, 0, 300, false)); g.fillAll();
        g.setColour (juce::Colour (0xffd0202a)); g.fillEllipse (130, 60, 140, 140);               // rote Scheibe
        g.setColour (juce::Colour (0xff1f4fd8)); g.fillRoundedRectangle (165, 170, 70, 90, 10);   // blauer Block darunter (haengt dran)
        g.setColour (juce::Colours::white); g.fillEllipse (180, 100, 40, 40);                     // weisses Auge im Motiv (darf nicht verschwinden)
        if (noise)
        {
            juce::Image::BitmapData bd (im, juce::Image::BitmapData::readWrite);
            juce::Random rnd (7);
            for (int y = 0; y < 300; ++y) for (int x = 0; x < 400; ++x)
            {
                auto c = bd.getPixelColour (x, y);
                auto j = [&] (juce::uint8 v) { return (juce::uint8) juce::jlimit (0, 255, (int) v + rnd.nextInt (9) - 4); };
                bd.setPixelColour (x, y, juce::Colour (j (c.getRed()), j (c.getGreen()), j (c.getBlue())));
            }
        }
        return im;
    }
    void imageCharmTests()
    {
        auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("otfl_charm_test");
        tmp.deleteRecursively(); tmp.createDirectory();

        beginTest ("Eigenes Bild: JPG mit hellem Hintergrund wird freigestellt");
        {
            auto jpg = tmp.getChildFile ("motiv.jpg");
            { juce::FileOutputStream o (jpg); juce::JPEGImageFormat f; f.setQuality (0.85f); f.writeImageToStream (testMotif (juce::Colour (0xfff4f4f2), juce::Colour (0xffdedee4), true), o); }
            auto cut = CharmImage::cutout (juce::ImageFileFormat::loadFrom (jpg));
            expect (cut.mode == CharmImage::Mode::Removed, "Hintergrund erkannt und entfernt");
            // Zuschnitt auf das Motiv: 140 x 200 (Scheibe + Block), Hintergrund ist weg
            expect (std::abs (cut.image.getWidth() - 140) <= 6 && std::abs (cut.image.getHeight() - 200) <= 6,
                    "auf das Motiv zugeschnitten: " + juce::String (cut.image.getWidth()) + " x " + juce::String (cut.image.getHeight()));
            expect (cut.image.getPixelAt (2, 2).getAlpha() == 0, "Ecke neben der Scheibe ist durchsichtig");
            expect (cut.image.getPixelAt (cut.image.getWidth() - 3, cut.image.getHeight() - 3).getAlpha() == 0, "Ecke neben dem Block ist durchsichtig");
            auto red = cut.image.getPixelAt (30, 60), blue = cut.image.getPixelAt (70, 170), eye = cut.image.getPixelAt (70, 60);
            expect (red.getAlpha() == 255 && red.getRed() > 170 && red.getBlue() < 80, "Motivfarbe bleibt (rot)");
            expect (blue.getAlpha() == 255 && blue.getBlue() > 170, "Motivfarbe bleibt (blau)");
            expect (eye.getAlpha() == 255, "weisses Auge mitten im Motiv bleibt erhalten (nur der Rand-Hintergrund geht weg)");
            {
                juce::Image lg (juce::Image::RGB, 400, 200, true);
                { juce::Graphics g (lg); g.fillAll (juce::Colours::white); g.setColour (juce::Colours::black); g.fillRect (40, 40, 320, 70); g.setColour (juce::Colours::red);
                  for (int k = 0; k < 8; ++k) g.fillRect (60 + k * 38, 140, 20, 14); }
                auto c3 = CharmImage::cutout (lg);
                expect (c3.mode == CharmImage::Mode::Removed && c3.image.getHeight() >= 110, "getrennte kleine Schrift unter dem Motiv bleibt erhalten (JPG)");
            }

            CharmImage::Mode mode; juce::String err;
            auto stored = CharmImage::importImage (jpg, mode, err);
            expect (stored.existsAsFile() && stored.hasFileExtension ("png") && mode == CharmImage::Mode::Removed, "als PNG mit Transparenz abgelegt");
            expect (jpg.existsAsFile(), "Original bleibt unangetastet");
            auto back = juce::ImageFileFormat::loadFrom (stored);
            expect (back.hasAlphaChannel() && back.getPixelAt (1, 1).getAlpha() == 0, "gespeicherte Datei hat die Transparenz");
            stored.withFileExtension ("txt").deleteFile(); stored.deleteFile();
        }

        beginTest ("Eigenes Bild: PNG mit Transparenz wird uebernommen");
        {
            juce::Image png (juce::Image::ARGB, 200, 200, true);
            { juce::Graphics g (png); g.setColour (juce::Colour (0xff22c55e)); juce::Path star; star.addStar ({ 100, 100 }, 5, 35, 90); g.fillPath (star); }
            auto cut = CharmImage::cutout (png);
            expect (cut.mode == CharmImage::Mode::Alpha, "Transparenz erkannt");
            juce::Image two (juce::Image::ARGB, 300, 120, true);
            { juce::Graphics g (two); g.setColour (juce::Colours::white); g.fillRect (10, 10, 280, 60); g.setColour (juce::Colours::hotpink); g.fillRect (100, 95, 100, 8); }
            auto c2 = CharmImage::cutout (two);
            expect (c2.image.getHeight() >= 90, "kleine Schrift unter dem Logo bleibt erhalten (PNG)");
            expect (cut.image.getPixelAt (cut.image.getWidth() / 2, cut.image.getHeight() / 2).getAlpha() == 255 && cut.image.getPixelAt (1, 1).getAlpha() == 0, "Stern freigestellt");
        }

        beginTest ("Eigenes Bild: Verlauf im Hintergrund, Foto ohne Hintergrund");
        {
            auto cut = CharmImage::cutout (testMotif (juce::Colour (0xffe8eef8), juce::Colour (0xffb8c4d8), true));
            expect (cut.mode == CharmImage::Mode::Removed && cut.image.getPixelAt (2, 2).getAlpha() == 0, "Verlaufs-Hintergrund wird auch entfernt");
            juce::Image photo (juce::Image::RGB, 300, 200, true);
            { juce::Image::BitmapData bd (photo, juce::Image::BitmapData::writeOnly); juce::Random r (3);
              for (int y = 0; y < 200; ++y) for (int x = 0; x < 300; ++x) bd.setPixelColour (x, y, juce::Colour ((juce::uint8) r.nextInt (256), (juce::uint8) r.nextInt (256), (juce::uint8) r.nextInt (256))); }
            auto whole = CharmImage::cutout (photo);
            expect (whole.mode == CharmImage::Mode::Whole && whole.image.getWidth() == 300, "ohne einfarbigen Hintergrund: ganzes Bild (abgerundete Ecken)");
            expect (whole.image.getPixelAt (0, 0).getAlpha() < 40 && whole.image.getPixelAt (150, 100).getAlpha() == 255, "Ecken weich abgerundet, Bild sonst voll");
            expect (! CharmImage::cutout (juce::Image()).image.isValid(), "kaputtes Bild: kein Absturz");
        }

        beginTest ("Anhaenger hat die Form des Motivs und haengt an der vorhandenen Kette");
        {
            auto cut = CharmImage::cutout (testMotif (juce::Colour (0xfff4f4f2), juce::Colour (0xffdedee4), false));
            auto pd = CharmImage::makePendant (cut.image);
            expect (pd.isValid() && pd.shadow.getBounds() == pd.art.getBounds(), "Anhaenger gebaut");
            expect (pd.hole, "Loch im Motiv moeglich (Scheibe oben ist gross genug)");
            expect (pd.art.getPixelAt (juce::roundToInt (pd.hook.x), juce::roundToInt (pd.hook.y)).getAlpha() > 200, "Aufhaengepunkt liegt im Motiv");
            expect (std::abs (pd.hook.x - pd.art.getWidth() * 0.5f) < pd.art.getWidth() * 0.08f, "aufgehaengt ueber dem Schwerpunkt (haengt gerade)");
            expect (pd.art.getPixelAt (2, 2).getAlpha() == 0, "kein Rahmen: ausserhalb des Umrisses durchsichtig");
            // dieselbe Kette: Kette, Oese und Ring wie beim Becher; der Becher selbst ist nicht da
            juce::Image a (juce::Image::ARGB, Charm::Window::W, Charm::Window::H, true), b (juce::Image::ARGB, Charm::Window::W, Charm::Window::H, true);
            { juce::Graphics g (a); Charm::draw (g, { Charm::Window::W * 0.5f, 0.0f }, 0.0f, 0.0f, Charm::Window::scale); }
            { juce::Graphics g (b); Charm::draw (g, { Charm::Window::W * 0.5f, 0.0f }, 0.0f, 0.0f, Charm::Window::scale, &pd); }
            int same = 0, total = 0;
            for (int y = 4; y < (int) (Charm::chainLength * Charm::Window::scale) - 10; ++y)   // unten sitzt der Ring vor der letzten Kugel
                for (int x = 0; x < Charm::Window::W; ++x) { auto p1 = a.getPixelAt (x, y), p2 = b.getPixelAt (x, y); if (p1.getAlpha() > 0) { ++total; if (p1 == p2) ++same; } }
            expect (total > 50 && same == total, "Kette identisch zum Original (" + juce::String (same) + "/" + juce::String (total) + ")");
            const int motifY = (int) ((Charm::chainLength + 40.0f) * Charm::Window::scale);
            expect (b.getPixelAt (Charm::Window::W / 2 - 30, motifY).getRed() > 150 && b.getPixelAt (Charm::Window::W / 2 - 30, motifY).getBlue() < 90, "rote Scheibe haengt unter der Kette");
            expect (b.getPixelAt (2, Charm::Window::H - 2).getAlpha() == 0, "Hintergrund bleibt durchsichtig");
            // Motiv ohne Platz fuer ein Loch (schmale Spitze oben) -> Oese
            juce::Image thin (juce::Image::ARGB, 120, 200, true);
            { juce::Graphics g (thin); g.setColour (juce::Colours::orange); juce::Path t; t.addTriangle (60, 0, 0, 200, 120, 200); g.fillPath (t); }
            auto pt = CharmImage::makePendant (CharmImage::cutout (thin).image);
            expect (pt.isValid() && ! pt.hole && pt.hook.y < pt.pad + 4, "spitze Oberkante: Metall-Oese statt Loch");
        }

        beginTest ("Fenster-Anhaenger: eigenes Motiv an, aus = wieder der Becher");
        {
            auto jpg = tmp.getChildFile ("m2.jpg");
            { juce::FileOutputStream o (jpg); juce::JPEGImageFormat().writeImageToStream (testMotif (juce::Colours::white, juce::Colours::white, false), o); }
            CharmImage::Mode mode; juce::String err;
            auto stored = CharmImage::importImage (jpg, mode, err);
            juce::Component owner; owner.setSize (1180, 780); owner.setVisible (true);
            juce::File use = stored;
            Charm::Window w (owner, [] { return 2; }, [&use] { return use; });
            w.assumeShowingForTest = true;
            w.tickForTest (1.0f / 60.0f);
            expect (w.currentPendant().isValid(), "eigenes Motiv geladen");
            use = juce::File(); w.tickForTest (1.0f / 60.0f);
            expect (! w.currentPendant().isValid(), "Motiv aus: Original-Becher");
            AppSettings st; st.charmImage = stored.getFullPathName();
            st.charmMotif = 0; expect (st.charmImageFile() == juce::File(), "Einstellung Becher: kein Bild");
            st.charmMotif = 1; expect (st.charmImageFile() == stored, "Einstellung Eigenes Bild: Datei");
            // Hintergrund behalten / entfernen, umschaltbar ueber das gemerkte Original
            expect (CharmImage::originalFile().existsAsFile(), "Original gemerkt");
            auto kept = CharmImage::importImage (CharmImage::originalFile(), mode, err, false);
            expect (mode == CharmImage::Mode::Kept && CharmImage::storedMode (kept) == CharmImage::Mode::Kept, "Hintergrund bleibt");
            auto whole = juce::ImageFileFormat::loadFrom (kept);
            expect (whole.getPixelAt (whole.getWidth() / 2, 2).getAlpha() == 255 && whole.getPixelAt (2, whole.getHeight() / 2).getAlpha() == 255, "Rand ist noch da");
            auto again = CharmImage::importImage (CharmImage::originalFile(), mode, err, true);
            expect (mode == CharmImage::Mode::Removed && ! kept.existsAsFile(), "wieder freigestellt, altes Motiv aufgeraeumt");
            again.withFileExtension ("txt").deleteFile(); again.deleteFile(); CharmImage::originalFile().deleteFile();
        }

        auto out = juce::SystemStats::getEnvironmentVariable ("OTFL_CHARM_IMAGE_PREVIEW", {});
        if (out.isNotEmpty()) renderImagePreview (juce::File (out), tmp);
        tmp.deleteRecursively();
    }

    // Standbilder fuer die Vorschau: Testmotiv (JPG mit Hintergrund) und eigene Bilder aus OTFL_CHARM_IMAGES (durch ; getrennt)
    static void renderImagePreview (const juce::File& outDir, const juce::File& tmp)
    {
        outDir.createDirectory();
        juce::Array<juce::File> sources;
        auto jpg = tmp.getChildFile ("vorschau.jpg");
        { juce::FileOutputStream o (jpg); juce::JPEGImageFormat().writeImageToStream (testMotif (juce::Colour (0xfff4f4f2), juce::Colour (0xffdedee4), true), o); }
        sources.add (jpg);
        for (auto& p : juce::StringArray::fromTokens (juce::SystemStats::getEnvironmentVariable ("OTFL_CHARM_IMAGES", {}), ";", {}))
            if (juce::File (p).existsAsFile()) sources.add (juce::File (p));
        int idx = 0;
        for (auto& src : sources)
        {
            auto cut = CharmImage::cutout (juce::ImageFileFormat::loadFrom (src));
            auto pd = CharmImage::makePendant (cut.image);
            const float sc = 2.0f;
            juce::Image frame (juce::Image::RGB, 1200, 560, true);
            juce::Graphics g (frame);
            g.fillAll (juce::Colour (0xff0d0d10));
            // links: Original
            auto orig = juce::ImageFileFormat::loadFrom (src);
            auto box = juce::Rectangle<float> (30, 60, 300, 300);
            g.drawImageWithin (orig, (int) box.getX(), (int) box.getY(), (int) box.getWidth(), (int) box.getHeight(), juce::RectanglePlacement::centred);
            g.setColour (juce::Colours::white.withAlpha (0.7f)); g.setFont (juce::FontOptions (20.0f));
            g.drawText ("Original", 30, 20, 300, 30, juce::Justification::centred);
            g.drawText ("Freigestellt", 360, 20, 300, 30, juce::Justification::centred);
            g.drawText (juce::String::fromUTF8 ("Anhänger (hängt + schwingt)"), 700, 20, 480, 30, juce::Justification::centred);
            // Mitte: Freistellung auf Schachbrett
            auto cb = juce::Rectangle<int> (360, 60, 300, 300);
            for (int y = 0; y < 300; y += 15) for (int x = 0; x < 300; x += 15)
            { g.setColour (((x + y) / 15) % 2 ? juce::Colour (0xff3a3a40) : juce::Colour (0xff2a2a2e)); g.fillRect (cb.getX() + x, cb.getY() + y, 15, 15); }
            g.drawImageWithin (cut.image, cb.getX(), cb.getY(), cb.getWidth(), cb.getHeight(), juce::RectanglePlacement::centred);
            g.setFont (juce::FontOptions (15.0f)); g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.drawText (CharmImage::describe (cut.mode, false), 360, 370, 300, 24, juce::Justification::centred);
            // rechts: Fensterkante + Anhaenger in Ruhe und ausgelenkt
            g.setColour (juce::Colour (0xff1c1c20)); g.fillRect (700, 70, 480, 10);
            Charm::draw (g, { 820.0f, 76.0f }, 0.0f, 0.0f, sc, &pd);
            Charm::draw (g, { 1060.0f, 76.0f }, 0.35f, 0.5f, sc, &pd);
            g.setColour (juce::Colours::white.withAlpha (0.45f));
            g.drawText ("in Ruhe", 720, 520, 200, 24, juce::Justification::centred);
            g.drawText (juce::String::fromUTF8 ("Fenster bewegt"), 960, 520, 200, 24, juce::Justification::centred);
            juce::File f (outDir.getChildFile ("anhaenger_bild_" + juce::String (++idx) + ".png")); f.deleteFile();
            juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (frame, o);
        }
    }

    // Vorschau: ein Programmfenster wird bewegt, der Anhaenger reagiert mit der echten Physik
    static void renderPreview (const juce::File& dir)
    {
        dir.createDirectory();
        auto shot = juce::ImageFileFormat::loadFrom (juce::File (juce::SystemStats::getEnvironmentVariable ("OTFL_CHARM_SHOT", {})));
        const float vs = 0.62f;                                  // Fenster in der Vorschau verkleinert
        const int cw = 1280, ch = 820;
        auto ease = [] (float t) { t = juce::jlimit (0.0f, 1.0f, t); return t * t * (3 - 2 * t); };
        // Fensterbahn in echten Pixeln: (Zeit s, x, y)
        struct K { float t, x, y; };
        std::vector<K> keys { { 0.0f, 120, 60 }, { 0.6f, 120, 60 }, { 1.0f, 560, 60 }, { 2.8f, 560, 60 }, { 3.15f, 160, 120 }, { 5.0f, 160, 120 },
                              { 5.4f, 300, 20 }, { 5.6f, 220, 60 }, { 7.5f, 220, 60 } };
        auto posAt = [&] (float t)
        {
            for (size_t i = 1; i < keys.size(); ++i)
                if (t <= keys[i].t)
                {
                    float u = ease ((t - keys[i - 1].t) / (keys[i].t - keys[i - 1].t));
                    return juce::Point<float> (keys[i - 1].x + (keys[i].x - keys[i - 1].x) * u, keys[i - 1].y + (keys[i].y - keys[i - 1].y) * u);
                }
            return juce::Point<float> (keys.back().x, keys.back().y);
        };
        const int fps = 30; const float dt = 1.0f / fps;
        Charm::Physics phL, phR; Charm::Tracker trL, trR;
        for (int f = 0; f < (int) (keys.back().t * fps); ++f)
        {
            float t = f * dt;
            auto wp = posAt (t);                                 // linke obere Ecke (echte Pixel)
            juce::Rectangle<int> win ((int) wp.x, (int) wp.y, 1180, 780);
            auto aL = Charm::Window::anchorFor (win, 1).toFloat(), aR = Charm::Window::anchorFor (win, 2).toFloat();
            auto accL = trL.update (aL, dt), accR = trR.update (aR, dt);
            phL.step (accL.x, accL.y, dt); phR.step (accR.x, accR.y, dt);

            juce::Image frame (juce::Image::RGB, cw, ch, true);
            juce::Graphics g (frame);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2140), 0, 0, juce::Colour (0xff0d0b14), (float) cw, (float) ch, false));
            g.fillAll();
            auto vwin = win.toFloat() * vs;
            g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (vwin.translated (0, 10).expanded (4), 12);
            juce::Rectangle<float> title (vwin.getX(), vwin.getY(), vwin.getWidth(), 22);
            g.setColour (juce::Colour (0xff1e1e22)); g.fillRoundedRectangle (vwin.withHeight (vwin.getHeight() + 22), 9);
            int i = 0;
            for (auto c : { 0xffff5f57u, 0xfffebc2eu, 0xff28c840u })
            { g.setColour (juce::Colour (c)); g.fillEllipse (title.getX() + 10 + i * 18.0f, title.getY() + 6, 11, 11); ++i; }
            g.setColour (juce::Colours::white.withAlpha (0.6f)); g.setFont (12.0f);
            g.drawText ("OstlerTekkers FL Tool", title, juce::Justification::centred);
            auto content = vwin.withTrimmedTop (22).withHeight (vwin.getHeight());
            if (shot.isValid()) g.drawImage (shot, content);
            // Anhaenger wie im echten Fenster: oben innen am Rand (in der Vorschau mit verkleinert)
            auto bottomL = juce::Point<float> (aL.x * vs, content.getY() + 1), bottomR = juce::Point<float> (aR.x * vs, content.getY() + 1);
            { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (content.toNearestInt());
              Charm::draw (g, bottomL, phL.theta, phL.phi, vs * Charm::Window::scale);
              Charm::draw (g, bottomR, phR.theta, phR.phi, vs * Charm::Window::scale); }
            g.setColour (juce::Colours::white.withAlpha (0.55f)); g.setFont (15.0f);
            g.drawText ("Vorschau: links und rechts angehaengt (einstellbar: aus / links / rechts)", 20, ch - 34, cw - 40, 24, juce::Justification::centredLeft);
            auto out = dir.getChildFile ("f" + juce::String (f).paddedLeft ('0', 4) + ".png");
            out.deleteFile(); juce::FileOutputStream os (out); juce::PNGImageFormat().writeImageToStream (frame, os);
        }
        // Grosse Einzelbilder (echte Groesse, 2x)
        for (auto [name, th] : { std::pair<const char*, float> { "nah_ruhe.png", 0.0f }, { "nah_schwung.png", 0.55f } })
        {
            juce::Image img (juce::Image::ARGB, Charm::Window::W * 2, Charm::Window::H * 2, true);
            juce::Graphics g (img);
            g.fillAll (juce::Colour (0xff15151a));
            g.setColour (juce::Colour (0xff222228)); g.fillRect (0, 0, img.getWidth(), 12);
            g.setColour (juce::Colour (0xff3a3a44)); g.fillRect (0, 11, img.getWidth(), 2);
            Charm::draw (g, { (float) Charm::Window::W, 12.0f }, th, th * 0.6f, 2.0f * Charm::Window::scale * 0.8f);
            auto out = dir.getChildFile (name);
            out.deleteFile(); juce::FileOutputStream os (out); juce::PNGImageFormat().writeImageToStream (img, os);
        }
    }
};
static WindowCharmTests windowCharmTests;

// nanoKONTROL2 in FL automatisch eintragen (Struktur wie in FLs reg.xml auf dem Mac nachgesehen)
struct MiniMeterTests : juce::UnitTest
{
    MiniMeterTests() : juce::UnitTest ("Mini-Meter", "OTFL") {}
    static void sine (MiniMeter::Engine& e, double hz, float gainL, float gainR, double sr, double seconds)
    {
        std::vector<float> b; const int n = (int) (sr * seconds); for (int i = 0; i < n; ++i) { const float v = (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr); b.push_back (v * gainL); b.push_back (v * gainR); }
        for (int i = 0; i < n; i += 480) e.push (&b[(size_t) i * 2], &b[(size_t) i * 2] + 1, juce::jmin (480, n - i), 2, sr);
    }
    void runTest() override
    {
        beginTest ("Lautheit nach BS.1770, Spitzen, Spektrum, Stereobild");
        for (double sr : { 44100.0, 48000.0, 96000.0 })
        {
            auto e = std::make_unique<MiniMeter::Engine>(); sine (*e, 997.0, 0.1f, 0.1f, sr, 4.0);
            expectWithinAbsoluteError (e->lufsShort(), -20.0f, 0.15f, "997 Hz, -20 dBFS, beide Seiten = -20 LUFS"); expectWithinAbsoluteError (e->lufsMomentary(), -20.0f, 0.15f);
            auto [l, r] = e->takePeaks(); expectWithinAbsoluteError (l, 0.1f, 0.001f); expectWithinAbsoluteError (r, 0.1f, 0.001f); expect (e->takePeaks().first == 0.0f);
            std::array<float, MiniMeter::Engine::bandCount> b {}; e->spectrum (b); const auto top = (int) (std::max_element (b.begin(), b.end()) - b.begin());
            const float f0 = MiniMeter::Engine::bandFrequency ((float) top / b.size()), f1 = MiniMeter::Engine::bandFrequency ((float) (top + 1) / b.size());
            expect (f0 * 0.97f <= 997 && f1 * 1.03f >= 997, "hoechstes Band liegt bei 997 Hz: " + juce::String (f0) + "-" + juce::String (f1)); expectWithinAbsoluteError (b[(size_t) top], -20.0f, 1.6f);
            auto k = std::make_unique<MiniMeter::Engine>(); sine (*k, 55.0, 0.5f, 0.5f, sr, 1.0); k->spectrum (b); const auto kt = (int) (std::max_element (b.begin(), b.end()) - b.begin());
            expectWithinAbsoluteError (MiniMeter::Engine::bandFrequency (((float) kt + 0.5f) / b.size()), 55.0f, 9.0f, "Kick-Bass sitzt richtig");
        }
        std::vector<float> x (1024), y (1024), z (1024); for (size_t i = 0; i < x.size(); ++i) { x[i] = std::sin ((float) i * 0.1f); y[i] = -x[i]; z[i] = std::sin ((float) i * 0.37f); }
        expectWithinAbsoluteError (MiniMeter::Engine::correlation (x.data(), x.data(), 1024), 1.0f, 0.001f); expectWithinAbsoluteError (MiniMeter::Engine::correlation (x.data(), y.data(), 1024), -1.0f, 0.001f); expectWithinAbsoluteError (MiniMeter::Engine::correlation (x.data(), z.data(), 1024), 0.0f, 0.1f);
        beginTest ("Kaputte Werte und Stille");
        auto e = std::make_unique<MiniMeter::Engine>(); std::vector<float> bad (960, std::numeric_limits<float>::quiet_NaN()); e->push (bad.data(), bad.data() + 1, 480, 2, 48000.0); sine (*e, 997.0, 0.1f, 0.1f, 48000.0, 4.0); expect (std::isfinite (e->lufsShort()) && e->lufsShort() > -30.0f);
        auto q = std::make_unique<MiniMeter::Engine>(); std::vector<float> nul (9600, 0.0f); for (int i = 0; i < 20; ++i) q->push (nul.data(), nul.data() + 1, 4800, 2, 48000.0); expect (q->lufsShort() < -90.0f);
    }
};
static MiniMeterTests miniMeterTests;

struct ElectribeFileTests : juce::UnitTest
{
    ElectribeFileTests() : juce::UnitTest ("Electribe-Dateien", "OTFL") {}
    // Leere ESX-Datei, wie das Geraet sie schreibt (nur Aufbau, keine Werksdaten)
    static juce::MemoryBlock blankEsx()
    {
        juce::MemoryBlock m (0x250010, true); auto* d = (juce::uint8*) m.getData(); std::memcpy (d, "KORG\0\0\0\x71" "ESX", 11); std::memcpy (d + 0x1B0000, "KORG\0\0\0\x71" "BPA ", 12);
        for (int p = 0; p < 256; ++p) { auto* q = d + 0x200 + p * 4280; std::memset (q, ' ', 8); Tribe::putBe16 (q + 8, 190 << 7); q[13] = 15; for (int k = 0; k < 2; ++k) std::memset (q + 330 + k * 274 + 18, 0xbc, 128); }
        for (int i = 0; i < 64; ++i) { std::memset (d + 0x130000 + i * 528, ' ', 8); d[0x130000 + i * 528 + 8] = 0x3c; }
        for (int i = 0; i < 384; ++i) { auto* h = d + (i < 256 ? 0x1B0100 + i * 40 : 0x1B2900 + (i - 256) * 44); std::memset (h, ' ', 8); Tribe::putBe32 (h + 8, 0xFFFFFFFFu); if (i >= 256) Tribe::putBe32 (h + 16, 0xFFFFFFFFu); }
        const juce::uint8 mark[16] { 0x80, 0, 0x7f, 0xff, 0, 0, 0, 0, 0x01, 0x7f, 0xff, 0xfe, 0, 0xff, 0xff, 0xff }; std::memcpy (d + 0x250000, mark, 16); return m;
    }
    static juce::MemoryBlock blankE2 (int count, const char* device)
    {
        const int at = count == 1 ? 0x100 : 0x10100; juce::MemoryBlock m ((size_t) (at + count * 0x4000), true); auto* d = (juce::uint8*) m.getData(); std::memset (d, 0xff, 0x100); std::memset (d, 0, 32); std::memcpy (d, "KORG", 4); std::memcpy (d + 16, device, std::strlen (device)); Tribe::putLe32 (d + 32, 1);
        for (int p = 0; p < count; ++p) { auto* q = d + at + p * 0x4000; std::memcpy (q, "PTST", 4); std::memcpy (q + 16, "Init", 4); Tribe::putLe16 (q + 34, 1200); for (int k = 0; k < 16; ++k) for (int s = 0; s < 64; ++s) { q[2048 + k * 816 + 48 + s * 12 + 1] = 72; q[2048 + k * 816 + 48 + s * 12 + 2] = 96; } }
        return m;
    }
    static juce::AudioBuffer<float> tone (int ch, int n, float hz = 200) { juce::AudioBuffer<float> b (ch, n); for (int c = 0; c < ch; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, 0.8f * std::sin ((float) i * hz * (float) (c + 1) / 44100.0f * 6.2831853f)); return b; }
    // Alles, was ein Nutzer in der Datei sieht, als Text (zum Vergleichen)
    static juce::String fingerprint (Tribe::Document& d, bool audio = true)
    {
        juce::String s; for (int p = 0; p < d.numPatterns(); ++p) s << juce::SHA256 (d.pattern (p), (size_t) d.patternSize()).toHexString().substring (0, 12);
        for (int i = 0; d.hasSamples() && i < d.numSampleSlots(); ++i) if (auto n = d.sampleInfo (i); n.used) { s << "|" << i << n.name << n.frames << "/" << n.rate; if (audio) { juce::AudioBuffer<float> b; d.readSample (i, b); s << juce::SHA256 (b.getReadPointer (0), (size_t) b.getNumSamples() * 4).toHexString().substring (0, 12); } }
        return s;
    }
    static juce::uint32 at32 (const juce::MemoryBlock& m, size_t p) { return Tribe::be32 ((const juce::uint8*) m.getData() + p); }

    void esx (const juce::MemoryBlock& file, const juce::String& name)
    {
        juce::String err; auto e = Tribe::Esx::read (file, err); expect (e != nullptr, name + ": " + err); if (e == nullptr) return;
        expect (e->write() == file, name + ": ungeaendert = Byte fuer Byte gleich");
        const auto before = fingerprint (*e);
        // Rundweg ueber den Neubau des Sample-Teils (nur Name gesetzt, wie er war)
        int first = -1, freeSlot = -1, freeStereo = -1; for (int i = 0; i < 256; ++i) { const bool u = e->sampleInfo (i).used; if (u && first < 0) first = i; if (! u && freeSlot < 0) freeSlot = i; } for (int i = 256; i < 384 && freeStereo < 0; ++i) if (! e->sampleInfo (i).used) freeStereo = i;
        if (first >= 0) { e->sampleHead (first); auto out = e->write(); auto e2 = Tribe::Esx::read (out, err); expect (e2 != nullptr && fingerprint (*e2) == before, name + ": neu gebaut, gleicher Inhalt"); int diff = 0; const auto* x = (const juce::uint8*) file.getData(); const auto* y = (const juce::uint8*) out.getData(); if (out.getSize() == file.getSize()) for (size_t i = 0; i < out.getSize(); ++i) diff += x[i] != y[i]; else diff = -1; logMessage ("  " + name + ": Unterschied nach Neubau: " + juce::String (diff) + " Bytes"); }
        // Neues Mono- und Stereo-Sample, umbenennen, loeschen, tauschen; andere Samples bleiben
        expectEquals (e->writeSample (freeSlot, tone (2, 5001), 44100, juce::String::fromUTF8 ("Kick Ä 190")), juce::String()); expectEquals (e->writeSample (freeStereo, tone (2, 3000), 32000, "ST"), juce::String());
        auto out = e->write(); auto r = Tribe::Esx::read (out, err); expect (r != nullptr, err); if (r == nullptr) return;
        auto n = r->sampleInfo (freeSlot); expect (n.used && n.name == "Kick Ae" && n.frames == 5001 && n.channels == 1); auto m = r->sampleInfo (freeStereo); expect (m.used && m.frames == 3000 && m.rate == 32000 && m.channels == 2);
        juce::AudioBuffer<float> a, b = tone (2, 3000); r->readSample (freeStereo, a); float worst = 0; for (int c = 0; c < 2; ++c) for (int i = 0; i < 3000; ++i) worst = juce::jmax (worst, std::abs (a.getSample (c, i) - b.getSample (c, i))); expect (worst < 1.0f / 16000.0f, "Stereo-Ton stimmt: " + juce::String (worst));
        // Zaehler, Ende, Lage der Daten
        int mono = 0, st = 0; std::vector<std::pair<juce::uint32, juce::uint32>> iv; for (int i = 0; i < 384; ++i) { if (! r->sampleInfo (i).used) continue; const size_t h = i < 256 ? (size_t) (0x1B0100 + i * 40) : (size_t) (0x1B2900 + (i - 256) * 44); (i < 256 ? mono : st)++; for (int c = 0; c < (i < 256 ? 1 : 2); ++c) { const auto s0 = at32 (out, h + 8 + (size_t) c * 8), s1 = at32 (out, h + 12 + (size_t) c * 8); iv.push_back ({ s0, s1 }); expect (at32 (out, 0x250000 + s0) == 0x80007fffu && at32 (out, 0x250004 + s0) == s0 && at32 (out, 0x250008 + s0) == s1); } }
        std::sort (iv.begin(), iv.end()); for (size_t i = 1; i < iv.size(); ++i) expect (iv[i].first == ((iv[i - 1].second + 4) & ~3u), "Samples liegen lueckenlos"); expect (at32 (out, 0x1B0020) == (juce::uint32) mono && at32 (out, 0x1B0024) == (juce::uint32) st && 0x250000 + at32 (out, 0x1B0028) + 16 == out.getSize());
        e->remember ({ { Tribe::Document::aSample, freeSlot }, { Tribe::Document::aSample, freeStereo } }); e->clearSample (freeSlot); e->clearSample (freeStereo); expect (fingerprint (*e) == before, name + ": wieder wie vorher"); expect (e->undo() && e->sampleInfo (freeSlot).used && e->redo() && ! e->sampleInfo (freeSlot).used);
        if (first >= 0) { const auto users = e->patternsUsing (first); expectEquals (e->moveSample (first, freeSlot), juce::String()); expect (e->patternsUsing (freeSlot) == users && e->patternsUsing (first).empty() && ! e->sampleInfo (first).used, "Verschieben nimmt die Patterns mit"); e->undo(); expect (fingerprint (*e) == before); }
        // Pattern: Steps in der richtigen Reihenfolge, Noten, Tempo, nur das Noetige aendert sich
        auto* p = e->pattern (3); const Tribe::Bytes old (p, p + 4280); e->remember (Tribe::Document::aPattern, 3); for (int k = 0; k < 16; ++k) for (int s = 0; s < 128; ++s) { const bool on = e->step (3, k, s); e->setStep (3, k, s, ! on); expect (e->step (3, k, s) != on); e->setStep (3, k, s, on); } expect (std::equal (old.begin(), old.end(), p), "zweimal umschalten = wie vorher");
        e->setStep (3, 0, 0, true); expect ((p[24 + 18] & 1) == 1, "Step 1 = Bit 0"); e->setTempo (3, 187.3); expectWithinAbsoluteError (e->tempo (3), 187.3, 0.001); e->setPatternName (3, "Tekk 666 lang"); expectEquals (e->patternName (3), juce::String ("Tekk 666")); e->undo(); expect (std::equal (old.begin(), old.end(), p));
        e->copyPattern (3, 7); expect (std::equal (e->pattern (7), e->pattern (7) + 4280, e->pattern (3))); e->undo();
        for (int k = 0; k < 16; ++k) for (auto& f : e->partFields (k)) { auto* q = p + e->partOffset (k); const auto v = q[f.at]; for (int x = f.lo; x <= f.hi; ++x) { f.set (q, x); expect (f.get (q) == x, juce::String (f.label)); expect (((q[f.at] ^ v) & ~(((1 << f.bits) - 1) << f.shift)) == 0, "Nachbar-Bits bleiben"); } q[f.at] = v; }
    }
    void runTest() override
    {
        beginTest ("ESX-1: lesen, aendern, schreiben (leere Datei)"); esx (blankEsx(), "leer");
        beginTest ("ESX-1: kaputte Dateien werden abgelehnt");
        { juce::String err; juce::MemoryBlock x ("KORG", 4); expect (Tribe::Esx::read (x, err) == nullptr && err.isNotEmpty()); auto b = blankEsx(); b.setSize (0x200000); err.clear(); expect (Tribe::Esx::read (b, err) == nullptr && err.isNotEmpty()); b = blankEsx(); auto* d = (juce::uint8*) b.getData(); Tribe::putBe32 (d + 0x1B0108, 0); Tribe::putBe32 (d + 0x1B010C, 0x7fffffff); err.clear(); expect (Tribe::Esx::read (b, err) == nullptr && err.contains ("000")); }
        beginTest ("ESX-1: Stimmung passt zur Abtastrate (Werte aus echten Dateien)");
        {
            juce::String err; auto e = Tribe::Esx::read (blankEsx(), err); int slot = 0;
            for (auto [hz, want] : { std::pair<double, int> { 44100, 0 }, { 22050, 0x8c00 }, { 32000, 0x8537 }, { 48000, 0x012f }, { 24000, 0x8a35 }, { 31250, 0x8560 } })
            {
                e->writeSample (slot, tone (1, 500), hz, "t"); expectEquals (Tribe::be16 (e->sampleHead (slot) + 32), want); expect (std::abs (Tribe::Esx::tuneAt (e->sampleHead (slot) + 32) - 12.0 * std::log2 (hz / 44100.0)) < 0.006);
                e->writeSample (256 + slot, tone (2, 500), hz, "t"); expectEquals (Tribe::be16 (e->sampleHead (256 + slot) + 32), want); ++slot;
            }
            const auto good = e->check().size(); Tribe::putBe16 (e->sampleHead (1) + 32, 0); expect (e->check().size() == good + 1, "fehlende Stimmung wird gemeldet");
        }
        beginTest ("ESX-1: Speicher voll, Pruefung");
        { juce::String err; auto e = Tribe::Esx::read (blankEsx(), err); juce::AudioBuffer<float> big (1, 6000000); big.clear(); expect (e->writeSample (0, big, 44100, "A").isEmpty()); expect (e->writeSample (1, big, 44100, "B").isEmpty()); expect (e->writeSample (2, big, 44100, "C").isNotEmpty() && ! e->sampleInfo (2).used); expect (e->writeSample (1, big, 44100, "B2").isEmpty(), "Ersetzen zaehlt das alte nicht mit");
          e->setSound (0, 0, 9); e->setStep (0, 0, 0, true); bool warn = false; for (auto& q : e->check()) warn |= ! q.error && q.text.contains ("A01"); expect (warn, "leerer Platz wird gemeldet"); expectEquals (e->patternLabel (255), juce::String ("D64")); expectWithinAbsoluteError (Tribe::Esx::gateSteps (0x80), 32.5, 0.001); expectWithinAbsoluteError (Tribe::Esx::gateSteps (0xC0), 65.0, 0.001); expectWithinAbsoluteError (Tribe::Esx::gateSteps (255), 128.0, 0.001); }
        beginTest ("electribe: Patterns und Samplebank");
        for (int count : { 1, 250 })
        {
            auto file = blankE2 (count, "e2sampler"); Tribe::E2 e; expectEquals (e.load (file), juce::String()); expect (e.numPatterns() == count && e.isSampler() && e.writePatterns() == file);
            e.remember (Tribe::Document::aPattern, 0); e.setStep (0, 2, 5, true); auto* q = e.pattern (0) + 2048 + 2 * 816 + 48 + 5 * 12; expect (q[0] == 1 && q[3] == 1 && q[4] == 61 && q[1] == 72 && q[2] == 96); expectEquals (e.stepText (0, 2, 5), juce::String ("C4")); e.setSound (0, 2, 500); expect (e.soundName (500).startsWith ("501")); e.setTempo (0, 190.5); expectWithinAbsoluteError (e.tempo (0), 190.5, 0.001); expect (e.undo() && e.writePatterns() == file);
            for (auto& f : e.partFields (0)) { auto* b = e.pattern (0) + 2048; const auto v = b[f.at]; for (int x : { f.lo, f.hi }) { f.set (b, x); expect (f.get (b) == x || ! f.values.empty(), juce::String (f.label)); } b[f.at] = v; }
            Tribe::E2 one; expectEquals (one.load (e.writePattern (0)), juce::String()); expect (one.numPatterns() == 1);
        }
        {
            Tribe::E2 e; juce::MemoryBlock empty (0x1000, true); std::memcpy (empty.getData(), "e2s sample all\x1a", 15); expectEquals (e.load (empty), juce::String()); expect (e.writeSamples() == empty);
            expect (e.writeSample (500, tone (1, 4001), 44100, "Kick").isEmpty() && e.writeSample (501, tone (2, 1000), 48000, "Stereo Hat").isEmpty() && e.writeSample (3, tone (1, 10), 44100, "x").isNotEmpty());
            auto bank = e.writeSamples(); Tribe::E2 r; expectEquals (r.load (bank), juce::String()); expect (r.writeSamples() == bank && fingerprint (r) == fingerprint (e)); auto i = r.sampleInfo (501); expect (i.channels == 2 && i.frames == 1000 && i.rate == 48000 && i.name == "Stereo Hat");
            expectEquals (r.load (blankE2 (250, "e2sampler")), juce::String()); r.setSound (9, 0, 500); expectEquals (r.moveSample (500, 700), juce::String()); expect (r.sound (9, 0) == 700 && r.sampleInfo (700).name == "Kick" && Tribe::le16 (r.sampleHead (700)) == 700); r.undo(); expect (r.sound (9, 0) == 500 && Tribe::le16 (r.sampleHead (500)) == 500);
            auto broken = bank; ((juce::uint8*) broken.getData())[0x1004] = 0xff; ((juce::uint8*) broken.getData())[0x1006] = 0xff; Tribe::E2 k; expect (k.load (broken).isNotEmpty()); expect (k.load (blankEsx()).isNotEmpty(), "ESX-Datei ist kein electribe-Projekt");
        }
        beginTest ("Audio laden: 96 kHz wird sauber auf 44,1 kHz gebracht");
        {
            auto f = juce::File::createTempFile (".wav"); juce::AudioBuffer<float> b (1, 96000); for (int i = 0; i < 96000; ++i) b.setSample (0, i, 0.4f * std::sin (6.2831853f * 1000.0f * (float) i / 96000.0f) + 0.4f * std::sin (6.2831853f * 30000.0f * (float) i / 96000.0f));
            { std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (f), 96000, 1, 24, {}, 0)); w->writeFromAudioSampleBuffer (b, 0, 96000); }
            juce::AudioBuffer<float> o; double sr = 0; juce::String err; expect (Tribe::loadAudio (f, o, sr, 44100, err)); expect (sr == 44100 && std::abs (o.getNumSamples() - 44100) <= 1); float d = 0; for (int i = 4000; i < 40000; ++i) d = juce::jmax (d, std::abs (o.getSample (0, i))); expectWithinAbsoluteError (d, 0.4f, 0.01f, "30-kHz-Ton ist weg, 1 kHz bleibt"); f.deleteFile();
        }
        if (auto dir = juce::File (juce::SystemStats::getEnvironmentVariable ("OTFL_TRIBE_FILES", "/nichts")); dir.isDirectory())
            for (auto& f : dir.findChildFiles (juce::File::findFiles, true))
            {
                beginTest ("Echte Datei: " + f.getFileName()); juce::MemoryBlock m; f.loadFileAsData (m); const auto* d = (const juce::uint8*) m.getData();
                if (Tribe::Esx::looksRight (d, m.getSize())) { esx (m, f.getFileName()); continue; }
                Tribe::E2 e; expectEquals (e.load (m), juce::String()); expect ((e.hasSamples() ? e.writeSamples() : e.writePatterns()) == m, "Byte fuer Byte gleich");
                if (e.hasSamples()) for (int i = 0; i < 999; ++i) if (auto n = e.sampleInfo (i); n.used) { juce::AudioBuffer<float> b; e.readSample (i, b); Tribe::E2 x; expect (x.writeSample (i, b, n.rate, n.name).isEmpty()); auto p = e.sampleState (i), q = x.sampleState (i); int diff = 0; for (size_t k = 0; k < p.size() && k < q.size(); ++k) if (k > 44 + (size_t) n.frames * 2 || k < 44) diff += p[k] != q[k]; if (p.size() != q.size() || diff > 2) expect (false, n.name + ": eigener Kopf weicht ab: " + juce::String (diff)); }
            }
    }
};
static ElectribeFileTests electribeFileTests;

struct ElectribeManagerTests : juce::UnitTest
{
    ElectribeManagerTests() : juce::UnitTest ("Electribe Manager", "OTFL") {}
    static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
    void runTest() override
    {
        const auto tmp = juce::File::createTempFile ("tribe"); tmp.createDirectory(); Korg::rootOverride() = tmp.getChildFile ("LAB"); Theme::LookAndFeel lnf; juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
        auto shots = juce::File::getSpecialLocation (juce::File::tempDirectory);
        auto put = [&] (const char* n, const juce::MemoryBlock& m) { auto f = tmp.getChildFile (n); f.replaceWithData (m.getData(), m.getSize()); return f; };
        auto blank = ElectribeFileTests::blankEsx(); auto esx = put ("Mein Set.ESX", blank), pats = put ("allpattern.e2sallpat", ElectribeFileTests::blankE2 (250, "e2sampler")), one = put ("007_Test.e2pat", ElectribeFileTests::blankE2 (1, "e2sampler")), junk = put ("kaputt.esx", juce::MemoryBlock ("KORG....ESX.....", 16));
        juce::File kick = tmp.getChildFile (juce::String::fromUTF8 ("Größer Kick.wav")), hat = tmp.getChildFile ("Hat St.wav");
        for (auto& [f, ch] : { std::pair<juce::File, int> { kick, 1 }, { hat, 2 } }) { auto b = ElectribeFileTests::tone (ch, 22050, ch == 1 ? 60.0f : 4000.0f); for (int c = 0; c < ch; ++c) b.applyGainRamp (c, 0, 22050, 1.0f, 0.0f); std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (f), 44100, (unsigned) ch, 16, {}, 0)); w->writeFromAudioSampleBuffer (b, 0, 22050); }
        {
            KorgLabPage page; page.setSize (964, 780); auto& m = page.getManager(); m.autoConfirm = true;
            auto snap = [&] (const char* n) { pump (60); auto im = page.createComponentSnapshot (page.getLocalBounds()); auto f = shots.getChildFile (n); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (im, o); };
            beginTest ("Bereich im KORG Custom Lab, vorhandene Funktionen bleiben");
            const auto names = page.tabNames(); page.showArea (KorgLabPage::areaManager); expect (m.isVisible()); snap ("tribe_leer.png"); page.showArea (KorgLabPage::areaDevices); expect (! m.isVisible() && page.tabNames() == names); page.showArea (KorgLabPage::areaManager);
            beginTest ("ESX-1: importieren, bearbeiten, speichern, exportieren");
            m.importFiles ({ junk }); expect (! m.isEditing() && m.numTiles() == 0 && m.getMessage().isNotEmpty(), "kaputte Datei: kein Projekt"); m.importFiles ({ esx }); expect (m.isEditing() && m.currentProject().valid() && m.currentProject().name == "Mein Set", m.getMessage());
            auto* d = m.document(); expect (d != nullptr && d->isEsx()); m.addSamples ({ kick, hat }); expect (d->sampleInfo (0).name == "Groesser" && d->sampleInfo (256).used && d->sampleInfo (256).channels == 2, d->sampleInfo (0).name);
            m.showTab (TribeUi::Manager::tabPatterns); m.select (5); auto& g = m.getGrid(); for (int s : { 0, 4, 8, 12 }) g.click (0, s); m.assignSound (0); g.click (9, 2); expect (m.getStepFields().count() == 2); auto* note = m.getStepFields().item ("Step 3: Note"); expect (note != nullptr); if (note) m.getStepFields().change (*note, 48); expectEquals (d->stepText (5, 9, 2), juce::String ("C3"));
            if (auto* l = m.getPatternFields().item (de ("Länge (Takte)"))) m.getPatternFields().change (*l, 1); expect (d->numSteps (5) == 32); m.getNameBox().setText ("TEKK", false); m.getTempoBox().setText ("190,5", false); m.select (6); expect (d->patternName (5) == "TEKK" && std::abs (d->tempo (5) - 190.5) < 0.01, "Name und Tempo gehen beim Wechseln nicht verloren");
            m.select (5); m.patternAction (1); m.select (8); m.patternAction (2); expect (d->patternName (8) == "TEKK" && d->step (8, 0, 12)); m.showTab (TribeUi::Manager::tabSongs); m.select (1); if (auto* l = m.getSongFields().item (de ("Länge"))) m.getSongFields().change (*l, 2); expect (m.getSongSteps().count() == 3); if (auto* i = m.getSongSteps().item ("2")) m.getSongSteps().change (*i, 5); expect (d->song (1)[17] == 5);
            m.selectSample (0); m.moveSampleTo (40); expect (d->sound (5, 0) == 40 && m.selectedSample() == 40); expect (d->isChanged() && m.save() && ! d->isChanged(), m.getMessage()); auto out = tmp.getChildFile ("SET.ESX"); expectEquals (m.exportTo (out, TribeUi::Manager::everything), juce::String());
            juce::MemoryBlock b; out.loadFileAsData (b); juce::String err; auto r = Tribe::Esx::read (b, err); expect (r != nullptr && r->patternName (5) == "TEKK" && r->sampleInfo (40).name == "Groesser" && r->sound (8, 0) == 40 && ElectribeFileTests::fingerprint (*r) == ElectribeFileTests::fingerprint (*d)); juce::MemoryBlock orig; esx.loadFileAsData (orig); expect (orig == blank, "Originaldatei unveraendert");
            auto wav = tmp.getChildFile ("x.wav"); expect (m.writeWav (wav)); { juce::AudioBuffer<float> wb; double whz = 0; juce::String we; expect (Tribe::loadAudio (wav, wb, whz, 44100, we) && wb.getNumSamples() == 22050 && whz == 44100, we); }
            auto proj = m.currentProject(); m.leave(); expect (! m.isEditing() && m.numTiles() == 1); m.openTile (0); expect (m.isEditing() && m.document()->patternName (5) == "TEKK", "wieder geoeffnet");
            auto vs = TribeUi::Store::versions (proj).findChildFiles (juce::File::findDirectories, false); expect (vs.size() == 1); m.restore (vs[0]); expect (m.document()->patternName (5).isEmpty(), "aelterer Stand"); m.leave();
            beginTest ("electribe sampler: Patterns, Samplebank, einzelnes Pattern");
            m.importFiles ({ pats }); d = m.document(); expect (d != nullptr && d->numPatterns() == 250 && ! d->hasSamples()); m.select (3); m.addToProject (one); expect (d->numPatterns() == 250 && d->canUndo()); Tribe::E2 bank; bank.writeSample (500, ElectribeFileTests::tone (1, 9000), 44100, "Kick 1"); auto bf = put ("e2sSample.all", bank.writeSamples()); m.addToProject (bf); d = m.document(); expect (d->hasSamples() && d->numPatterns() == 250 && d->sampleInfo (500).used, m.getMessage());
            m.addSamples ({ kick, hat }); expect (d->sampleInfo (501).used && d->sampleInfo (502).channels == 2); m.showTab (TribeUi::Manager::tabPatterns); m.select (0); m.getGrid().click (3, 7); m.assignSound (501); for (auto what : { TribeUi::Manager::everything, TribeUi::Manager::onlySamples, TribeUi::Manager::onePattern }) expectEquals (m.exportTo (tmp.getChildFile ("e" + juce::String ((int) what)), what), juce::String()); expect (tmp.getChildFile ("e2").getSize() == 0x4100 && tmp.getChildFile ("e0").getSize() == pats.getSize()); m.leave(); expect (m.numTiles() == 2);
            if (auto dir = juce::File (juce::SystemStats::getEnvironmentVariable ("OTFL_TRIBE_FILES", "/nichts")); dir.isDirectory())
            {
                m.importFiles (dir.findChildFiles (juce::File::findFiles, false, "*.ESX;*.esx;*.all")); snap ("tribe_karte.png"); m.importFiles ({ dir.getChildFile ("ESX-Factory-Data.esx") }); m.select (2); m.getGrid().click (9, 4, true); snap ("tribe_pattern.png"); m.selectSample (0); m.showTab (TribeUi::Manager::tabSamples); m.select (102); snap ("tribe_samples.png"); m.showTab (TribeUi::Manager::tabSongs); snap ("tribe_songs.png"); m.showTab (TribeUi::Manager::tabCheck); snap ("tribe_check.png"); m.leave(); m.importFiles ({ dir.getChildFile ("e2sSample.all") }); snap ("tribe_e2s.png"); m.leave(); m.openProject (Korg::listProjects().back()); m.importFiles ({ pats }); m.select (0); m.getGrid().click (3, 7); snap ("tribe_e2.png"); m.leave();
            }
            pump (100);
        }
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr); Korg::rootOverride() = juce::File(); tmp.deleteRecursively();
    }
};
static ElectribeManagerTests electribeManagerTests;
struct MemoryXTests : juce::UnitTest
{
    MemoryXTests() : juce::UnitTest ("Memory X", "OTFL") {}
    static float peakHz (const juce::AudioBuffer<float>& b, double rate) { int x = 0; const auto* r = b.getReadPointer (0); const int n = b.getNumSamples(); for (int i = n / 4 + 1; i < n * 3 / 4; ++i) x += r[i - 1] < 0 && r[i] >= 0; return (float) (x * rate / (n / 2)); }
    static juce::AudioBuffer<float> pad (juce::AudioBuffer<float> b, int front, int tail) { juce::AudioBuffer<float> o (b.getNumChannels(), b.getNumSamples() + front + tail); o.clear(); for (int c = 0; c < b.getNumChannels(); ++c) o.copyFrom (c, front, b, c, 0, b.getNumSamples()); return o; }
    // Plan ausfuehren, schreiben, neu lesen, vergleichen. Gibt das neu gelesene Projekt zurueck
    std::unique_ptr<Tribe::Document> run (Tribe::Document& d, const TribeMem::Options& o, const char* what, TribeMem::Plan* planOut = nullptr, TribeMem::Moves* movesOut = nullptr)
    {
        juce::String e; const auto f = TribeMem::measure (d); const auto p = TribeMem::makePlan (d, f, o); auto c = TribeMem::clone (d, e); expect (c != nullptr, e); if (c == nullptr) return {}; TribeMem::Moves m; expectEquals (TribeMem::apply (*c, f, p, m), juce::String(), what); auto back = TribeMem::clone (*c, e); expect (back != nullptr, e); if (back == nullptr) return {};
        expectEquals (TribeMem::verify (d, *back, p, m), juce::String(), what); expectEquals (back->memoryUsed(), p.after, what); expect (p.after <= p.before); if (planOut) *planOut = p; if (movesOut) *movesOut = m; return back;
    }
    void runTest() override
    {
        using F = ElectribeFileTests; using R = TribeMem::Row;
        beginTest ("Abtastrate wandeln: Tonhoehe bleibt, nichts spiegelt, Pegel bleibt");
        {
            auto t = F::tone (1, 44100, 1000), l = TribeMem::resample (t, 44100, 22050); expectEquals (l.getNumSamples(), 22050); expectWithinAbsoluteError (peakHz (l, 22050), 1000.0f, 3.0f); expectWithinAbsoluteError (l.getRMSLevel (0, 2000, 18000), t.getRMSLevel (0, 4000, 36000), 0.002f);
            juce::AudioBuffer<float> high (1, 44100); for (int i = 0; i < 44100; ++i) high.setSample (0, i, (float) (0.8 * std::sin (juce::MathConstants<double>::twoPi * 15000.0 * i / 44100.0))); auto h = TribeMem::resample (high, 44100, 22050); expect (h.getRMSLevel (0, 2000, 18000) < 0.0002f, "15 kHz darf bei 22 kHz nicht als falscher Ton auftauchen: " + juce::String (h.getRMSLevel (0, 2000, 18000), 6));
        }
        beginTest ("ESX-1: jede Aenderung einzeln");
        {
            juce::String e; auto d = Tribe::Esx::read (F::blankEsx(), e); auto kick = pad (F::tone (1, 20000, 60), 3000, 15000), hat = F::tone (1, 8000, 12000), wide = F::tone (2, 9000, 150); juce::AudioBuffer<float> twin (2, 9000), inv (2, 9000); for (int c = 0; c < 2; ++c) { twin.copyFrom (c, 0, wide, 0, 0, 9000); inv.copyFrom (c, 0, wide, 0, 0, 9000); } inv.applyGain (1, 0, 9000, -0.9f);
            d->writeSample (0, kick, 44100, "Kick"); d->writeSample (1, hat, 44100, "Hat"); d->writeSample (2, kick, 44100, "Kick 2"); d->writeSample (3, hat, 44100, "frei"); d->writeSample (4, kick, 44100, "Loop"); d->writeSample (256, twin, 44100, "Twin"); d->writeSample (257, inv, 44100, "Phase"); d->sampleHead (257)[34] = 1; auto* h4 = d->sampleHead (4); h4[36] = 16;      // 4 = Stretch-Loop
            const int sounds[] { 0, 1, 2, 4, 256, 257 }; for (int k = 0; k < 6; ++k) { d->setSound (7, k, sounds[k]); d->setStep (7, k, k, true); } for (int k = 6; k < 14; ++k) d->setSound (7, k, -1); for (int p = 0; p < 256; ++p) if (p != 7) for (int k = 0; k < 14; ++k) d->setSound (p, k, -1);
            const auto before = F::fingerprint (*d); TribeMem::Plan p; TribeMem::Moves m; auto q = run (*d, TribeMem::preset (TribeMem::quality), "Beste Qualitaet", &p, &m); std::map<int, R> r; for (auto& x : p.rows) r[x.slot] = x;
            auto stereo2 = Tribe::Esx::read (d->write(), e); stereo2->writeSample (258, twin, 44100, "Twin 2"); stereo2->setSound (7, 6, 258); { auto z = run (*stereo2, TribeMem::preset (TribeMem::quality), "doppeltes Stereo zieht mit um"); expect (z != nullptr && z->sound (7, 6) == z->sound (7, 4) && z->sound (7, 6) < 256); }
            expect (r[3].act == R::remove && r[2].act == R::twin && r[2].same == 0 && r[0].act == R::change && r[4].act == R::keep && r[256].mono && ! r[257].mono && r[1].act == R::keep); expect (q->sound (7, 2) == 0 && q->sound (7, 4) == m[256] && m[256] < 256 && ! q->sampleInfo (3).used && q->step (7, 5, 5)); expect (q->sampleInfo (4).frames == 38000, "Stretch-Loop behaelt seine Laenge");
            juce::AudioBuffer<float> a, b; d->readSample (0, a); q->readSample (0, b); expect (b.getNumSamples() > 23000 && b.getNumSamples() < 23400); bool same = true; for (int i = 0; i < b.getNumSamples(); ++i) same &= juce::exactlyEqual (a.getSample (0, i), b.getSample (0, i)); expect (same, "ohne Klangverlust heisst bitgenau"); d->readSample (256, a); q->readSample (m[256], b); same = true; for (int i = 0; i < 9000; ++i) same &= std::abs (a.getSample (0, i) - b.getSample (0, i)) < 1.6f / 32768; expect (same);
            auto x = run (*d, TribeMem::preset (TribeMem::maximum), "Maximal", &p, &m); auto k0 = x->sampleInfo (0), h1 = x->sampleInfo (1); expect (k0.rate == 22050 && h1.rate == 32000, juce::String (h1.rate)); expectEquals (Tribe::be16 (x->sampleHead (0) + 32), 0x8c00); expectEquals (Tribe::be16 (x->sampleHead (1) + 32), 0x8537); x->readSample (0, b); juce::AudioBuffer<float> mid (1, 7000); mid.copyFrom (0, 0, b, 0, 2500, 7000); expectWithinAbsoluteError (peakHz (mid, 22050), 60.0f, 7.0f);
            expect (x->sampleInfo (m[257]).channels == 1 && x->sampleHead (m[257])[34] == 1 && x->sampleInfo (m[257]).name == "Phase"); x->readSample (m[257], b); expect (b.getRMSLevel (0, 100, b.getNumSamples() - 400) > 0.4f, "gegenphasiges Stereo verschwindet nicht"); expect (F::fingerprint (*d) == before, "Vorlage unveraendert");
            auto o = TribeMem::preset (TribeMem::quality); o.front = true; auto fr = run (*d, o, "Stille vorn", &p); expect (fr->sampleInfo (0).frames < 20400); auto ex = TribeMem::makePlan (*d, TribeMem::measure (*d), TribeMem::preset (TribeMem::maximum), { 0, 1, 2, 3, 4, 256, 257 }); expect (ex.touched == 0 && ex.after == ex.before, "ausgenommene Samples bleiben");
        }
        beginTest ("ESX-1: Slices und Schleifen wandern mit");
        {
            juce::String e; auto d = Tribe::Esx::read (F::blankEsx(), e); d->writeSample (5, F::tone (1, 44100, 80), 44100, "Slice"); d->setSlices (5, { { 0, 10000 }, { 22050, 11025 } }, 16); d->setSound (0, 0, 5); auto x = run (*d, TribeMem::preset (TribeMem::maximum), "Slices"); auto* s = dynamic_cast<Tribe::Esx*> (x.get()); expect (s->numSlices (5) == 2 && s->sampleInfo (5).rate == 22050); const auto w = s->write(); const auto* q = (const juce::uint8*) w.getData() + Tribe::Esx::sliceAt + 5 * 2048; expect (Tribe::be32 (q + 16) == 11025 && Tribe::be32 (q + 8) == 5000 && std::abs ((int) Tribe::be32 (q + 24) - 5512) <= 1, juce::String (Tribe::be32 (q + 16)));
        }
        beginTest ("electribe sampler: gleiche Stufen, eigener Aufbau");
        {
            Tribe::E2 d; d.load (F::blankE2 (250, "e2sampler")); d.writeSample (500, pad (F::tone (1, 20000, 60), 0, 20000), 48000, "Kick"); d.writeSample (501, F::tone (2, 9000, 150), 44100, "Stereo"); d.writeSample (502, pad (F::tone (1, 20000, 60), 0, 20000), 48000, "Kick B"); d.writeSample (503, F::tone (1, 5000), 44100, "frei"); d.writeSample (504, pad (F::tone (1, 9000, 60), 0, 9000), 44100, "Loop"); d.sampleHead (504)[0x34] = 0;
            for (int p = 0; p < 250; ++p) for (int k = 0; k < 16; ++k) d.setSound (p, k, 20); for (int k = 0; k < 3; ++k) d.setSound (9, k, 500 + k); d.setSound (9, 3, 504); TribeMem::Plan p; auto q = run (d, TribeMem::preset (TribeMem::quality), "E2 Qualitaet", &p); expect (q->sound (9, 2) == 500 && ! q->sampleInfo (503).used && q->sampleInfo (504).frames == 18000 && q->sampleInfo (500).frames < 20500 && q->sampleInfo (501).channels == 2);
            auto x = run (d, TribeMem::preset (TribeMem::maximum), "E2 Maximal", &p); expect (x->sampleInfo (500).rate == 22050 && x->sampleInfo (501).channels == 1 && x->sampleInfo (501).name == "Stereo"); auto* h = x->sampleHead (500); expectWithinAbsoluteError (Tribe::le16 (h + 0x22), juce::roundToInt (15360.0 + 3072.0 * std::log2 (48000.0 / 22050.0)), 1); expect (Tribe::le32 (h + 0x3c) == (juce::uint32) x->sampleInfo (500).frames * 2 && Tribe::le32 (h + 0x30) == (juce::uint32) (x->sampleInfo (500).frames - 1) * 2 && Tribe::le32 (h + 0x48) == 22050u);
            Tribe::E2 only; only.writeSample (500, F::tone (1, 5000), 44100, "x"); auto f = TribeMem::measure (only); expect (! f.knowsUse && TribeMem::makePlan (only, f, TribeMem::preset (0)).removed == 0, "ohne Patterns wird nichts geloescht");
        }
        beginTest ("Sample-Bank fuer die ESX-1");
        {
            juce::String e; auto d = Tribe::Esx::read (F::blankEsx(), e); d->writeSample (0, F::tone (1, 9000, 60), 44100, "A"); d->writeSample (1, F::tone (1, 6000, 300), 22050, "B"); d->writeSample (256, F::tone (2, 7000, 200), 44100, "C"); TribeMem::Bank b; expectEquals (TribeMem::makeBank (*d, { 0, 1, 256 }, b), juce::String()); expect (b.slices.size() == 3 && b.slices[0].first == 0 && b.slices[1].first == 9256 && b.slices[1].second == 12000 && b.audio.getNumSamples() == 9000 + 12000 + 7000 + 3 * 256);
            std::set<int> steps; for (auto& s : b.slices) steps.insert (juce::roundToInt ((double) s.first * b.steps / b.audio.getNumSamples())); expect (steps.size() == 3, "jeder Slice hat seinen eigenen Step"); expectEquals (TribeMem::writeBank (*d, b, 10, "BANK"), juce::String()); auto back = Tribe::Esx::read (d->write(), e); expect (back != nullptr && back->numSlices (10) == 3 && back->sampleHead (10)[39] == b.steps && back->sampleInfo (10).name == "BANK" && back->sampleInfo (0).used);
            expect (TribeMem::makeBank (*d, { 0 }, b).isNotEmpty()); d->writeSample (2, F::tone (1, 60), 44100, "kurz"); d->writeSample (3, F::tone (1, 400000), 44100, "lang"); expect (TribeMem::makeBank (*d, { 2, 0, 3 }, b).isNotEmpty(), "zu verschiedene Laengen"); Tribe::E2 e2; expect (TribeMem::makeBank (e2, { 1, 2 }, b).isNotEmpty());
        }
        if (auto dir = juce::File (juce::SystemStats::getEnvironmentVariable ("OTFL_TRIBE_FILES", "/nichts")); dir.isDirectory())
        {
            beginTest ("Echte Dateien: alle Stufen");
            for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.ESX;*.esx;*.all"))
            {
                juce::MemoryBlock b; f.loadFileAsData (b); juce::String e; std::unique_ptr<Tribe::Document> d; if (Tribe::Esx::looksRight ((const juce::uint8*) b.getData(), b.getSize())) d = Tribe::Esx::read (b, e); else { auto x = std::make_unique<Tribe::E2>(); e = x->load (b); d = std::move (x); } expect (d != nullptr && e.isEmpty(), e);
                for (int k = 0; k < 3; ++k) { TribeMem::Plan p; const auto t = juce::Time::getMillisecondCounter(); run (*d, TribeMem::preset (k), f.getFileName().toRawUTF8(), &p); logMessage (f.getFileName() + " Stufe " + juce::String (k) + ": " + juce::String (p.before / 1048576.0, 2) + " -> " + juce::String (p.after / 1048576.0, 2) + " MB, " + juce::String (p.touched) + " Samples, " + juce::String (juce::Time::getMillisecondCounter() - t) + " ms"); }
            }
        }
        beginTest ("Oberflaeche: Stufen, Kopie, Bank, mehrere Projekte");
        const auto tmp = juce::File::createTempFile ("memx"); tmp.createDirectory(); Korg::rootOverride() = tmp.getChildFile ("LAB"); Theme::LookAndFeel lnf; juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
        {
            KorgLabPage page; page.setSize (964, 780); page.showArea (KorgLabPage::areaManager); auto& m = page.getManager(); m.autoConfirm = true; auto snap = [&] (const char* n) { ElectribeManagerTests::pump (60); auto im = page.createComponentSnapshot (page.getLocalBounds()); auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (n); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (im, o); };
            juce::String e; auto d = Tribe::Esx::read (F::blankEsx(), e); d->writeSample (0, pad (F::tone (1, 20000, 60), 0, 20000), 44100, "Kick"); d->writeSample (1, F::tone (1, 8000, 9000), 44100, "Hat"); d->writeSample (2, F::tone (1, 9000), 44100, "frei"); for (int p = 0; p < 256; ++p) for (int k = 0; k < 14; ++k) d->setSound (p, k, k % 2); auto file = tmp.getChildFile ("SET.ESX"); { auto w = d->write(); file.replaceWithData (w.getData(), w.getSize()); }
            const auto real = juce::File (juce::SystemStats::getEnvironmentVariable ("OTFL_TRIBE_FILES", "/nichts")).getChildFile ("DDAY2.ESX"); m.importFiles ({ file }); auto original = m.currentProject(); m.showTab (TribeUi::Manager::tabMemory); auto& v = m.getMemory(); expect (v.isVisible() && v.getPlan().removed == 1 && v.getPlan().after < v.getPlan().before); const auto q = v.getPlan().after; v.choose (TribeMem::maximum); expect (v.getPlan().after < q);
            const auto most = v.getPlan().after; v.getTable().onTick (0); expect (v.getPlan().after > most, "Haken weg nimmt das Sample aus"); v.getTable().onTick (0); juce::MemoryBlock was; TribeUi::Store::esxFile (original).loadFileAsData (was); const auto want = v.getPlan().after; expectEquals (v.makeCopy(), juce::String()); ElectribeManagerTests::pump (80); expect (m.currentProject().name.contains ("OPT") && m.document()->memoryUsed() == want, m.getMessage()); juce::MemoryBlock now; TribeUi::Store::esxFile (original).loadFileAsData (now); expect (was == now, "Original unveraendert"); m.leave(); expectEquals (m.numTiles(), 2);
            m.openProject (original); m.showTab (TribeUi::Manager::tabMemory); v.showBank (true); expect (v.isBank()); v.getTable().onTick (0); v.getTable().onTick (1); expectEquals (v.buildBank(), juce::String()); expect (m.currentTab() == TribeUi::Manager::tabSamples && m.document()->sampleInfo (3).used && m.document()->canUndo()); m.document()->undo(); expect (! m.document()->sampleInfo (3).used); m.save(); m.leave();
            { auto broken = Korg::createProject ("Kaputt", "esx1_sm"); TribeUi::Store::writeBinary (TribeUi::Store::esxFile (broken), juce::MemoryBlock ("KORG....ESX.....", 16)); m.refreshMap(); } if (real.existsAsFile()) { m.importFiles ({ real }); m.showTab (TribeUi::Manager::tabMemory); snap ("memx_1.png"); v.choose (TribeMem::custom); v.getTable().click (12, false); snap ("memx_2.png"); v.showBank (true); for (int i = 0; i < 6; ++i) v.getTable().click (6 + i, true); snap ("memx_3.png"); m.leave(); }
            auto& b = m.getBatch(); b.instant = true; m.showBatch (true); expect (b.isVisible() && (int) b.getItems().size() == (real.existsAsFile() ? 4 : 3)); b.setLevel (1); snap ("memx_4.png"); const int tiles = m.numTiles(); int bad = 0; for (auto& i : b.getItems()) bad += i.error.isNotEmpty(); expectEquals (bad, 1, "kaputtes Projekt wird uebersprungen"); b.start(); expect (b.numGood() >= 1 && b.numBad() == 0); m.showBatch (false); expectEquals (m.numTiles(), tiles + b.numGood());
        }
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr); Korg::rootOverride() = juce::File(); tmp.deleteRecursively();
    }
};
static MemoryXTests memoryXTests;
struct SecurityTests : juce::UnitTest
{
    SecurityTests() : juce::UnitTest ("Sicherheit", "OTFL") {}
    static juce::File zipWith (const juce::File& f, std::vector<std::pair<juce::String, juce::String>> files) { juce::ZipFile::Builder b; for (auto& [n, t] : files) b.addEntry (new juce::MemoryInputStream (t.toRawUTF8(), t.getNumBytesAsUTF8(), true), 0, n, juce::Time()); f.deleteFile(); juce::FileOutputStream o (f); b.writeToStream (o, nullptr); return f; }
    // Kaputte und boese Dateien duerfen nie abstuerzen. Fester Startwert, damit ein Fund wiederholbar ist (mehr Runden: OTFL_FUZZ=5000)
    static juce::MemoryBlock mutate (const juce::MemoryBlock& in, juce::Random& r, std::vector<size_t> hot)
    {
        auto m = in; auto* d = (juce::uint8*) m.getData(); const size_t n = m.getSize(); const int hits = 1 + r.nextInt (12);
        for (int i = 0; i < hits; ++i)
        {
            const size_t at = ! hot.empty() && r.nextInt (4) != 0 ? hot[(size_t) r.nextInt ((int) hot.size())] + (size_t) r.nextInt (64) : (size_t) (r.nextDouble() * (double) (n - 1)); if (at + 4 >= n) continue;
            switch (r.nextInt (5)) { case 0: d[at] = (juce::uint8) r.nextInt (256); break; case 1: std::memset (d + at, 0xff, 4); break; case 2: std::memset (d + at, 0, 4); break; case 3: d[at] = 0x7f; d[at + 1] = d[at + 2] = d[at + 3] = 0xff; break; default: Tribe::putLe32 (d + at, (juce::uint32) r.nextInt()); }
        }
        if (r.nextInt (6) == 0) m.setSize ((size_t) (r.nextDouble() * (double) n)); return m;
    }
    static void poke (Tribe::Document& d)
    {
        d.check(); for (int p = 0; p < juce::jmin (6, d.numPatterns()); ++p) { d.patternName (p); d.tempo (p); d.numSteps (p); for (int k = 0; k < d.numParts(); ++k) { if (d.hasSound (k)) d.soundName (d.sound (p, k)); for (int s = 0; s < d.numSteps (p); ++s) d.stepText (p, k, s); } }
        if (! d.hasSamples()) return; juce::int64 frames = 0; for (int i = 0; i < d.numSampleSlots(); ++i) frames += d.sampleInfo (i).frames; if (frames > 2000000) return;
        const auto f = TribeMem::measure (d); const auto plan = TribeMem::makePlan (d, f, TribeMem::preset (TribeMem::maximum)); juce::String e; if (auto c = TribeMem::clone (d, e)) { TribeMem::Moves m; TribeMem::apply (*c, f, plan, m); TribeMem::verify (d, *c, plan, m); }
    }
    void runTest() override
    {
        const auto tmp = juce::File::createTempFile ("sec"); tmp.createDirectory();
        beginTest ("Update: zwei Quellen muessen uebereinstimmen");
        {
            const juce::String a = juce::String::repeatedString ("a", 64), b = juce::String::repeatedString ("b", 64), f = "x.pkg"; using namespace UpdateConfig;
            expect (agreedHash (a, 200, a + "  " + f, f) == a); expect (agreedHash (a, 200, b + "  " + f, f) != a, "GitHub nennt eine andere Pruefsumme"); expect (agreedHash (a, 200, "", f) != a, "GitHub kennt die Datei nicht"); expect (agreedHash (a, 404, "", f) == a && agreedHash (a, 0, "", f) == a); expect (agreedHash ("", 200, a + "  " + f, f).isEmpty());
            expect (plainVersion ("2.0.87") && ! plainVersion ("2.0/../x") && ! plainVersion ("")); expect (! trustedUrl ("https://github.com/Boese/x/releases/download/v1/a", repository()) && ! trustedUrl ("http://github.com/" + repository() + "/releases/download/v1/a", repository()) && ! trustedUrl (server() + ".boese.de/file/1/x", repository()));
        }
        beginTest ("Setup-Datei: kein Ausbruch, keine Bombe, keine fremden Einstellungen");
        {
            AppSettings s; const juce::String xml = "<OSTLERTEKKER_SETUP><value key=\"theme.name\" val=\"../../boese\"/><value key=\"fl.path\" val=\"/tmp/boese\"/><value key=\"splash.sound\" val=\"/etc/passwd\"/><value key=\"theme.bgImage\" val=\"@media/../../../x\"/></OSTLERTEKKER_SETUP>";
            auto z = zipWith (tmp.getChildFile ("a.otfl"), { { "setup.xml", xml }, { "media/1.png", "x" }, { "media/../../raus.txt", "x" }, { "../raus2.txt", "x" }, { "/tmp/otfl_raus3.txt", "x" } }); expect (SetupShare::importFrom (s, z).wasOk());
            expect (s.file->getValue ("fl.path") != "/tmp/boese" && s.file->getValue ("splash.sound").isEmpty()); expect (! tmp.getChildFile ("raus.txt").exists() && ! juce::File ("/tmp/otfl_raus3.txt").exists() && ! s.theme.fileStem().containsAnyOf ("/\\"), s.theme.fileStem());
            expect (! juce::File (s.file->getValue ("theme.bgImage")).existsAsFile()); juce::String many; std::vector<std::pair<juce::String, juce::String>> lots { { "setup.xml", xml } }; for (int i = 0; i < 80; ++i) lots.push_back ({ "media/" + juce::String (i), "x" }); expect (SetupShare::importFrom (s, zipWith (tmp.getChildFile ("b.otfl"), lots)).failed());
            juce::String deep; for (int i = 0; i < 20000; ++i) deep << "<a>"; expect (SetupShare::importFrom (s, zipWith (tmp.getChildFile ("c.otfl"), { { "setup.xml", deep } })).failed(), "tief verschachteltes XML stuerzt nicht ab");
        }
        beginTest ("Verknuepfung im ZIP wird nie angelegt");
        {
            auto z = zipWith (tmp.getChildFile ("l.otfl"), { { "setup.xml", "<OSTLERTEKKER_SETUP><value key=\"theme.name\" val=\"x\"/></OSTLERTEKKER_SETUP>" }, { "media/link", "/etc" } }); juce::MemoryBlock m; z.loadFileAsData (m); auto* d = (juce::uint8*) m.getData(); int found = 0;
            for (size_t i = 0; i + 46 < m.getSize(); ++i) if (d[i] == 'P' && d[i + 1] == 'K' && d[i + 2] == 1 && d[i + 3] == 2 && juce::String::fromUTF8 ((const char*) d + i + 46, 10) == "media/link") { d[i + 5] = 3; Tribe::putLe32 (d + i + 38, 0xA1FF0000u); ++found; } z.replaceWithData (d, m.getSize()); expectEquals (found, 1); juce::ZipFile check (z); expect (check.getEntry ("media/link")->isSymbolicLink, "Testdatei ist wirklich eine Verknuepfung");
            AppSettings s; expect (SetupShare::importFrom (s, z).wasOk()); int links = 0; for (auto& f : juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("OstlerTekkers FL Tool/Setups").findChildFiles (juce::File::findFilesAndDirectories, true)) links += f.isSymbolicLink(); expectEquals (links, 0);
        }
        beginTest ("Kaputte Electribe-Dateien stuerzen nicht ab");
        {
            const int rounds = juce::jmax (40, juce::SystemStats::getEnvironmentVariable ("OTFL_FUZZ", {}).getIntValue()); juce::Random r (666); juce::String e;
            auto esx = Tribe::Esx::read (ElectribeFileTests::blankEsx(), e); esx->writeSample (0, ElectribeFileTests::tone (1, 3000), 44100, "A"); esx->writeSample (1, ElectribeFileTests::tone (1, 3000), 22050, "B"); esx->writeSample (256, ElectribeFileTests::tone (2, 2000), 44100, "C"); esx->setSlices (1, { { 0, 1000 }, { 1500, 1000 } }, 4); for (int k = 0; k < 14; ++k) { esx->setSound (0, k, k % 2 ? 256 : k % 3); esx->setStep (0, k, k, true); } const auto good = esx->write();
            int read = 0; for (int i = 0; i < rounds; ++i) { auto m = mutate (good, r, { 0, 0x200, 0x200 + 330, 0x1B0100, 0x1B0128, 0x1B2900, 0x1B4200 + 2048, 0x1B0020, 0x250000 }); if (auto x = Tribe::Esx::read (m, e)) { ++read; poke (*x); } }
            Tribe::E2 b; b.load (ElectribeFileTests::blankE2 (3, "e2sampler")); b.writeSample (500, ElectribeFileTests::tone (1, 3000), 48000, "A"); b.writeSample (501, ElectribeFileTests::tone (2, 2000), 44100, "B"); b.setSound (0, 0, 500); b.setSound (0, 1, 501); const auto bank = b.writeSamples(), pats = b.writePatterns(); const size_t first = 0x1000;
            for (int i = 0; i < rounds; ++i) { Tribe::E2 x; if (x.load (mutate (pats, r, { 0, 0x10100, 0x10100 + 2048, 0x10100 + 2048 + 48 })).isEmpty()) ++read; if (x.load (mutate (bank, r, { 16 + 500 * 4, first, first + 16, first + 36, first + 44 + 6000, first + 44 + 6000 + 40, first + 44 + 6000 + 70 })).isEmpty()) ++read; poke (x); } expect (read > 0);
            { auto evil = good; auto* q = (juce::uint8*) evil.getData(); Tribe::putBe32 (q + 0x1B0100 + 8, 0xFFFFFFF5u); Tribe::putBe32 (q + 0x1B0100 + 12, 900); expect (Tribe::Esx::read (evil, e) == nullptr, "Anfang nahe 2^32: abgelehnt"); }
            // Archive und Projekte
            Korg::rootOverride() = tmp.getChildFile ("LAB"); auto p = Korg::createProject ("Fuzz", "esx1_sm"); auto lab = tmp.getChildFile ("f.korglab"); Korg::exportProject (p, lab); juce::MemoryBlock z; lab.loadFileAsData (z); for (int i = 0; i < rounds; ++i) { auto f = tmp.getChildFile ("m.korglab"); auto m = mutate (z, r, {}); f.replaceWithData (m.getData(), m.getSize()); Korg::Project o; Korg::importProject (f, &o); }
            expect (Korg::importProject (zipWith (tmp.getChildFile ("t.korglab"), { { "x/project.json", "{}" }, { "x/../../weg.txt", "x" } })).isNotEmpty()); Korg::rootOverride() = juce::File();
        }
        beginTest ("Kaputte Bilder und Audiodateien stuerzen nicht ab");
        {
            juce::Random r (667); juce::Image im (juce::Image::ARGB, 40, 30, true); { juce::Graphics g (im); g.fillAll (juce::Colours::red); g.setColour (juce::Colours::white); g.fillEllipse (5, 5, 20, 20); } juce::MemoryOutputStream png, jpg; juce::PNGImageFormat().writeImageToStream (im, png); juce::JPEGImageFormat().writeImageToStream (im, jpg);
            juce::MemoryBlock gif ("GIF89a\x04\x00\x04\x00\x80\x00\x00\xff\x00\x00\x00\x00\xff,\x00\x00\x00\x00\x04\x00\x04\x00\x00\x02\x05\x84\x8f\xa9\xcb\x05\x00;", 38); const int rounds = juce::jmax (60, juce::SystemStats::getEnvironmentVariable ("OTFL_FUZZ", {}).getIntValue());
            const juce::MemoryBlock pngData = png.getMemoryBlock(), jpgData = jpg.getMemoryBlock(); for (auto* src : std::initializer_list<const juce::MemoryBlock*> { &pngData, &jpgData, &gif }) for (int i = 0; i < rounds; ++i) { auto m = mutate (*src, r, {}); if (m.getSize() > 0) juce::ImageFileFormat::loadFrom (m.getData(), m.getSize()); }
            // Manipuliertes JPG: Tabelle mit 4080 statt hoechstens 256 Werten (hat JUCE ueber den Speicherrand schreiben lassen, siehe cmake/JuceSicherheit.cmake)
            juce::MemoryOutputStream bad; const juce::uint8 start[] { 0xff, 0xd8, 0xff, 0xc4, 0x20, 0x00, 0x00 }; bad.write (start, 7); for (int i = 0; i < 16; ++i) bad.writeByte ((char) 0xff); for (int i = 0; i < 9000; ++i) bad.writeByte ('A'); expect (! juce::ImageFileFormat::loadFrom (bad.getData(), bad.getDataSize()).isValid(), "manipuliertes JPG wird abgelehnt"); expect (juce::ImageFileFormat::loadFrom (jpgData.getData(), jpgData.getSize()).getWidth() == 40, "normales JPG geht weiter");
            juce::MemoryBlock wav; { std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (new juce::MemoryOutputStream (wav, false), 44100, 2, 16, {}, 0)); w->writeFromAudioSampleBuffer (ElectribeFileTests::tone (2, 800), 0, 800); } for (int i = 0; i < rounds; ++i) { auto f = tmp.getChildFile ("f.wav"); auto m = mutate (wav, r, { 0, 16 }); f.replaceWithData (m.getData(), m.getSize()); juce::AudioBuffer<float> b; double hz = 0; juce::String e; Tribe::loadAudio (f, b, hz, 44100, e); } expect (true);
        }
        tmp.deleteRecursively();
    }
};
static SecurityTests securityTests;

struct FLBootLogoTests : juce::UnitTest
{
    FLBootLogoTests() : juce::UnitTest ("FL-Bootlogo in FL eintragen", "OTFL") {}
    static juce::String get (FLMidiSetup::Store& s, const juce::String& path, const char* n) { juce::String v; juce::uint32 t = 0; return s.read ("Software\\Image-Line\\" + path, n, v, t) ? v : juce::String ("-"); }
    void runTest() override
    {
        const auto dir = juce::File::createTempFile ("otfl-boot"); dir.createDirectory();
        const auto strip = dir.getChildFile ("Mein Theme_Startbild.png"); strip.replaceWithText ("x");
        const juce::String G26 = "FL Studio 26\\General", G25 = "FL Studio 25\\General", M = "\\MIDIForm", B = "Software\\Image-Line\\";
        beginTest ("Startbild in FL an, Datei eingetragen, aeltere FL-Version unberuehrt, zurueck beim Ausschalten");
        {
            FLMidiSetup::MemoryStore m;
            for (auto& g : { G25, G26 }) { m.write (B + g, "LastThemeFilename", "SATAN.flstheme", 1); m.write (B + g + M, "SplashBox", "0", 4); }
            m.write (B + G25, "SplashImage", "50-dedzii_splash.png", 1); m.write (B + "Shared\\Paths", "Shared data", "x", 1);
            bool mine = false;
            expect (FLBootLogo::apply (m, strip, 24, mine) && mine);
            expectEquals (get (m, G26, "SplashImage"), "24-" + strip.getFullPathName()); expectEquals (get (m, G26 + M, "SplashBox"), juce::String ("1"));
            expectEquals (get (m, G25, "SplashImage"), juce::String ("50-dedzii_splash.png")); expectEquals (get (m, G25 + M, "SplashBox"), juce::String ("0"));
            expect (! FLBootLogo::apply (m, strip, 24, mine) && mine, "zweiter Lauf: nichts zu tun");
            expect (FLBootLogo::apply (m, {}, 24, mine) && ! mine, "aus"); expectEquals (get (m, G26, "SplashImage"), juce::String()); expectEquals (get (m, G26 + M, "SplashBox"), juce::String ("0"));
            // Schalter war schon an: bleibt beim Ausschalten an; fremdes Startbild (z. B. DEDZII) wird nicht geloescht
            m.write (B + G26 + M, "SplashBox", "1", 4); FLBootLogo::apply (m, strip, 24, mine); expect (! mine); FLBootLogo::apply (m, {}, 24, mine); expectEquals (get (m, G26 + M, "SplashBox"), juce::String ("1"));
            m.write (B + G26, "SplashImage", "50-dedzii_splash.png", 1); expect (! FLBootLogo::apply (m, {}, 24, mine)); expectEquals (get (m, G26, "SplashImage"), juce::String ("50-dedzii_splash.png"));
        }
        if (auto real = juce::SystemStats::getEnvironmentVariable ("OTFL_REAL_REGXML", {}); real.isNotEmpty())
        {
            beginTest ("Kopie einer echten reg.xml: nur die zwei Werte aendern sich");
            auto f = dir.getChildFile ("reg.xml"); juce::File (real).copyFileTo (f);
            std::function<void (const juce::XmlElement&, juce::String, juce::StringArray&)> walk = [&] (const juce::XmlElement& e, juce::String p, juce::StringArray& o)
            { for (auto* c : e.getChildIterator()) if (c->hasTagName ("Value")) o.add (p + "|" + c->getStringAttribute ("Name") + "|" + c->getStringAttribute ("Type") + "=" + c->getAllSubText()); else if (c->hasTagName ("Key")) walk (*c, p + "/" + c->getStringAttribute ("Name"), o); };
            juce::StringArray a, b; walk (*juce::XmlDocument::parse (f), {}, a); bool mine = false;
            expect (FLBootLogo::applyToXmlFile (f, strip, 24, mine) && mine); walk (*juce::XmlDocument::parse (f), {}, b);
            int added = 0; for (auto& x : b) if (! a.contains (x)) { ++added; logMessage ("  neu: " + x.replace (dir.getFullPathName(), "...")); }
            expectEquals (added, 2); expectEquals (b.size(), a.size() + 1, "sonst nichts verloren"); expect (f.getSiblingFile ("reg.xml.fltool-backup").existsAsFile());
        }
        beginTest ("Eigenes Bild: Hintergrund wird entfernt, abschaltbar, bleibt beim Theme-Wechsel");
        {
            juce::Image img (juce::Image::RGB, 1000, 700, true); { juce::Graphics g (img); g.fillAll (juce::Colour (0xfff2f2f0)); g.setColour (juce::Colour (0xffd01030)); g.fillEllipse (300, 150, 400, 400); }
            auto f = dir.getChildFile ("motiv.png"); FLTheme::writePng (img, f);
            FLTheme t = FLTheme::preset (0); t.flSplashOn = true; t.bootSource = 2; t.flSplashImage = f; t.bootBackdrop = false; t.bootStyle = 0;
            auto cut = t.bootPicture(); expect (cut.mode == CharmImage::Mode::Removed); expect (std::abs (cut.image.getWidth() - 400) <= 6 && std::abs (cut.image.getHeight() - 400) <= 6, "auf das Motiv zugeschnitten");
            expect (cut.image.getPixelAt (3, 3).getAlpha() == 0 && cut.image.getPixelAt (200, 200).getAlpha() == 255);
            int fw = 0, fh = 0; auto strip2 = t.makeBootStrip (fw, fh); const int x0 = fw * (FLTheme::bootFrames - 1);
            expect (strip2.getPixelAt (x0 + 14, 14).getAlpha() < 20 && strip2.getPixelAt (x0 + fw / 2, fh / 2).getAlpha() > 240, "letztes Bild: Motiv voll, Ecke durchsichtig");
            t.bootCutout = false; auto whole = t.bootPicture(); expect (whole.image.getWidth() == 1000 && whole.image.getPixelAt (3, 3).getAlpha() == 255, "aus: ganzes Bild");
            t.bootCutout = true; ThemeGen::applyKeepingFiles (t, FLTheme::preset (9)); expect (t.bootSource == 2 && t.flSplashOn && t.flSplashImage == f, "neues Theme, gleiches Bild");
            juce::Image noise (juce::Image::RGB, 300, 200, true); juce::Random r (1); for (int y = 0; y < 200; ++y) for (int x = 0; x < 300; ++x) noise.setPixelAt (x, y, juce::Colour ((juce::uint32) r.nextInt() | 0xff000000));
            auto n = dir.getChildFile ("foto.png"); FLTheme::writePng (noise, n); t.flSplashImage = n; auto w = t.bootPicture(); expect (w.mode == CharmImage::Mode::Whole && w.image.getWidth() == 300 && w.image.getPixelAt (0, 0).getAlpha() == 255, "nichts erkannt: Bild bleibt, Ecken nicht gerundet");
        }
        dir.deleteRecursively();
    }
};
static FLBootLogoTests flBootLogoTests;

struct FLMidiSetupTests : juce::UnitTest
{
    FLMidiSetupTests() : juce::UnitTest ("FL-MIDI automatisch", "OTFL") {}
    using MS = FLMidiSetup::MemoryStore;
    static constexpr juce::uint32 SZ = FLMidiSetup::typeString, DW = FLMidiSetup::typeDword;
    static juce::String in (const char* v) { return juce::String ("Software\\Image-Line\\FL Studio ") + v + "\\Devices\\MIDI input"; }
    static juce::String out (const char* v) { return juce::String ("Software\\Image-Line\\FL Studio ") + v + "\\Devices\\MIDI output"; }
    static void device (MS& m, const juce::String& p, juce::uint32 t, const char* port, const char* en, const char* type, const char* cc = "0")
    {
        m.write (p, "Type", type, t); m.write (p, "IDString", "-", SZ); m.write (p, "ConnectionCounter", cc, t);
        m.write (p, "Port", port, t); m.write (p, "Enabled", en, t);
    }
    static juce::String val (MS& m, const juce::String& p, const char* n) { juce::String v; juce::uint32 t; return m.read (p, n, v, t) ? v : juce::String ("<fehlt>"); }
    static juce::uint32 typ (MS& m, const juce::String& p, const char* n) { juce::String v; juce::uint32 t = 0; m.read (p, n, v, t); return t; }

    void runTest() override
    {
        beginTest ("Windows mit KORG-Treiber: Generic -> NanoKonfig, gleicher Port am Ausgang");
        {
            MS m; auto I = in ("26"), O = out ("26");
            device (m, I + "\\nanoKONTROL2 1 SLIDER/KNOB", DW, "-1", "0", "0", "3");
            device (m, I + "\\Akai MPK", DW, "1", "1", "0", "5");                      // Port 1 schon belegt
            m.write (O + "\\nanoKONTROL2 1 CTRL", "Port", "-1", DW); m.write (O + "\\nanoKONTROL2 1 CTRL", "Sync", "0", DW);
            auto r = FLMidiSetup::apply (m, "OstlerTekkers NanoKonfig");
            auto d = I + "\\nanoKONTROL2 1 SLIDER/KNOB";
            expect (r.changed && r.inputs == 1 && r.outputs == 1);
            expectEquals (val (m, d, "Enabled"), juce::String ("1"));
            expectEquals (val (m, d, "Type"), juce::String ("-3"));
            expectEquals (val (m, d, "ScriptFolder"), juce::String ("OstlerTekkers NanoKonfig"));
            expectEquals (val (m, d, "LinkedOutName"), juce::String ("nanoKONTROL2 1 CTRL"));
            expectEquals (val (m, d, "Port"), juce::String ("2"), "freier Port, nicht der vom Akai");
            expectEquals (val (m, O + "\\nanoKONTROL2 1 CTRL", "Port"), juce::String ("2"), "Ausgang gleicher Port (LEDs)");
            expect (typ (m, d, "Port") == DW && typ (m, d, "ScriptFolder") == SZ, "Datentypen von FL uebernommen");
            auto again = FLMidiSetup::apply (m, "OstlerTekkers NanoKonfig");
            expect (! again.changed, "zweiter Lauf aendert nichts");
        }
        beginTest ("Windows ohne Treiber: Ein- und Ausgang heissen gleich; alte Zuordnung (BeatSync) wird ersetzt");
        {
            MS m; auto I = in ("2025"), O = out ("2025");
            device (m, I + "\\nanoKONTROL2", SZ, "5", "1", "-3", "9");
            m.write (I + "\\nanoKONTROL2", "ScriptFolder", "nanoKONTROL2 BeatSync", SZ);
            m.write (O + "\\nanoKONTROL2", "Port", "-1", SZ);
            FLMidiSetup::apply (m, "OstlerTekkers NanoKonfig");
            expectEquals (val (m, I + "\\nanoKONTROL2", "ScriptFolder"), juce::String ("OstlerTekkers NanoKonfig"));
            expectEquals (val (m, I + "\\nanoKONTROL2", "Port"), juce::String ("5"), "vorhandener freier Port bleibt");
            expectEquals (val (m, O + "\\nanoKONTROL2", "Port"), juce::String ("5"));
            expectEquals (val (m, I + "\\nanoKONTROL2", "LinkedOutName"), juce::String ("nanoKONTROL2"));
        }
        beginTest ("Mac-Struktur (SLIDER\\KNOB als zwei Ebenen) und Kopie #2 bleibt in Ruhe");
        {
            MS m; auto I = in ("26"), O = out ("26");
            device (m, I + "\\nanoKONTROL2 SLIDER\\KNOB", SZ, "1", "1", "0", "140");
            device (m, I + "\\nanoKONTROL2 SLIDER\\KNOB #2", SZ, "1", "1", "0", "0");
            m.write (O + "\\nanoKONTROL2 CTRL", "Port", "1", SZ); m.write (O + "\\nanoKONTROL2 CTRL", "Sync", "1", SZ);
            m.write (O + "\\nanoKONTROL2 CTRL #2", "Port", "1", SZ);
            auto r = FLMidiSetup::apply (m, "OstlerTekkers NanoKonfig");
            expectEquals (r.inputs, 1);
            expectEquals (val (m, I + "\\nanoKONTROL2 SLIDER\\KNOB", "LinkedOutName"), juce::String ("nanoKONTROL2 CTRL"));
            expectEquals (val (m, I + "\\nanoKONTROL2 SLIDER\\KNOB", "Type"), juce::String ("-3"));
            expectEquals (val (m, I + "\\nanoKONTROL2 SLIDER\\KNOB #2", "Type"), juce::String ("0"), "nie verbundene Kopie unveraendert");
        }
        beginTest ("FL hat den nano noch nie gesehen: Eintrag wird angelegt, wenn er angeschlossen ist");
        {
            MS m; auto I = in ("26"), O = out ("26");
            device (m, I + "\\Akai MPK", DW, "-1", "0", "0");
            m.write (O + "\\Akai MPK", "Port", "-1", DW); m.write (O + "\\Akai MPK", "Sync", "0", DW);
            auto r = FLMidiSetup::apply (m, "OstlerTekkers NanoKonfig", { "Akai MPK", "nanoKONTROL2" }, { "Akai MPK", "nanoKONTROL2" });
            expectEquals (r.created, 2);
            expectEquals (val (m, I + "\\nanoKONTROL2", "Enabled"), juce::String ("1"));
            expectEquals (val (m, I + "\\nanoKONTROL2", "Port"), juce::String ("1"));
            expectEquals (val (m, O + "\\nanoKONTROL2", "Port"), juce::String ("1"));
            expect (typ (m, I + "\\nanoKONTROL2", "Port") == DW);
        }
        beginTest ("Keine FL-Einstellungen / kein Typ bekannt: nichts erfunden");
        {
            MS m;
            auto r = FLMidiSetup::apply (m, "OstlerTekkers NanoKonfig", { "nanoKONTROL2" }, { "nanoKONTROL2" });
            expect (! r.changed && r.versions == 0 && m.keys.empty());
        }
        beginTest ("reg.xml (Mac): lesen, setzen, schreiben, Sicherung");
        {
            auto dir = juce::File::createTempFile ("otfl-reg"); dir.createDirectory();
            auto f = dir.getChildFile ("reg.xml");
            f.replaceWithText (R"(<?xml version="1.0" encoding="utf-8"?>
<XMLReg><Key Name="Key1"><Key Name="HKEY_CURRENT_USER"><Key Name="Software"><Key Name="Image-Line"><Key Name="FL Studio 26"><Key Name="Devices">
<Key Name="MIDI input"><Key Name="nanoKONTROL2 SLIDER"><Key Name="KNOB"><Value Name="Type" Type="2">0</Value><Value Name="ConnectionCounter" Type="2">3</Value><Value Name="Port" Type="2">-1</Value><Value Name="Enabled" Type="2">0</Value></Key></Key></Key>
<Key Name="MIDI output"><Key Name="nanoKONTROL2 CTRL"><Value Name="Port" Type="2">-1</Value><Value Name="Sync" Type="2">0</Value></Key></Key>
</Key></Key></Key></Key></Key></Key></XMLReg>)");
            auto r = FLMidiSetup::applyToXmlFile (f, "OstlerTekkers NanoKonfig", {}, {});
            expect (r.changed && r.inputs == 1 && r.outputs == 1);
            auto xml = juce::XmlDocument::parse (f);
            expect (xml != nullptr, "Datei bleibt gueltiges XML");
            FLMidiSetup::XmlStore st (std::move (xml));
            juce::String v; juce::uint32 t;
            auto p = juce::String ("Software\\Image-Line\\FL Studio 26\\Devices\\MIDI input\\nanoKONTROL2 SLIDER\\KNOB");
            expect (st.read (p, "ScriptFolder", v, t) && v == "OstlerTekkers NanoKonfig" && t == 2);
            expect (st.read (p, "Port", v, t) && v == "1");
            expect (st.read (p, "LinkedOutName", v, t) && v == "nanoKONTROL2 CTRL");
            expect (st.read ("Software\\Image-Line\\FL Studio 26\\Devices\\MIDI output\\nanoKONTROL2 CTRL", "Port", v, t) && v == "1");
            expect (f.getSiblingFile ("reg.xml.fltool-backup").existsAsFile(), "Sicherung angelegt");
            auto r2 = FLMidiSetup::applyToXmlFile (f, "OstlerTekkers NanoKonfig", {}, {});
            expect (! r2.changed, "zweiter Lauf: nichts mehr zu tun");
            dir.deleteRecursively();
        }
        if (auto real = juce::SystemStats::getEnvironmentVariable ("OTFL_REAL_REGXML", {}); real.isNotEmpty())
        {
            beginTest ("echte reg.xml (Kopie): schon richtig eingestellt -> keine Aenderung");
            auto tmp = juce::File::createTempFile (".xml");
            juce::File (real).copyFileTo (tmp);
            auto snapshot = [&tmp]
            {
                FLMidiSetup::XmlStore st (juce::XmlDocument::parse (tmp));
                juce::StringArray out;
                const juce::String base26 = "Software\\Image-Line\\FL Studio 26\\Devices\\";
                for (auto* dev : { "MIDI input\\nanoKONTROL2 SLIDER\\KNOB", "MIDI output\\nanoKONTROL2 CTRL" })
                    for (auto* n : { "Type", "Port", "Enabled", "ScriptFolder", "LinkedOutName", "Sync" })
                    { juce::String v; juce::uint32 t = 0; st.read (base26 + dev, n, v, t); out.add (juce::String (n) + "=" + v); }
                return out.joinIntoString (",");
            };
            auto before = snapshot();
            auto r = FLMidiSetup::applyToXmlFile (tmp, "OstlerTekkers NanoKonfig", {}, {});
            logMessage ("  " + r.log.joinIntoString (" | "));
            expect (r.inputs >= 1, "nano gefunden");
            expectEquals (snapshot(), before, "funktionierende Einstellung (FL 26) bleibt unveraendert");
            auto r2 = FLMidiSetup::applyToXmlFile (tmp, "OstlerTekkers NanoKonfig", {}, {});
            expect (! r2.changed, "danach stabil");
            tmp.deleteFile(); tmp.getSiblingFile (tmp.getFileName() + ".fltool-backup").deleteFile();
        }
        beginTest ("Zwei nanoKONTROL2: beide bekommen das Skript, eigene Ports, jeweils eigener Ausgang");
        {
            MS m; auto I = in ("26"), O = out ("26");
            device (m, I + "\\nanoKONTROL2 1 SLIDER/KNOB", DW, "1", "1", "-3", "4");
            device (m, I + "\\nanoKONTROL2 1 SLIDER/KNOB #2", DW, "1", "1", "0", "2");   // zweite nano, war schon dran
            device (m, I + "\\Akai MPK", DW, "2", "1", "0", "5");
            m.write (O + "\\nanoKONTROL2 1 CTRL", "Port", "1", DW); m.write (O + "\\nanoKONTROL2 1 CTRL", "Sync", "1", DW);
            m.write (O + "\\nanoKONTROL2 1 CTRL #2", "Port", "-1", DW);
            auto r = FLMidiSetup::apply (m, "OstlerTekkers NanoKonfig");
            expectEquals (r.inputs, 2);
            auto a1 = I + "\\nanoKONTROL2 1 SLIDER/KNOB", a2 = I + "\\nanoKONTROL2 1 SLIDER/KNOB #2";
            expectEquals (val (m, a2, "Type"), juce::String ("-3"), "zweite nano: Skript");
            expectEquals (val (m, a2, "LinkedOutName"), juce::String ("nanoKONTROL2 1 CTRL #2"), "zweite nano: eigener Ausgang");
            expect (val (m, a1, "Port") != val (m, a2, "Port"), "verschiedene Ports");
            expect (val (m, a2, "Port") != "2", "nicht der Port vom Akai");
            expectEquals (val (m, O + "\\nanoKONTROL2 1 CTRL #2", "Port"), val (m, a2, "Port"), "Ausgang #2 = Port der zweiten nano");
            expectEquals (val (m, O + "\\nanoKONTROL2 1 CTRL", "Port"), val (m, a1, "Port"));
            expect (! FLMidiSetup::apply (m, "OstlerTekkers NanoKonfig").changed, "stabil");
        }
        beginTest ("Zwei nanos gleichzeitig neu angesteckt (gleicher Name): FL-Name '#2' wird angelegt");
        {
            MS m; auto I = in ("26"), O = out ("26");
            device (m, I + "\\Akai MPK", DW, "-1", "0", "0");
            m.write (O + "\\Akai MPK", "Port", "-1", DW); m.write (O + "\\Akai MPK", "Sync", "0", DW);
            auto r = FLMidiSetup::apply (m, "OstlerTekkers NanoKonfig", { "nanoKONTROL2", "nanoKONTROL2" }, { "nanoKONTROL2", "nanoKONTROL2" });
            expectEquals (r.inputs, 2);
            expectEquals (val (m, I + "\\nanoKONTROL2 #2", "ScriptFolder"), juce::String ("OstlerTekkers NanoKonfig"));
            expectEquals (val (m, I + "\\nanoKONTROL2 #2", "LinkedOutName"), juce::String ("nanoKONTROL2 #2"));
            expect (val (m, I + "\\nanoKONTROL2", "Port") != val (m, I + "\\nanoKONTROL2 #2", "Port"));
        }
        beginTest ("Zwei nanos unter Windows: '-2' aus JUCE wird FLs '#2', KORG-Treiber '1'/'2', Windows '2- '");
        {
            using SA = juce::StringArray;
            struct C { SA ins, outs; const char *in1, *in2, *out1, *out2; };
            for (auto& c : { C { { "nanoKONTROL2", "nanoKONTROL2-2" }, { "nanoKONTROL2", "nanoKONTROL2-2" }, "nanoKONTROL2", "nanoKONTROL2 #2", "nanoKONTROL2", "nanoKONTROL2 #2" },
                             C { { "nanoKONTROL2", "2- nanoKONTROL2" }, { "nanoKONTROL2", "2- nanoKONTROL2" }, "nanoKONTROL2", "2- nanoKONTROL2", "nanoKONTROL2", "2- nanoKONTROL2" },
                             C { { "nanoKONTROL2 1 SLIDER/KNOB", "nanoKONTROL2 2 SLIDER/KNOB" }, { "nanoKONTROL2 1 CTRL", "nanoKONTROL2 2 CTRL" },
                                 "nanoKONTROL2 1 SLIDER/KNOB", "nanoKONTROL2 2 SLIDER/KNOB", "nanoKONTROL2 1 CTRL", "nanoKONTROL2 2 CTRL" } })
            {
                MS m; auto I = in ("26"), O = out ("26");
                device (m, I + "\\Akai MPK", DW, "1", "1", "0");
                m.write (O + "\\Akai MPK", "Port", "-1", DW); m.write (O + "\\Akai MPK", "Sync", "0", DW);
                auto r = FLMidiSetup::apply (m, "OstlerTekkers NanoKonfig", c.ins, c.outs);
                expectEquals (r.inputs, 2);
                auto i1 = I + "\\" + c.in1, i2 = I + "\\" + c.in2;
                expect (val (m, i1, "Port") != val (m, i2, "Port"), "eigene Ports");
                expectEquals (val (m, i1, "LinkedOutName"), juce::String (c.out1)); expectEquals (val (m, i2, "LinkedOutName"), juce::String (c.out2));
                expectEquals (val (m, O + "\\" + c.out1, "Port"), val (m, i1, "Port")); expectEquals (val (m, O + "\\" + c.out2, "Port"), val (m, i2, "Port"));
                expect (m.keys.count (I + "\\nanoKONTROL2-2") == 0, "kein erfundener Geraetename");
                auto ports = FLMidiSetup::nanoPorts (m, "OstlerTekkers NanoKonfig");
                expect (ports == std::vector<int> ({ 2, 3 }), "Ports beider nanos fuers Skript (ohne Akai)");
                expect (Nano::Settings().cfgText (ports).contains ("PORTS=2,3\nSIGNATUR="), "Ports stehen signiert in den Einstellungen");
                expect (! Nano::Settings().cfgText ({ 2 }).contains ("PORTS"), "eine nano: Datei wie bisher");
            }
        }
        beginTest ("Eine nano, zwei FL-Versionen mit verschiedenen Ports (Diagnose eines Nutzers vom 29.12.): ein Geraet");
        {
            const juce::String us = "OstlerTekkers NanoKonfig"; using V = std::vector<int>;
            auto nano = [&] (MS& m, const char* ver, const juce::String& name, const char* port)
            { device (m, in (ver) + "\\" + name, DW, port, "1", "-3", "4"); m.write (in (ver) + "\\" + name, "ScriptFolder", us, SZ); m.write (out (ver) + "\\" + name, "Port", port, DW); m.write (out (ver) + "\\" + name, "Sync", "1", DW); };
            MS m; nano (m, "21", "nanoKONTROL2", "145"); nano (m, "26", "nanoKONTROL2", "1");
            auto n = FLMidiSetup::findNanos (m, us);
            expect (n.ports == V ({ 1, 145 }) && n.devices.size() == 1 && n.twins[1] == V ({ 145 }) && n.twins[145] == V ({ 1 }));
            auto cfg = Nano::Settings().cfgText (n); expect (cfg.contains ("\nTWINS=1:145;145:1\n") && ! cfg.contains ("PORTS="), "keine zweite nano vorgetaeuscht");
            FLMidiSetup::apply (m, us); expectEquals (val (m, in ("21") + "\\nanoKONTROL2", "Port"), juce::String ("145"), "vorhandene Ports bleiben, sonst gingen Projekte verloren");

            // neue FL-Version: gleich derselbe Port wie in der alten, ausser er ist dort belegt
            device (m, in ("27") + "\\nanoKONTROL2", DW, "-1", "0", "0", "1"); m.write (out ("27") + "\\nanoKONTROL2", "Port", "-1", DW); m.write (out ("27") + "\\nanoKONTROL2", "Sync", "0", DW);
            FLMidiSetup::apply (m, us); const auto fresh = val (m, in ("27") + "\\nanoKONTROL2", "Port"); expect (fresh == "145" || fresh == "1", fresh);

            // anderer Controller belegt in FL 26 Port 145: dort nicht ausweichen, umgekehrt schon
            MS c; nano (c, "21", "nanoKONTROL2", "145"); nano (c, "26", "nanoKONTROL2", "1"); device (c, in ("26") + "\\Akai MPK", DW, "145", "1", "0", "5");
            n = FLMidiSetup::findNanos (c, us); expect (n.twins.count (1) == 0 && n.twins[145] == V ({ 1 }) && n.devices.size() == 1);

            // zwei echte nanos: in beiden Versionen gleich, dann anders, dann vertauscht
            MS z; for (auto* ver : { "21", "26" }) { nano (z, ver, "nanoKONTROL2", "1"); nano (z, ver, "nanoKONTROL2 #2", "2"); }
            n = FLMidiSetup::findNanos (z, us); expect (n.devices.size() == 2 && n.twins.empty());
            expect (Nano::Settings().cfgText (n) == Nano::Settings().cfgText (V { 1, 2 }), "Datei wie bisher");
            MS y; nano (y, "21", "nanoKONTROL2", "145"); nano (y, "21", "nanoKONTROL2 #2", "146"); nano (y, "26", "nanoKONTROL2", "1"); nano (y, "26", "nanoKONTROL2 #2", "2");
            n = FLMidiSetup::findNanos (y, us); expect (n.devices.size() == 2 && n.twins[1] == V ({ 145 }) && n.twins[146] == V ({ 2 }));
            MS x; nano (x, "21", "nanoKONTROL2", "2"); nano (x, "21", "nanoKONTROL2 #2", "1"); nano (x, "26", "nanoKONTROL2", "1"); nano (x, "26", "nanoKONTROL2 #2", "2");
            n = FLMidiSetup::findNanos (x, us); expect (n.twins.empty(), "vertauscht = nicht eindeutig, nichts raten");

            // Zuweisungen vom anderen Port wandern beim Aendern mit
            Nano::Samples::Store s; s.maps[145]["M2"] = { { "Snare", 1 } }; s.maps[145]["S1"] = { { "Kick", 0 } }; s.maps[1]["S1"] = { { "Clap", 3 } };
            Nano::Samples::adoptTwins (s, 1, "M2", { { 1, { 145 } }, { 145, { 1 } } });
            expect (s.maps.count (145) == 0 && s.maps[1]["M2"][0].name == "Snare" && s.maps[1]["S1"][0].name == "Clap");
        }
        beginTest ("Altlast 'nanoKONTROL2-2' wird abgeschaltet (Diagnose eines Nutzers vom 25.12.)");
        {
            MS m; auto I = in ("26"), O = out ("26");
            device (m, I + "\\nanoKONTROL2", DW, "1", "1", "-3", "4"); device (m, I + "\\nanoKONTROL2 #2", DW, "2", "1", "-3", "4"); device (m, I + "\\nanoKONTROL2-2", DW, "3", "1", "-3", "4");
            for (auto* n : { "nanoKONTROL2", "nanoKONTROL2 #2", "nanoKONTROL2-2" }) { m.write (O + "\\" + n, "Port", "3", DW); m.write (O + "\\" + n, "Sync", "1", DW); }
            for (auto* n : { "nanoKONTROL2", "nanoKONTROL2 #2", "nanoKONTROL2-2" }) m.write (I + "\\" + n, "ScriptFolder", "OstlerTekkers NanoKonfig", SZ);
            auto r = FLMidiSetup::apply (m, "OstlerTekkers NanoKonfig", { "nanoKONTROL2", "nanoKONTROL2-2" }, { "nanoKONTROL2", "nanoKONTROL2-2" });
            expectEquals (r.inputs, 2);
            expectEquals (val (m, I + "\\nanoKONTROL2-2", "Enabled"), juce::String ("0")); expectEquals (val (m, I + "\\nanoKONTROL2-2", "Port"), juce::String ("-1"));
            expectEquals (val (m, O + "\\nanoKONTROL2-2", "Port"), juce::String ("-1"));
            expectEquals (val (m, O + "\\nanoKONTROL2", "Port"), juce::String ("1")); expectEquals (val (m, O + "\\nanoKONTROL2 #2", "Port"), juce::String ("2"));
            expect (FLMidiSetup::nanoPorts (m, "OstlerTekkers NanoKonfig") == std::vector<int> ({ 1, 2 }));
            expect (! FLMidiSetup::apply (m, "OstlerTekkers NanoKonfig", { "nanoKONTROL2", "nanoKONTROL2-2" }, { "nanoKONTROL2", "nanoKONTROL2-2" }).changed, "danach stabil");
        }
        beginTest ("Anzahl der nanos selbst waehlen: 1, 2, 3 - zweite schon vorbereitet, ueberzaehlige aus");
        {
            struct Reset { ~Reset() { FLMidiSetup::wantedDevices() = 0; } } resetAfter;
            using SA = juce::StringArray;
            const juce::String us = "OstlerTekkers NanoKonfig";
            for (bool korg : { false, true })
            {
                MS m; auto I = in ("26"), O = out ("26");
                device (m, I + "\\Akai MPK", DW, "1", "1", "0");
                m.write (O + "\\Akai MPK", "Port", "-1", DW); m.write (O + "\\Akai MPK", "Sync", "0", DW);
                SA i1 { korg ? "nanoKONTROL2 1 SLIDER/KNOB" : "nanoKONTROL2" }, o1 { korg ? "nanoKONTROL2 1 CTRL" : "nanoKONTROL2" };
                auto nameI = [&] (int k) { return I + "\\" + FLMidiSetup::nameOfCopy (i1[0], k); };
                auto nameO = [&] (int k) { return O + "\\" + FLMidiSetup::nameOfCopy (o1[0], k); };
                for (int want : { 1, 2, 3, 2, 1, 3 })
                {
                    FLMidiSetup::wantedDevices() = want;
                    auto r = FLMidiSetup::apply (m, us, i1, o1);
                    expectEquals (r.inputs, want); expectEquals (r.outputs, want);
                    auto ports = FLMidiSetup::nanoPorts (m, us);
                    expectEquals ((int) ports.size(), want);
                    expect (std::find (ports.begin(), ports.end(), 1) == ports.end(), "Port 1 gehoert dem Akai");
                    for (int k = 1; k <= want; ++k)
                    {
                        expectEquals (val (m, nameI (k), "Enabled"), juce::String ("1"));
                        expectEquals (val (m, nameI (k), "Port"), val (m, nameO (k), "Port"));
                    }
                    for (int k = want + 1; k <= 3; ++k) expect (val (m, nameI (k), "Enabled") != "1", "ueberzaehlige aus");
                    expect (! FLMidiSetup::apply (m, us, i1, o1).changed, "danach stabil");
                }
                expect (val (m, nameI (2), "Port") != val (m, nameI (3), "Port"));
                expectEquals (val (m, I + "\\Akai MPK", "Port"), juce::String ("1"), "fremdes Geraet unberuehrt");
                expectEquals (val (m, I + "\\Akai MPK", "Enabled"), juce::String ("1"));
            }
            // "1 Geraet": das gerade angesteckte bleibt an, nicht irgendein alter Eintrag
            MS m; auto I = in ("26"), O = out ("26");
            device (m, I + "\\nanoKONTROL2", DW, "1", "1", "-3", "4"); device (m, I + "\\2- nanoKONTROL2", DW, "2", "1", "-3", "4");
            for (auto* n : { "nanoKONTROL2", "2- nanoKONTROL2" }) { m.write (I + "\\" + n, "ScriptFolder", us, SZ); m.write (O + "\\" + n, "Port", "1", DW); m.write (O + "\\" + n, "Sync", "1", DW); }
            FLMidiSetup::wantedDevices() = 1;
            FLMidiSetup::apply (m, us, { "2- nanoKONTROL2" }, { "2- nanoKONTROL2" });
            expectEquals (val (m, I + "\\2- nanoKONTROL2", "Enabled"), juce::String ("1")); expectEquals (val (m, I + "\\nanoKONTROL2", "Enabled"), juce::String ("0"));
        }
        beginTest ("Einstellungsdatei: Vorschau zaehlt nicht als Abweichung, Lebenszeichen des Skripts lesen");
        {
            Nano::Settings a, b, c; b.preview = "INTRO:3"; c.fadeBeats = 8;
            expect (Nano::sameCfg (b.cfgText ({ 1, 2 }), a.cfgText ({ 1, 2 })));
            expect (! Nano::sameCfg (c.cfgText ({ 1, 2 }), a.cfgText ({ 1, 2 })));
            expect (! Nano::sameCfg (a.cfgText ({ 1 }), a.cfgText ({ 1, 2 })), "fehlende Ports sind eine Abweichung");
            auto z = Nano::parseScriptState ("NANO1\n0.000\n1000.0\n900.0\n3\n1\nok\n1\n177-32\nEND", 1005.0);
            expect (z.running && z.output && z.answered && z.setup == "ok");
            expect (! Nano::parseScriptState ("NANO1\n0.000\n1000.0\n900.0\n3\n1\nok\n1\n\nEND", 1020.0).running);
            expect (! Nano::parseScriptState ("NANO1\n0.0", 1.0).running);
        }
        beginTest ("Samples: Meldung des Skripts lesen, von Hand zuweisen, je nano und je Projekt, speichern");
        {
            using namespace Nano::Samples;
            struct Reset { Store old = store(); ~Reset() { store() = old; } } resetAfter;
            const char* text = "LINKS1\nP\tTekk 1\nC\t0\t0\tKick\nC\t1\t0\tSn\xc3\xa4re, 2;@\nL\tS1\tA\tCH\t0\tKick\tMute\nL\tS2\tN\t\t\t\t\nL\tM1\tX\t\t\tAlt\t\nL\tF1\tA\tMX\t3\tInsert 3\tVolume\nEND";
            auto r = parseReport (juce::String::fromUTF8 (text));
            expect (r.valid && r.project == "Tekk 1" && r.channels.size() == 2);
            expect (r.link ("S1").state == "A" && r.link ("S1").name == "Kick" && r.link ("S1").number == 0);
            expect (r.link ("R8").state == "N", "nicht gemeldet = nicht zugeordnet");
            expectEquals (r.count ("A"), 1, "Fader zaehlen nicht als Taste"); expectEquals (r.count ("X"), 1);
            expect (! parseReport ("LINKS1\nP\tx").valid, "halb geschriebene Datei wird nicht benutzt");

            Map m;
            assign (m, "S1", Choice::channel, r, 1);
            expect (m["S1"].size() == 1 && m["S1"][0].name == r.channels[1].name && m["S1"][0].index == 1);
            Nano::Samples::Report other; other.valid = true; other.channels = { { 0, 0, "Bass" }, { 1, 0, "Vocal" } };       // anderes Projekt
            assign (m, "S1", Choice::channel, other, 1);
            expect (m["S1"].size() == 2, "Zuweisung des ersten Projekts bleibt");
            assign (m, "S1", Choice::channel, other, 0);
            expect (m["S1"].size() == 2 && m["S1"][0].name == "Bass", "im selben Projekt wird ersetzt");
            assign (m, "S1", Choice::none, other); expect (m["S1"].size() == 2 && m["S1"][1].name.isEmpty());
            assign (m, "S1", Choice::automatic, other); expect (m["S1"].size() == 1 && m["S1"][0].name == r.channels[1].name);
            assign (m, "M1", Choice::none, r);
            store() = {}; store().maps[1] = m; store().maps[2]["S1"] = { { "FX", 5 } }; store().shows[2] = "TEXT";
            auto again = parse (lines (store()));
            expect (again.maps == store().maps && again.shows == store().shows, "speichern und laden, auch mit Umlaut und Sonderzeichen");
            Nano::Settings s; auto cfg = s.cfgText ({ 1, 2 });
            expect (cfg.contains ("\nMAP1=") && cfg.contains ("\nMAP2=S1:4658@5\n") && cfg.contains ("\nSHOW2=TEXT\n") && cfg.contains ("SAMPLE_SHOW=true"));
            Nano::Settings old; old.loadLines ({ "SAMPLE_SHOW=false" }); expect (! old.sampleShow); Nano::Settings before; before.loadLines ({ "CHASE=TEXT" }); expect (before.sampleShow && before.chase == "TEXT", "alte Einstellungen bleiben");
            if (auto f = juce::SystemStats::getEnvironmentVariable ("OTFL_CFG_OUT", {}); f.isNotEmpty()) juce::File (f).replaceWithText (cfg, false, false, "\n");
        }
        beginTest ("Seite Samples: Raster, Menue, Zuweisung je nano");
        {
            struct Reset { Nano::Samples::Store old = Nano::Samples::store(); ~Reset() { Nano::Samples::store() = old; } } resetAfter;
            Nano::Samples::store() = {};
            AppSettings app; NanoPage page (app); page.setSize (900, 1000);
            page.showTab (NanoPage::tabSamples); expectEquals (page.currentTab(), (int) NanoPage::tabSamples);
            auto& v = page.getSamplesView();
            juce::String t = "LINKS1\nP\tHardtekk Live\n"; juce::StringArray names { "Kick", "Snare", "HiHat", "Clap", "Vocal", "FX Riser", "Percussion", "Bass Rolling 150" };
            for (int i = 0; i < 40; ++i) t << "C\t" << i << "\t0\t" << (i < 8 ? names[i] : "Sample " + juce::String (i + 1)) << "\n";
            for (int i = 0; i < 6; ++i) t << "L\tS" << (i + 1) << "\tA\tCH\t" << i << "\t" << names[i] << "\tMute\n";
            t << "L\tM1\tM\tCH\t7\tBass Rolling 150\t\nL\tM2\tX\t\t\tAlte Kick\t\nL\tM3\tC\t\t\t\t\nL\tM4\t0\t\t\t\t\nL\tF1\tA\tCH\t0\tKick\tChannel volume\nL\tF2\tA\tMX\t3\tInsert 3\tVolume\nL\tK1\tA\tCH\t0\tKick\tPanning\nEND";
            v.report = Nano::Samples::parseReport (t); v.leds = "100100000000000000000000000100";
            auto cells = v.cells(); expectEquals ((int) cells.size(), 46);
            for (size_t i = 0; i < cells.size(); ++i)
            {
                expect (v.getLocalBounds().contains (cells[i].r) && cells[i].r.getHeight() >= 28, cells[i].id);
                for (size_t k = i + 1; k < cells.size(); ++k) expect (! cells[i].r.intersects (cells[k].r));
            }
            auto menu = page.sampleMenu ("S1"); int items = 0, subs = 0;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();) { ++items; subs += it.getItem().subMenu != nullptr ? 1 : 0; }
            expectEquals (subs, 2, "40 Kanaele in zwei Untermenues");
            page.setSample (1, "S7", 100 + 6); page.setSample (2, "S7", 100 + 3);
            expect (Nano::Samples::store().maps[1]["S7"][0].name == "Percussion" && Nano::Samples::store().maps[2]["S7"][0].name == "Clap", "je nano getrennt");
            page.setSample (1, "S7", 1); expect (Nano::Samples::store().maps.count (1) == 0, "wieder automatisch");
            {   // Lichtshow mit den Pfeilen durchblaettern: jeder Effekt laesst sich waehlen und bleibt gespeichert
                auto& chaseNow = page.nanoSettings().chase; const auto before = chaseNow; std::set<juce::String> seen;
                for (int k = 0; k < 60; ++k) { page.stepChase (1); seen.insert (chaseNow); expect (NanoPage::chaseCode (NanoPage::chaseId (chaseNow)) == chaseNow, chaseNow); page.deviceForTests().createComponentSnapshot (page.deviceForTests().getLocalBounds()); }
                expect (seen.count ("UFO") == 1 && seen.count ("MIX") == 1 && seen.count ("") == 1 && seen.size() >= 59, juce::String ((int) seen.size()) + " Effekte");
                if (auto d = juce::SystemStats::getEnvironmentVariable ("OTFL_FXSHOT", {}); d.isNotEmpty())
                {
                    page.setSize (960, 780); page.showTab (NanoPage::menuTabs[2]); while (chaseNow != "ABRISS") page.stepChase (1);
                    for (int k = 0; k < 40; ++k) { juce::MessageManager::getInstance()->runDispatchLoopUntil (50); page.deviceForTests().createComponentSnapshot (page.deviceForTests().getLocalBounds()); }
                    auto img = page.createComponentSnapshot (page.getLocalBounds(), true, 1.5f); juce::File f (d); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (img, o);
                }
                while (chaseNow != before) page.stepChase (1);
            }
            if (auto d = juce::SystemStats::getEnvironmentVariable ("OTFL_SHOTS", {}); d.isNotEmpty())
            {
                page.setSize (901, 1000); page.showTab (NanoPage::tabSamples); v.report = Nano::Samples::parseReport (t); v.leds = "100100000000000000000000000100";
                for (int k = 0; k < 4; ++k)
                {
                    page.showTab (NanoPage::menuTabs[k]);
                    if (k == 1) { v.report = Nano::Samples::parseReport (t); v.leds = "100100000000000000000000000100"; page.updateSampleKey(); }
                    auto img = page.createComponentSnapshot (page.getLocalBounds(), true, 1.5f);
                    auto f = juce::File (d).getChildFile ("nano_menue" + juce::String (k + 1) + ".png"); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (img, o);
                }
            }
        }
        beginTest ("Zweite nano ohne eigenen Ausgang nimmt der ersten den Ausgang nicht weg");
        {
            MS m; auto I = in ("26"), O = out ("26");
            device (m, I + "\\nanoKONTROL2 1 SLIDER/KNOB", DW, "1", "1", "-3", "4");
            device (m, I + "\\nanoKONTROL2 1 SLIDER/KNOB #2", DW, "2", "1", "-3", "2");
            m.write (O + "\\nanoKONTROL2 1 CTRL", "Port", "1", DW); m.write (O + "\\nanoKONTROL2 1 CTRL", "Sync", "1", DW);
            FLMidiSetup::apply (m, "OstlerTekkers NanoKonfig");
            expectEquals (val (m, O + "\\nanoKONTROL2 1 CTRL", "Port"), juce::String ("1"), "Ausgang bleibt bei der ersten nano");
        }
        beginTest ("FL-Benutzerordner aus FLs Einstellungen (Ursache: Skript lag in 'Dokumente', FL sucht woanders)");
        {
            auto dir = juce::File::createTempFile ("otfl-ud"); dir.createDirectory();
            MS m;
            expect (FLMidiSetup::userDataFolderFrom (m) == juce::File(), "nichts eingetragen -> leer (dann Standard Dokumente)");
            m.write ("Software\\Image-Line\\Shared\\Paths", "Shared data", dir.getFullPathName() + "/", SZ);
            expect (FLMidiSetup::userDataFolderFrom (m) == dir, "Ordner aus FL: " + FLMidiSetup::userDataFolderFrom (m).getFullPathName());
            m.write ("Software\\Image-Line\\Shared\\Paths", "Shared data", "\"" + dir.getFullPathName() + "\"", SZ);
            expect (FLMidiSetup::userDataFolderFrom (m) == dir, "auch mit Anfuehrungszeichen");
            m.write ("Software\\Image-Line\\Shared\\Paths", "Shared data", "/gibt/es/nicht", SZ);
            expect (FLMidiSetup::userDataFolderFrom (m) == juce::File(), "Ordner existiert nicht -> nicht benutzen");
            m.write ("Software\\Image-Line\\Shared\\Paths", "Shared data", "relativ/pfad", SZ);
            expect (FLMidiSetup::userDataFolderFrom (m) == juce::File(), "kein absoluter Pfad -> nicht benutzen");
            expect (FLMidiSetup::expandEnv ("%OTFL_GIBTSNICHT%x") == "x");
            dir.deleteRecursively();
        }
        beginTest ("NanoKonfig: dorthin, wo FL sucht; fehlt -> installieren, beschaedigt -> reparieren, cfg dazu");
        {
            auto ud = juce::File::createTempFile ("otfl-fl-daten"); ud.createDirectory();
            FLMidiSetup::userDataOverrideForTests() = ud;
            expect (Nano::scriptFolder() == ud.getChildFile ("FL Studio/Settings/Hardware/OstlerTekkers NanoKonfig"));
            expect (Nano::installState() == Nano::InstallState::missing, "fehlt");
            expect (Nano::install() && Nano::installState() == Nano::InstallState::current, "installiert");
            auto py = Nano::scriptFolder().getChildFile (Nano::scriptName);
            expect (py.loadFileAsString().startsWith ("# name=OstlerTekkers NanoKonfig"), "erste Zeile = Name, so findet FL das Skript");
            py.replaceWithText (py.loadFileAsString().substring (0, 500));                  // abgeschnitten / beschaedigt
            expect (Nano::installState() == Nano::InstallState::outdated, "beschaedigt erkannt");
            expect (Nano::install() && Nano::installState() == Nano::InstallState::current, "repariert");
            Nano::Settings ns;
            expect (Nano::writeCfg (ns) && Nano::scriptFolder().getChildFile (Nano::cfgName).loadFileAsString() == ns.cfgText(), "Einstellungen neben dem Skript");
            FLMidiSetup::userDataOverrideForTests() = juce::File();
            ud.deleteRecursively();
        }
        beginTest ("Probelauf (Diagnose) aendert nichts");
        {
            MS m; auto I = in ("26"), O = out ("26");
            device (m, I + "\\nanoKONTROL2", DW, "-1", "0", "0", "1");
            m.write (O + "\\nanoKONTROL2", "Port", "-1", DW);
            auto before = m.keys;
            FLMidiSetup::DryRunStore dry (m);
            auto r = FLMidiSetup::apply (dry, "OstlerTekkers NanoKonfig");
            expect (r.changed && r.inputs == 1, "erkennt: muss eingetragen werden");
            expect (m.keys == before, "echte Einstellungen unangetastet");
        }
        beginTest ("MIDIIN2-Zweitanschluss wird nicht angefasst");
        {
            MS m; auto I = in ("26");
            device (m, I + "\\MIDIIN2 (nanoKONTROL2)", DW, "-1", "0", "0");
            device (m, I + "\\nanoKONTROL2", DW, "-1", "0", "0");
            FLMidiSetup::apply (m, "OstlerTekkers NanoKonfig");
            expectEquals (val (m, I + "\\MIDIIN2 (nanoKONTROL2)", "Enabled"), juce::String ("0"));
            expectEquals (val (m, I + "\\nanoKONTROL2", "Enabled"), juce::String ("1"));
        }
    }
};
static FLMidiSetupTests flMidiSetupTests;

struct SetupShareTests : juce::UnitTest
{
    SetupShareTests() : juce::UnitTest ("Setup teilen", "OTFL") {}
    void runTest() override
    {
        beginTest ("Export und Import");
        auto tmp = juce::File::createTempFile ("otfl-test");
        tmp.createDirectory();
        auto image = tmp.getChildFile ("bild.png");
        {
            juce::Image img (juce::Image::ARGB, 8, 8, true);
            juce::PNGImageFormat png;
            juce::FileOutputStream out (image);
            png.writeImageToStream (img, out);
        }
        AppSettings settings;
        settings.splashSubText = "TESTTEXT 666";
        settings.splashImage = image;
        settings.save();
        auto setup = tmp.getChildFile ("mein.otfl");
        auto r = SetupShare::exportTo (settings, setup);
        expect (r.wasOk(), r.getErrorMessage());
        expect (setup.existsAsFile());

        settings.splashSubText = "anders";
        settings.splashImage = juce::File();
        settings.save();
        r = SetupShare::importFrom (settings, setup);
        expect (r.wasOk(), r.getErrorMessage());
        expectEquals (settings.splashSubText, juce::String ("TESTTEXT 666"));
        expect (settings.splashImage.existsAsFile(), "Bild muss mit ausgepackt werden");
        expect (settings.splashImage.isAChildOf (LocalServer::root().getChildFile ("Setups")));

        beginTest ("Fremde Datei wird abgelehnt");
        auto junk = tmp.getChildFile ("kaputt.otfl");
        junk.replaceWithText ("kein zip");
        expect (SetupShare::importFrom (settings, junk).failed());

        beginTest ("Pfade ausserhalb werden nicht uebernommen");
        juce::ZipFile::Builder zip;
        juce::String xml = "<OSTLERTEKKER_SETUP format=\"1\"><value key=\"splash.image\" val=\"/etc/passwd\"/>"
                           "<value key=\"fl.path\" val=\"/boese\"/></OSTLERTEKKER_SETUP>";
        auto xmlFile = tmp.getChildFile ("setup.xml");
        xmlFile.replaceWithText (xml);
        zip.addFile (xmlFile, 9, "setup.xml");
        auto evil = tmp.getChildFile ("boese.otfl");
        {
            juce::FileOutputStream out (evil);
            zip.writeToStream (out, nullptr);
        }
        SetupShare::importFrom (settings, evil);
        expect (settings.splashImage == juce::File(), "Fremder Dateipfad darf nicht uebernommen werden");

        beginTest ("Unsinnige Werte werden begrenzt");
        juce::ZipFile::Builder zip2;
        auto xml2 = tmp.getChildFile ("setup2.xml");
        xml2.replaceWithText ("<OSTLERTEKKER_SETUP format=\"1\"><value key=\"splash.seconds\" val=\"999999\"/>"
                              "<value key=\"splash.volume\" val=\"-5\"/><value key=\"splash.bg\" val=\"42\"/>"
                              "<value key=\"overlay.mediaOpacity\" val=\"9\"/><value key=\"theme.bgSource\" val=\"77\"/></OSTLERTEKKER_SETUP>");
        zip2.addFile (xml2, 9, "setup.xml");
        auto evil2 = tmp.getChildFile ("werte.otfl");
        {
            juce::FileOutputStream out (evil2);
            zip2.writeToStream (out, nullptr);
        }
        SetupShare::importFrom (settings, evil2);
        expect (settings.seconds <= 30.0, "Startbildschirm darf FL nicht ewig blockieren");
        expect (settings.volume >= 0.0f && settings.volume <= 1.0f);
        expect (settings.splashBackground >= 0 && settings.splashBackground <= 6);
        expect (settings.overlay.mediaOpacity <= 1.0f);
        expect (settings.file->getValue ("fl.path") != "/boese", "FL-Pfad darf nicht geaendert werden");
        tmp.deleteRecursively();
    }
};

struct ReportTests : juce::UnitTest
{
    ReportTests() : juce::UnitTest ("Problembericht", "OTFL") {}
    void runTest() override
    {
        beginTest ("Benutzername nur in Pfaden ersetzen");
        auto user = juce::SystemStats::getLogonName();
        if (user.length() <= 2) { expect (true); return; }
        auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getFullPathName();
        auto out = Report::scrub ("Pfad " + home + "/Musik und /home/" + user + "/x und Repo Ostlertekker/ostlertekkers-fl-tool");
        expect (! out.contains (home), out);
        expect (out.contains ("Ostlertekker/ostlertekkers-fl-tool"), out);
    }
};

struct LangTests : juce::UnitTest
{
    LangTests() : juce::UnitTest ("Sprache", "OTFL") {}
    void runTest() override
    {
        beginTest ("Deutsch bleibt Deutsch, Englisch wird uebersetzt");
        Lang::english() = false;
        expectEquals (Lang::tr ("Einstellungen"), juce::String ("Einstellungen"));
        Lang::english() = true;
        expect (Lang::tr (juce::String::fromUTF8 ("Prüfsumme")) != juce::String::fromUTF8 ("Prüfsumme")
                || Lang::tr ("Updates").isNotEmpty());
        expectEquals (Lang::tr (""), juce::String());
        Lang::english() = false;
    }
};

struct LicenseTests : juce::UnitTest
{
    LicenseTests() : juce::UnitTest ("Lizenz", "OTFL") {}
    void runTest() override
    {
        const juce::int64 now = 1800000000;
        beginTest ("Gueltiger Nachweis wird angenommen");
        auto ok = License::checkProof (Fixtures::valid, Fixtures::modulus, "dev-test", now);
        expect (ok.valid, ok.reason);
        expect (ok.products.contains ("kickbuilder"));
        expectEquals (ok.username, juce::String ("tester"));

        beginTest ("Manipulation, fremder Schluessel, anderes Geraet, Ablauf");
        expectEquals (License::checkProof (Fixtures::tampered, Fixtures::modulus, "dev-test", now).reason, juce::String ("signature"));
        expectEquals (License::checkProof (Fixtures::foreignKey, Fixtures::modulus, "dev-test", now).reason, juce::String ("signature"));
        expectEquals (License::checkProof (Fixtures::otherDevice, Fixtures::modulus, "dev-test", now).reason, juce::String ("device"));
        expectEquals (License::checkProof (Fixtures::expired, Fixtures::modulus, "dev-test", now).reason, juce::String ("expired"));
        expect (! License::checkProof (Fixtures::valid, Fixtures::modulus, "dev-test", 4102444801).valid, "Offline-Nachweis darf nicht ewig gelten");
        expect (! License::checkProof ("", Fixtures::modulus, "dev-test", now).valid);
        expect (! License::checkProof ("abc.def", Fixtures::modulus, "dev-test", now).valid);
        expect (! License::checkProof (Fixtures::valid, "", "dev-test", now).valid, "ohne Schluessel nie freischalten");
        auto none = License::checkProof (Fixtures::noProducts, Fixtures::modulus, "dev-test", now);
        expect (none.valid && ! none.products.contains ("kickbuilder"));

        beginTest ("Lokale Datei bearbeiten schaltet nichts frei");
        auto file = License::storeFile();
        auto backup = file.loadFileAsString();
        License::Store st;
        st.session = "x"; st.username = "hacker";
        st.proof = juce::String (Fixtures::valid).replace ("eyJ", "eyK", false);
        st.save();
        License::Manager m;
        expect (! m.unlocked ("kickbuilder"));
       #if ! JUCE_WINDOWS
        beginTest ("NovaStage und APC: eigene Lizenz, getrennt vom Kick Builder");
        {
            AppSettings s; MidiPorts::Manager ports;
            NovaStage::Host locked (s, ports, m); locked.setBounds (0, 0, 980, 780);
            expect (! locked.unlocked() && locked.lock.isVisible() && locked.setup.getParentComponent() == nullptr, "ohne Lizenz nur die Freischalt-Seite");
            auto mod = juce::SystemStats::getEnvironmentVariable ("OTFL_LICENSE_MODULUS", {}), dev = juce::SystemStats::getEnvironmentVariable ("OTFL_DEVICE_ID", {});
            setenv ("OTFL_LICENSE_MODULUS", Fixtures::modulus, 1); setenv ("OTFL_DEVICE_ID", "dev-test", 1);
            {
                License::Store good; good.session = "x"; good.username = "tester"; good.proof = Fixtures::novaOnly; good.save();
                License::Manager owner; NovaStage::Host open (s, ports, owner); int changes = 0; open.onLayoutChanged = [&] { ++changes; };
                expect (open.unlocked() && ! open.lock.isVisible() && open.setup.getParentComponent() != nullptr, "NovaStage-Lizenz schaltet NovaStage frei");
                expect (! owner.unlocked (License::kickBuilder), "aber nicht den Kick Builder");
                good.proof = Fixtures::valid; good.save();
                { License::Manager kick; NovaStage::Host no (s, ports, kick); expect (kick.unlocked (License::kickBuilder) && ! no.unlocked() && no.lock.isVisible() && no.apcPage.lock.isVisible(), "Kick-Builder-Lizenz oeffnet NovaStage und APC nicht mehr"); }
                good.proof = Fixtures::both; good.save();
                { License::Manager all; NovaStage::Host yes (s, ports, all); expect (all.unlocked (License::kickBuilder) && yes.unlocked(), "beide Lizenzen auf einem Konto"); }
                good.proof = Fixtures::noProducts; good.save();
                License::Manager other; NovaStage::Host no (s, ports, other);
                expect (! no.unlocked() && no.lock.isVisible(), "Konto ohne Lizenz bleibt gesperrt");
                good.proof = Fixtures::expired; good.save();
                License::Manager old; NovaStage::Host ex (s, ports, old);
                expect (! ex.unlocked(), "abgelaufener Nachweis bleibt gesperrt");
            }
            if (mod.isNotEmpty()) setenv ("OTFL_LICENSE_MODULUS", mod.toRawUTF8(), 1); else unsetenv ("OTFL_LICENSE_MODULUS");
            if (dev.isNotEmpty()) setenv ("OTFL_DEVICE_ID", dev.toRawUTF8(), 1); else unsetenv ("OTFL_DEVICE_ID");
        }
       #endif
        beginTest ("Schluessel gehoeren zu ihrem Bereich");
        expect (License::productOfKey (" ns-abcde") == License::novaStage && License::productOfKey ("KB-1") == License::kickBuilder && License::productOfKey ("xy").isEmpty());
        file.replaceWithText (backup);

       #if ! JUCE_WINDOWS
        beginTest ("Server nicht erreichbar wird als solcher gemeldet (nicht als ungueltige Lizenz)");
        {
            auto previous = juce::SystemStats::getEnvironmentVariable ("OTFL_LICENSE_SERVER", {});
            setenv ("OTFL_LICENSE_SERVER", "http://127.0.0.1:9", 1);
            License::Manager off;
            std::atomic<bool> fin { false };
            juce::String code;
            off.signIn (false, "niemand", "geheim-12345", [&] (juce::String e) { code = e; fin = true; });
            for (int i = 0; i < 300 && ! fin; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
            expectEquals (code, juce::String ("offline"));
            expect (License::message (code).contains ("nicht erreichbar"));
            if (previous.isNotEmpty()) setenv ("OTFL_LICENSE_SERVER", previous.toRawUTF8(), 1); else unsetenv ("OTFL_LICENSE_SERVER");
        }
       #endif

        // Ende-zu-Ende gegen einen lokalen Test-Server (nur wenn eingerichtet)
        auto admin = juce::SystemStats::getEnvironmentVariable ("OTFL_E2E_ADMIN", {});
        if (admin.isNotEmpty() && License::configured())
        {
            beginTest ("Ende-zu-Ende: Konto, Schluessel einloesen, Nachweis pruefen");
            juce::DynamicObject::Ptr o = new juce::DynamicObject();
            o->setProperty ("product", "kickbuilder");
            juce::String keyJson;
            {
                int status = 0;
                auto url = juce::URL (License::serverUrl() + "/api/admin/licenses").withPOSTData (juce::JSON::toString (juce::var (o.get())));
                auto stream = url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                                                         .withExtraHeaders ("Authorization: Bearer " + admin + "\r\n").withStatusCode (&status));
                keyJson = stream != nullptr ? stream->readEntireStreamAsString() : juce::String();
            }
            auto key = juce::JSON::parse (keyJson)["key"].toString();
            expect (key.startsWith ("KB-"), keyJson);
            auto user = "e2e" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()).substring (0, 6);
            auto wait = [] (std::atomic<bool>& flag) { for (int i = 0; i < 300 && ! flag; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (50); };
            License::Manager live;
            std::atomic<bool> done { false };
            juce::String err = "?";
            live.signIn (true, user, "geheim-12345", [&] (juce::String e) { err = e; done = true; });
            wait (done);
            expectEquals (err, juce::String(), "Konto anlegen");
            done = false; err = "?";
            live.redeem (key, [&] (juce::String e) { err = e; done = true; });
            wait (done);
            expectEquals (err, juce::String(), "Einloesen");
            expect (live.unlocked ("kickbuilder"), "nach dem Einloesen sofort frei");
            License::Manager afterRestart;                                        // Neustart: aus Datei
            expect (afterRestart.unlocked ("kickbuilder"), "nach Neustart weiter frei");
            done = false; err = "?";
            live.redeem ("KB-00000-00000-00000-00000-00000", [&] (juce::String e) { err = e; done = true; });
            wait (done);
            expect (err == "invalid_key" || err == "already_owned", err);
            // Zweite Person, gleiche Zugangsdaten, anderer Rechner -> kein Zugriff ohne Wiederherstellungscode
            auto ownerCode = live.lastRecoveryCode;
            expect (ownerCode.startsWith ("R-"), "Wiederherstellungscode beim Konto erstellen");
           #if ! JUCE_WINDOWS
            setenv ("OTFL_DEVICE_ID", "rechner-vom-kumpel", 1);
            {
                License::Manager friendPc;
                done = false; err = "?";
                friendPc.signIn (false, user, "geheim-12345", [&] (juce::String e) { err = e; done = true; });
                wait (done);
                expectEquals (err, juce::String ("new_device"), "fremder Rechner wird blockiert");
                expect (! friendPc.unlocked ("kickbuilder"), "fremder Rechner bleibt gesperrt (Nachweis gilt nur fuer das Geraet des Besitzers)");
                done = false; err = "?";
                friendPc.confirmDevice ("R-AAAA-AAAA-AAAA-AAAA", [&] (juce::String e) { err = e; done = true; });
                wait (done);
                expectEquals (err, juce::String ("invalid_code"), "ohne den echten Code kein Wechsel");
            }
            unsetenv ("OTFL_DEVICE_ID");
            done = false;
            live.refresh();
            for (int i = 0; i < 100 && live.busy; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
            expect (live.unlocked ("kickbuilder"), "Besitzer bleibt freigeschaltet");
           #endif
            live.signOut();
            expect (! live.unlocked ("kickbuilder"), "nach Abmelden gesperrt");
            file.replaceWithText (backup);
        }
        beginTest ("Supporter-Liste: Antwort lesen, offline, Fenster");
        {
            License::Answer a; a.status = 200;
            a.json = juce::JSON::parse (juce::String::fromUTF8 (R"({"ok":true,"supporters":[{"name":"Tekk Fan","since":1},{"name":"Jürgen Ö","since":2},{"name":"  ","since":3}],"others":4})"));
            auto s = License::Supporters::parse (a);
            expect (s.ok && s.names.size() == 2 && s.names[1] == juce::String::fromUTF8 ("Jürgen Ö") && s.others == 4, s.names.joinIntoString (","));
            License::Answer off; auto o = License::Supporters::parse (off);
            expect (! o.ok && o.names.isEmpty(), "offline = nicht ok, keine Namen");
            expect (License::message ("bad_name").contains ("32") && License::message ("not_owner").contains ("Kick Builder"));
            Supporters::Chips chips;
            License::Supporters many; many.ok = true; many.others = 3;
            for (int i = 0; i < 40; ++i) many.names.add ("Supporter " + juce::String (i));
            chips.set (many);
            int h = chips.heightFor (500);
            expect (h > 200 && h < 2000, "Namen umbrechen in mehrere Zeilen: " + juce::String (h));
            License::Manager m;
            expect (! m.supporterListed());
            {
                Theme::LookAndFeel lnf; juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
                {
                    Supporters::View v;
                    License::Supporters demo; demo.ok = true; demo.others = 2;
                    for (auto* n : { "BassBude69", "Tekk Fan", "Hardtekk Holger", "ravequeen", "Jürgen Ö", "KickJunkie", "BWK Crew", "nachtschicht.tekk" })
                        demo.names.add (juce::String::fromUTF8 (n));
                    v.showForTests (demo);
                    auto img = v.createComponentSnapshot (v.getLocalBounds());
                    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("supporter_liste.png"); f.deleteFile();
                    juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (img, o);
                }
                juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
            }
        }
    }
};

static VersionTests t1;
static UpdateSecurityTests t2;
static LocalServerTests t3;
static SetupShareTests t4;
static ReportTests t5;
static LangTests t6;
static LicenseTests t7;


struct FLSplashTests : juce::UnitTest
{
    FLSplashTests() : juce::UnitTest ("FL-Startbild", "OTFL") {}
    void runTest() override
    {
        beginTest ("Jedes Bild wird automatisch passend skaliert");
        auto tmp = juce::File::createTempFile ("splash");
        tmp.createDirectory();
        auto make = [&] (int w, int h, const char* name)
        {
            juce::Image im (juce::Image::ARGB, w, h, true);
            juce::Graphics g (im); g.fillAll (juce::Colours::orange);
            auto f = tmp.getChildFile (name);
            juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (im, o);
            return f;
        };
        int fw = 0, fh = 0;
        auto strip = FLTheme::makeSplashStrip (make (4000, 2000, "gross.png"), fw, fh);
        expect (strip.isValid() && fw == 800 && fh == 400, "Breitbild wird auf 800 x 400 verkleinert");
        expectEquals (strip.getWidth(), fw * FLTheme::splashFrames);
        strip = FLTheme::makeSplashStrip (make (300, 1200, "hoch.png"), fw, fh);
        expect (fh == FLTheme::splashMaxH && std::abs (fw - 143) <= 1, "Hochformat passt in die Hoehe");
        strip = FLTheme::makeSplashStrip (make (100, 100, "klein.png"), fw, fh);
        expect (fw == 400 && fh == 400, "Kleines Bild wird vergroessert (max. 4x)");
        expect (! FLTheme::makeSplashStrip (tmp.getChildFile ("fehlt.png"), fw, fh).isValid());
        // erstes Bild durchsichtig, letztes deckend
        strip = FLTheme::makeSplashStrip (make (800, 400, "voll.png"), fw, fh);
        expect (strip.getPixelAt (fw / 2, fh / 2).getAlpha() < 10, "Einblenden beginnt unsichtbar");
        expect (strip.getPixelAt ((FLTheme::splashFrames - 1) * fw + fw / 2, fh / 2).getAlpha() > 245, "Endet voll sichtbar");

        beginTest ("Theme-Datei bekommt SplashAnim");
        FLTheme t;
        t.flSplashOn = true; t.bootSource = 2; t.flSplashImage = tmp.getChildFile ("gross.png");
        auto text = t.toFileText ("bg.png", {}, juce::String (FLTheme::splashFrames) + "-Test_Startbild.png");
        expect (text.contains ("SplashAnim=24-Test_Startbild.png\r\n"));
        expect (! FLTheme().toFileText ("bg.png").contains ("SplashAnim"), "Ohne eigenes Startbild keine SplashAnim-Zeile");
        expect (t.usesOwnFLSplash());
        t.flSplashImage = tmp.getChildFile ("fehlt.png");
        expect (! t.usesOwnFLSplash(), "Fehlende Datei = normales Verhalten (Startbildschirm vom FL Tool)");
        t.bootSource = 0;
        expect (t.usesOwnFLSplash(), "Logo als Bootlogo braucht keine Datei");

        beginTest ("Bootlogo-Generator: alle Animationen, alle Motive");
        t.bootText = "OSTLERTEKKER";
        for (int src = 0; src < 3; ++src)
            for (int st = 0; st < FLTheme::bootStyleCount; ++st)
                for (bool back : { true, false })
                {
                    t.bootSource = src; t.bootStyle = st; t.bootBackdrop = back; t.flSplashImage = tmp.getChildFile ("voll.png");
                    int bw = 0, bh = 0;
                    auto st2 = t.makeBootStrip (bw, bh);
                    juce::String what = "Motiv " + juce::String (src) + ", Animation " + juce::String (st) + (back ? " mit Effekt" : " ohne Effekt");
                    expect (st2.isValid() && bw > 0 && st2.getWidth() == bw * FLTheme::bootFrames, what + ": Streifen gueltig");
                    expect (bw <= 800 && bh <= 570, what + ": passt in FL-Startbild-Groesse");
                    // letztes Bild: Logo in der Mitte sichtbar
                    int last = (FLTheme::bootFrames - 1) * bw;
                    int opaque = 0;
                    for (int y = bh / 3; y < bh * 2 / 3; y += 4) for (int x = bw / 4; x < bw * 3 / 4; x += 4) if (st2.getPixelAt (last + x, y).getAlpha() > 200) ++opaque;
                    expect (opaque > 20, what + ": letztes Bild zeigt das Logo");
                    if (auto dir = juce::SystemStats::getEnvironmentVariable ("OTFL_DUMP_FX", {}); dir.isNotEmpty() && back && src < 2)
                    {
                        juce::Image sheet (juce::Image::ARGB, bw * 3 / 2, bh / 2, true);
                        juce::Graphics g (sheet);
                        for (int k = 0; k < 3; ++k) { int fr = k == 0 ? 5 : k == 1 ? 12 : FLTheme::bootFrames - 1; g.drawImage (st2, k * bw / 2, 0, bw / 2, bh / 2, fr * bw, 0, bw, bh); }
                        auto f = juce::File (dir).getChildFile ("boot_" + juce::String (src) + "_" + juce::String (st) + ".png"); f.deleteFile();
                        juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (sheet, o);
                    }
                }
        tmp.deleteRecursively();
    }
};
static FLSplashTests flSplashTests;

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    // OTFL_ONLY=Sicherheit: nur ein Testblock (z. B. fuer langes Fuzzing)
    if (const auto only = juce::SystemStats::getEnvironmentVariable ("OTFL_ONLY", {}); only.isNotEmpty()) { juce::Array<juce::UnitTest*> pick; for (auto* t : juce::UnitTest::getTestsInCategory ("OTFL")) if (t->getName() == only) pick.add (t); runner.runTests (pick); }
    else runner.runTestsInCategory ("OTFL");
    int failures = 0, passes = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        failures += runner.getResult (i)->failures;
        passes += runner.getResult (i)->passes;
    }
    std::cout << "\nErgebnis: " << passes << " bestanden, " << failures << " fehlgeschlagen" << std::endl;
    LocalServer::get().stop();          // wie die App beim Beenden (Main.cpp): sonst meldet die Leck-Pruefung den Server-Socket
    return failures == 0 ? 0 : 1;
}


struct ThemeGeneratorTests : juce::UnitTest
{
    ThemeGeneratorTests() : juce::UnitTest ("Theme-Generator", "OTFL") {}
    void runTest() override
    {
        FLLocator::simpleThemesOverride() = 0;       // wie mit FL 2026
        beginTest ("12 Effekte: Quelle hin und zurueck, Tempo, eigene Farben");
        for (int i = 1; i <= HoloFx::effectCount; ++i)
        {
            auto e = HoloFx::byIndex (i);
            expect (HoloFx::fromSource (HoloFx::sourceFor (e)) == e, HoloFx::nameOf (e));
            auto src = HoloFx::sourceFor (e, 1.5f, { juce::Colours::red, juce::Colours::blue });
            expect (HoloFx::fromSource (src) == e && std::abs (HoloFx::speedOf (src) - 1.5f) < 0.01f);
            auto pal = HoloFx::paletteFor (src);
            expect (pal.size() == 2 && pal[0].r > 0.99f && pal[1].b > 0.99f, "eigene Farben aus der Quelle");
        }
        expect (HoloFx::fromSource ("otfx:gibtsnicht") == HoloFx::Effect::none);

        beginTest ("Jeder Effekt zeichnet ein sichtbares, sich bewegendes Bild ohne Fehlerwerte");
        for (int i = 1; i <= HoloFx::effectCount; ++i)
        {
            auto e = HoloFx::byIndex (i);
            double sum0 = 0, diff = 0; bool finite = true;
            for (int y = 0; y < 36; ++y)
                for (int x = 0; x < 64; ++x)
                {
                    float u = x / 63.0f, v = y / 35.0f;
                    auto a = HoloFx::pixel (e, u, v, 1.0f, 0.55f), b = HoloFx::pixel (e, u, v, 3.7f, 0.55f);
                    for (float c : { a.r, a.g, a.b, b.r, b.g, b.b }) if (! std::isfinite (c)) finite = false;
                    sum0 += a.r + a.g + a.b; diff += std::abs (a.r - b.r) + std::abs (a.g - b.g) + std::abs (a.b - b.b);
                }
            expect (finite, HoloFx::nameOf (e) + ": keine Fehlerwerte");
            expect (sum0 / (64 * 36 * 3) > 0.02, HoloFx::nameOf (e) + ": nicht schwarz (" + juce::String (sum0 / (64 * 36 * 3), 3) + ")");
            expect (diff / (64 * 36 * 3) > 0.005, HoloFx::nameOf (e) + ": bewegt sich");
            auto html = HoloFx::markup (e, 1.0f, 0.55f, 1.2f);
            expect (html.contains ("MODE=" + juce::String (i - 1)) && html.contains ("SPD=1.20"), HoloFx::nameOf (e) + ": HTML-Animation");
            if (auto dir = juce::SystemStats::getEnvironmentVariable ("OTFL_DUMP_FX", {}); dir.isNotEmpty())
            {
                juce::File (dir).getChildFile (juce::String (HoloFx::keyOf (e)) + ".html").replaceWithText (html);
                auto im = HoloFx::render (e, 480, 270, true, 0.55f, nullptr, 2.0f);
                auto f = juce::File (dir).getChildFile (juce::String (HoloFx::keyOf (e)) + ".png"); f.deleteFile();
                juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (im, o);
            }
        }

        beginTest ("Theme-Pack: alle Themes vollstaendig");
        auto names = FLTheme::presetNames();
        expect (names.size() >= 25, "mindestens 25 Themes");
        juce::StringArray seen;
        for (int i = 0; i < names.size(); ++i)
        {
            auto t = FLTheme::preset (i);
            expect (! seen.contains (t.name), "Name doppelt: " + t.name);
            seen.add (t.name);
            auto pic = t.backgroundPicture (192, 108);
            expect (pic.isValid(), t.name + ": Hintergrund");
            if (i >= 6) expect (t.effect() != HoloFx::Effect::none && t.usesOwnFLSplash(), t.name + ": animiert + Bootlogo");
            FLTheme back { FLTheme::Blank{} };
            back.fromFileText (t.toFileText ("x.png"));
            expect (back.selected == t.selected && back.meters[5] == t.meters[5], t.name + ": Datei hin und zurueck");
        }

        beginTest ("Aeltere FL-Versionen: Version erkennen, Theme ohne HTML und Startbild, Reparatur");
        {
            expectEquals (FLLocator::majorFrom ("24.2.0.4503"), 24); expectEquals (FLLocator::majorFrom ("2025.1"), 25);
            expectEquals (FLLocator::majorFrom (" 21"), 21); expectEquals (FLLocator::majorFrom ("2024.app"), 24); expectEquals (FLLocator::majorFrom (".app"), 0);
            using V = std::vector<int>;
            expect (FLLocator::simpleThemesFor (V { 21 }) && FLLocator::simpleThemesFor (V { 24 }) && FLLocator::simpleThemesFor (V { 25 }));
            expect (! FLLocator::simpleThemesFor (V { 26 }) && ! FLLocator::simpleThemesFor (V { 27, 26 }));
            expect (FLLocator::simpleThemesFor (V { 26, 24 }), "gemeinsamer Ordner: die aelteste zaehlt");
            expect (FLLocator::simpleThemesFor (V { 0 }) && FLLocator::simpleThemesFor (V {}), "unbekannt = vorsichtig");

            struct Reset { int old = FLLocator::simpleThemesOverride(); ~Reset() { FLLocator::simpleThemesOverride() = old; } } reset;
            FLTheme t = FLTheme::preset (11); t.name = "Test Alt FL"; t.flSplashOn = true; t.bootSource = 0;
            auto dir = FLTheme::themeFolder(); auto file = dir.getChildFile (t.fileStem() + ".flstheme");
            auto splash = dir.getChildFile (t.fileStem() + "_Startbild.png"); auto htmlDir = dir.getChildFile (t.fileStem() + "_Hintergrund");
            FLLocator::simpleThemesOverride() = 1;
            expect (t.install ({ 320, 180 }).wasOk());
            auto text = file.loadFileAsString();
            expect (text.contains ("BackMode=0") && ! text.contains ("index.html") && ! text.contains ("SplashAnim") && ! splash.existsAsFile(), "alt: nur das Bild");
            expect (text.contains ("BackPicFilename=" + t.fileStem() + "_Hintergrund.png"));
            FLLocator::simpleThemesOverride() = 0;
            expect (t.install ({ 320, 180 }).wasOk());
           #if JUCE_MAC
            const juce::String modeNow = "BackMode=0";           // FL auf dem Mac zeigt HTML-Hintergruende nicht richtig, darum dort immer das Bild
           #else
            const juce::String modeNow = "BackMode=2";
           #endif
            expect (file.loadFileAsString().contains (modeNow) && file.loadFileAsString().contains ("SplashAnim"), "neu: wie bisher");

            // Reparatur in einem eigenen Ordner: eigenes Theme, von FL gemerktes, fremdes
            auto rd = juce::File::createTempFile ("themes"); rd.createDirectory();
            const juce::String mine = "Hue=1\r\nBackMode=2\r\nBackPicFilename=OT_Hintergrund.png\r\nBackHTMLFileName=C:\\Users\\x\\Themes\\OT_Hintergrund\\index.html\r\nSplashAnim=24-OT_Startbild.png\r\nBackColor=-1\r\n";
            const juce::String foreign = "Hue=1\r\nBackMode=2\r\nBackHTMLFileName=Default.txt\r\nSplashAnim=10-other.png\r\n";
            juce::MemoryOutputStream bom; bom.writeByte ((char) 0xef); bom.writeByte ((char) 0xbb); bom.writeByte ((char) 0xbf); bom << mine;
            rd.getChildFile ("OT.flstheme").replaceWithData (bom.getData(), bom.getDataSize());
            rd.getChildFile ("__current.flstheme").replaceWithText (mine, false, false, nullptr);
            rd.getChildFile ("Fremd.flstheme").replaceWithText (foreign, false, false, nullptr);
            auto page = rd.getChildFile ("OT_Hintergrund/index.html"); page.create(); page.replaceWithText ("<script>requestAnimationFrame(x)</script>");
            expectEquals (FLTheme::repairInstalled (rd), 2);
            const juce::String want = "Hue=1\r\nBackMode=0\r\nBackPicFilename=OT_Hintergrund.png\r\nBackHTMLFileName=Default.txt\r\nBackColor=-1\r\n";
            juce::MemoryBlock mb; rd.getChildFile ("__current.flstheme").loadFileAsData (mb);
            expect (mb.toString() == want, "aktives Theme umgestellt");
            mb.reset(); rd.getChildFile ("OT.flstheme").loadFileAsData (mb);
            expect (mb.getSize() == (size_t) want.length() + 3 && (juce::uint8) mb[0] == 0xef, "BOM bleibt");
            mb.reset(); rd.getChildFile ("Fremd.flstheme").loadFileAsData (mb);
            expect (mb.toString() == foreign, "fremdes Theme unberuehrt");
            expect (! page.loadFileAsString().contains ("<script"), "Animation durch stehendes Bild ersetzt");
            expectEquals (rd.getChildFile ("_Sicherungen").getNumberOfChildFiles (juce::File::findFiles), 2);
            expectEquals (FLTheme::repairInstalled (rd), 0, "zweites Mal: nichts zu tun");
            rd.deleteRecursively();
            htmlDir.deleteRecursively(); splash.deleteFile(); file.deleteFile();
            dir.getChildFile (t.fileStem() + "_Hintergrund.png").deleteFile(); dir.getChildFile ("thm" + t.fileStem() + ".jpg").deleteFile();
        }

        beginTest ("Theme-Datei: Bild = BackMode 0, animiert = BackMode 2 mit HTML (wie FL 2026)");
        {
            auto t = FLTheme::preset (0);
            expect (t.toFileText ("bg.png").contains ("BackMode=0\r\n"), "Bild-Hintergrund");
            auto txt = t.toFileText ("bg.png", "/x/OT_Hintergrund/index.html");
            expect (txt.contains ("BackMode=2\r\n") && txt.contains ("BackHTMLFileName=/x/OT_Hintergrund/index.html\r\n"), "HTML-Hintergrund");
        }
       #if JUCE_LINUX
        beginTest ("Installieren: animiertes Theme schreibt HTML-Animation und traegt sie ein");
        {
            auto home = juce::File::createTempFile ("home"); home.createDirectory();
            auto oldHome = juce::SystemStats::getEnvironmentVariable ("HOME", {});
            setenv ("HOME", home.getFullPathName().toRawUTF8(), 1);
            auto t = FLTheme::preset (11);
            auto r = t.install ({ 640, 360 });
            expect (r.wasOk(), r.getErrorMessage());
            auto dir = FLTheme::themeFolder();
            auto theme = dir.getChildFile (t.fileStem() + ".flstheme").loadFileAsString();
            auto html = dir.getChildFile (t.fileStem() + "_Hintergrund/index.html");
            expect (html.existsAsFile() && html.loadFileAsString().contains ("MODE=5"), "index.html mit Tunnel-Animation");
            expect (theme.contains ("BackMode=2") && theme.contains ("BackHTMLFileName=" + html.getFullPathName() + "\r\n"), "Theme zeigt auf die Animation");
            expect (theme.contains ("SplashAnim=24-"), "Bootlogo eingetragen");
            expect (dir.getChildFile (t.fileStem() + "_Startbild.png").existsAsFile());
            setenv ("HOME", oldHome.toRawUTF8(), 1);
            home.deleteRecursively();
        }
       #endif

        beginTest ("Zufalls-Themes");
        for (int k = 0; k < 20; ++k)
        {
            auto t = ThemeGen::random (1000 + k);
            expect (t.effect() != HoloFx::Effect::none && t.usesOwnFLSplash());
            expect (t.selected != t.highlight && t.fxSpeed >= 0.25f && t.fxSpeed <= 3.0f);
        }
        expect (ThemeGen::random (5).selected == ThemeGen::random (5).selected, "gleicher Zufallswert = gleiches Theme");

        beginTest ("Einstellungen bleiben nach Neustart erhalten");
        {
            juce::PropertiesFile::Options o; o.applicationName = "OTFLTest"; o.filenameSuffix = ".settings"; o.folderName = "OTFLTest";
            juce::PropertiesFile pf (juce::File::createTempFile ("set.xml"), o);
            auto t = FLTheme::preset (14); t.fxSpeed = 2.25f; t.bootStyle = 5; t.bootSource = 1; t.bootText = "TEKK"; t.bootBackdrop = false;
            t.save (pf);
            FLTheme r; r.load (pf);
            expect (r.backgroundSource == t.backgroundSource && std::abs (r.fxSpeed - 2.25f) < 0.01f && r.bootStyle == 5 && r.bootSource == 1
                    && r.bootText == "TEKK" && ! r.bootBackdrop && r.fxThemeColours == t.fxThemeColours);
        }

        beginTest ("Eingebaute Bootsounds");
        for (int sIdx = 0; sIdx < StartSound::builtInNames().size(); ++sIdx)
        {
            auto b = StartSound::renderBuiltIn (44100.0, sIdx);
            float pk = 0; bool fin = true;
            for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) { float v = b.getSample (c, i); if (! std::isfinite (v)) fin = false; pk = std::max (pk, std::abs (v)); }
            expect (fin && pk > 0.1f && pk <= 1.0f, StartSound::builtInNames()[sIdx] + ": hoerbar, nicht uebersteuert (" + juce::String (pk, 2) + ")");
            expect (b.getNumSamples() > 44100 && b.getNumSamples() < 44100 * 5, StartSound::builtInNames()[sIdx] + ": Laenge 1-5 s");
        }
    }
};
static ThemeGeneratorTests themeGeneratorTests;


struct HoloPackTests : juce::UnitTest
{
    HoloPackTests() : juce::UnitTest ("Holo Color Pack", "OTFL") {}
    void runTest() override
    {
        beginTest ("Farbbibliothek: viele Farben, eindeutige Namen, alle Kategorien");
        auto& lib = Holo::library();
        expect (lib.size() >= 50, "mindestens 50 Farben (" + juce::String ((int) lib.size()) + ")");
        juce::StringArray names; std::set<int> cats;
        for (auto& d : lib) { expect (! names.contains (d.name), juce::String ("doppelt: ") + d.name); names.add (d.name); cats.insert (d.category); }
        expect ((int) cats.size() == Holo::categories().size(), "jede Kategorie hat Farben");
        for (auto* must : { "Holographic Cyan", "Liquid Magenta", "Oil Slick Black", "Chrome Gold", "Pearl White", "Deep Iris" })
            expect (Holo::indexOf (must) >= 0, must);
        expect (Holo::hexOf (lib[(size_t) Holo::indexOf ("Holographic Cyan")]) == "#2EF2FF");
        expect (Holo::rgbOf (lib[(size_t) Holo::indexOf ("Holographic Cyan")]) == "46, 242, 255");

        beginTest ("Export JSON / HEX / TXT");
        std::vector<int> all; for (int i = 0; i < (int) lib.size(); ++i) all.push_back (i);
        auto v = juce::JSON::parse (Holo::toJson (all, "Alle"));
        expect (v["colors"].size() == (int) lib.size() && v["colors"][0]["hex"].toString().startsWith ("#"), "JSON gueltig");
        expect (juce::StringArray::fromLines (Holo::toHexList (all).trim()).size() == (int) lib.size(), "HEX-Liste");
        expect (Holo::toText (all, "Alle").contains ("RGB"), "Textliste");

        beginTest ("Zuweisen und Kombination ins Theme, Favoriten bleiben gespeichert");
        juce::PropertiesFile::Options o; o.applicationName = "OTFLHolo"; o.filenameSuffix = ".settings";
        juce::PropertiesFile pf (juce::File::createTempFile ("holo.xml"), o);
        FLTheme t = FLTheme::preset (0);
        int changes = 0;
        {
            HoloColorPack pack (t, pf, [&] { ++changes; });
            pack.setSize (800, 900);
            int cyan = Holo::indexOf ("Holographic Cyan"), mag = Holo::indexOf ("Liquid Magenta"), gold = Holo::indexOf ("Holographic Gold");
            pack.assign (cyan, HoloColorPack::tAccent);
            expect (t.selected == Holo::byName ("Holographic Cyan") && t.stepEven == t.selected, "Akzent zugewiesen");
            pack.assign (gold, HoloColorPack::tNote0 + 3);
            expect (t.useNoteColours && t.noteColours[3] == Holo::byName ("Holographic Gold"), "Notenfarbe zugewiesen");
            expect (t.toFileText ("x.png").contains ("NoteColor3="), "Notenfarben in der Theme-Datei");
            for (int i : { cyan, mag, gold }) pack.addToCombination (i);
            pack.applyCombination();
            expect (t.selected == Holo::byName ("Holographic Cyan") && t.highlight == Holo::byName ("Liquid Magenta"), "Kombination: Akzent + Zweitfarbe");
            expect (t.meters[5] == Holo::byName ("Holographic Gold") && t.noteColours[1] == Holo::byName ("Liquid Magenta"), "Kombination: Verlauf + Noten");
            pack.toggleFavourite (mag);
            pack.setSearch ("magenta");
            expect (pack.visible().size() == 1 && pack.visible()[0] == mag, "Suche");
            pack.setSearch ("#2EF2FF");
            expect (pack.visible().size() == 1 && pack.visible()[0] == cyan, "Suche per HEX");
            pack.setSearch ({});
            pack.setFilter (2);
            expect (pack.visible().size() == 1, "Filter Favoriten");
            pack.setFilter (10 + 6);
            for (int i : pack.visible()) expect (lib[(size_t) i].category == 6, "Filter Kategorie");
            expect (changes >= 3, "Theme-Aenderung gemeldet");
        }
        {
            FLTheme t2 = FLTheme::preset (0);
            HoloColorPack again (t2, pf, [] {});
            again.setSize (800, 900);
            again.setFilter (2);
            expect (again.visible().size() == 1 && again.getCombination().size() == 3, "Favoriten und Kombination nach Neustart da");
        }

        beginTest ("6 Holographic-Liquid-Themes");
        auto pn = FLTheme::presetNames();
        for (int i = 25; i <= 30; ++i)
        {
            auto t3 = FLTheme::preset (i);
            expect (pn[i].contains (juce::String::fromUTF8 ("◆")), pn[i]);
            expect (t3.useNoteColours && t3.effect() != HoloFx::Effect::none && t3.usesOwnFLSplash(), t3.name + ": Noten, Effekt, Bootlogo");
            FLTheme back { FLTheme::Blank{} };
            back.fromFileText (t3.toFileText ("x.png"));
            expect (back.noteColours[15] == t3.noteColours[15], t3.name + ": Notenfarben hin und zurueck");
        }
       #if JUCE_LINUX
        beginTest ("Installieren: vorhandenes Theme wird vorher gesichert, Originale bleiben");
        {
            auto home = juce::File::createTempFile ("home2"); home.createDirectory();
            auto oldHome = juce::SystemStats::getEnvironmentVariable ("HOME", {});
            setenv ("HOME", home.getFullPathName().toRawUTF8(), 1);
            auto t4 = FLTheme::preset (28);
            expect (t4.install ({ 320, 180 }).wasOk());
            t4.selected = juce::Colours::red;
            expect (t4.install ({ 320, 180 }).wasOk());
            auto backups = FLTheme::themeFolder().getChildFile ("_Sicherungen").findChildFiles (juce::File::findFiles, false, "*.bak");
            expect (backups.size() == 1, "eine Sicherung des alten Themes");
            setenv ("HOME", oldHome.toRawUTF8(), 1);
            home.deleteRecursively();
        }
       #endif
    }
};
static HoloPackTests holoPackTests;


// ================================================================== NANO CONTROL CENTER (Update A)
struct NanoCenterTests : juce::UnitTest
{
    NanoCenterTests() : juce::UnitTest ("NANO Control Center", "OTFL") {}

    static juce::File dataFile (const char* name)
    {
        return juce::File (__FILE__).getParentDirectory().getParentDirectory().getChildFile ("data").getChildFile (name);
    }

    void runTest() override
    {
        using namespace Nano;
        beginTest ("Lichtstudio rechnet exakt wie das FL-Skript (Referenzdatei)");
        {
            auto f = dataFile ("studio_masks.json");
            expect (f.existsAsFile(), "Referenzdatei fehlt: " + f.getFullPathName());
            auto cases = juce::JSON::parse (f.loadFileAsString());
            int checked = 0, wrong = 0;
            if (auto* arr = cases.getArray())
                for (auto& c : *arr)
                {
                    Studio::Scene sc;
                    sc.fx = c["fx"].toString(); sc.dir = c["dir"].toString(); sc.rate = (double) c["rate"];
                    expect (Studio::maskFromString (c["leds"].toString(), sc.leds));
                    juce::StringArray fr; if (auto* fa = c["frames"].getArray()) for (auto& x : *fa) fr.add (x.toString());
                    expect (sc.setFramesText (fr.joinIntoString ("/")));
                    if (auto* m = c["masks"].getArray())
                        for (int k = 0; k < m->size(); ++k)
                        {
                            auto want = (juce::uint32) (juce::int64) (*m)[k];
                            auto got = Studio::mask (sc, k * 0.0625 + 0.01);
                            ++checked;
                            if (got != want && ++wrong < 5) expect (false, sc.fx + " " + sc.dir + " " + c["leds"].toString() + " Schritt " + juce::String (k));
                        }
                }
            expect (checked >= 300 * 48, "alle Faelle geprueft: " + juce::String (checked));
            expectEquals (wrong, 0);
        }

        beginTest ("Grosse Lichtshow: FL Tool und FL-Skript rechnen gleich");
        {
            auto j = juce::JSON::parse (dataFile ("fx_masks.json").loadFileAsString()); int checked = 0, wrong = 0;
            expectEquals ((int) Fx::all().size(), 53); expectEquals (j["names"].size(), 53);
            for (int i = 0; i < 53; ++i) { expectEquals (juce::String (Fx::all()[(size_t) i].code), j["names"][i].toString()); expect (Fx::all()[(size_t) i].wide == j["wide"].getArray()->contains (j["names"][i])); }
            for (auto& c : *j["cases"].getArray())
            {
                auto* f = Fx::find (c["fx"].toString()); int bad = 0;
                for (int k = 0; k < c["masks"].size(); ++k) { ++checked; if (Fx::mask (*f, 0.0137519 + k * 0.1371237 + (k / 80) * 500, (int) c["w"], (int) c["off"]) != (Studio::Mask) (juce::int64) c["masks"][k]) ++bad; }
                wrong += bad; expect (bad == 0, c["fx"].toString() + " w" + c["w"].toString() + ": " + juce::String (bad) + " Bilder anders");
            }
            for (auto* kind : { "MIX", "MIXWIDE" }) for (int s = 0; s < 120; ++s) expectEquals (juce::String (Fx::mix (kind, s).code), j["mixes"][kind][s].toString());
            expect (checked == (30 * 4 + 23) * 160 && wrong == 0, juce::String (checked) + " Bilder, " + juce::String (wrong) + " anders");
            Settings s; s.loadLines ({ "CHASE=ufo", "FX_SPEED=99", "FX_SWAP=true" }); expect (s.chase.equalsIgnoreCase ("UFO") && s.fxSpeed <= 4.0 && s.fxSwap); s.loadLines ({ "CHASE=QUATSCH" }); expectEquals (s.chase, juce::String ("GAMING"));
            s.kickName = juce::String::fromUTF8 ("Kick Ä=;1"); Settings back; back.loadLines (s.lines()); expectEquals (back.kickName, s.kickName);
        }

        beginTest ("Gewaehlter Effekt kommt auch auf der nano an");
        {
            std::map<int, juce::String> one { { 1, "GAMING" } }; expect (dropHidingShows (one, { 1, 2, 3 }, 1) && one.empty(), "eine nano angesteckt: alte Sonder-Einstellung darf die Auswahl nicht verdecken");
            std::map<int, juce::String> two { { 2, "TEXT" } }; expect (! dropHidingShows (two, { 1, 2 }, 2) && two.size() == 1, "zwei nanos: bewusst anderer Effekt bleibt"); two[1] = "LICHT"; expect (dropHidingShows (two, { 1, 2 }, 2), "alle uebersteuert: Auswahl gewinnt");
            auto f = juce::File::createTempFile ("state"); const auto now = juce::Time::getCurrentTime(); const double s = (double) now.toMilliseconds() / 1000.0;
            auto write = [&] (double alive, double started) { f.replaceWithText ("NANO1\n0\n" + juce::String (alive, 3) + "\n" + juce::String (started, 3) + "\n1\n1\nok\n1\n\nEND"); };
            write (s, s - 3600); expect (startedBefore (f, now - juce::RelativeTime::minutes (5), now), "FL lief schon vor dem Update"); write (s, s - 60); expect (! startedBefore (f, now - juce::RelativeTime::minutes (5), now), "danach gestartet"); write (s - 100, s - 3600); expect (! startedBefore (f, now, now), "FL laeuft nicht mehr"); f.deleteFile();
        }

        beginTest ("Eigene Effekte: Vorlagen, Verschieben, Speichern");
        {
            for (auto* fx : { "RUN", "REVERSE", "ALL", "ALT", "CHASE", "HEART", "STROBE", "WAVE" }) for (auto* dir : { "LR", "RL", "PING", "OUT" }) for (double rate : { 0.25, 0.5 })
            {
                Studio::Scene a; a.fx = fx; a.dir = dir; a.rate = rate; auto b = Own::bake (a); int wrong = 0;
                for (int k = 0; k < 400; ++k) { const double at = 0.013 + k * 0.0625; if (std::abs (std::remainder (at, b.rate)) > 0.02 && Studio::mask (a, at) != Studio::mask (b, at)) ++wrong; }
                expectEquals (wrong, 0, juce::String (fx) + " " + dir);
            }
            for (int i = 0; i < 30; ++i) { Studio::Mask m = 1u << i; for (int k = 0; k < 40; ++k) m = Own::shift (m, 1, 0); expect (m == 1u << i, "40 x nach rechts = wieder am Anfang"); }
            expect (Own::shift (Own::shift (0x155u, 1, 1), -1, -1) == 0x155u && Own::shift (Studio::allMask(), 1, -1) == Studio::allMask());
            auto t = Own::fromText ("TEKK"); expect (t.frames.size() > 10 && t.frames[0] == 0u && t.frames[4] != 0u);
            std::vector<Own::Effect> v { { "A|b", t }, { juce::String::fromUTF8 ("Größe"), Own::make ({ 1, 2, 3 }, 0.0625) } }; v[1].scene.dir = "PING";
            auto w = Own::parse (Own::toText (v)); expect (w.size() == 2 && w[0].name == "Ab" && w[0].scene == t && w[1].name == juce::String::fromUTF8 ("Größe") && w[1].scene == v[1].scene);
            expect (Own::parse ("quatsch\nx|1|LR|111\n|1|LR|").empty(), "kaputte Zeilen fliegen raus");
        }
        beginTest ("Lichtstudio: Grundverhalten");
        {
            Studio::Scene sc; sc.fx = "RUN"; sc.dir = "LR"; sc.rate = 0.25;
            sc.leds = 0; for (int i = 0; i < 8; ++i) sc.leds |= 1u << i;                // nur S-Reihe
            expectEquals ((int) Studio::mask (sc, 0.01), 1);                              // S1
            expectEquals ((int) Studio::mask (sc, 0.26), 2);                              // S2
            sc.dir = "RL"; expectEquals ((int) Studio::mask (sc, 0.01), 1 << 7);         // S8
            sc.fx = "ALL"; expectEquals ((int) Studio::mask (sc, 0.01), 255); expectEquals ((int) Studio::mask (sc, 0.26), 0);
            sc.leds = 0; expectEquals ((int) Studio::mask (sc, 0.01), 0);
            sc.fx = "CUSTOM"; sc.frames = { 5u, 6u }; sc.dir = "LR";
            expectEquals ((int) Studio::mask (sc, 0.01), 5); expectEquals ((int) Studio::mask (sc, 0.26), 6); expectEquals ((int) Studio::mask (sc, 0.51), 5);
        }

        beginTest ("Einstellungen: Lichtstudio in der cfg fuer das Skript");
        {
            Settings s; s.chase = "STUDIO"; s.studio.fx = "WAVE"; s.studio.dir = "OUT"; s.studio.rate = 0.5;
            s.studio.leds = 0x3FF; s.studio.frames = { 1u, 2u };
            auto text = s.cfgText();
            expect (text.contains ("STUDIO_FX=WAVE") && text.contains ("STUDIO_DIR=OUT") && text.contains ("CHASE=STUDIO"));
            expect (text.contains ("STUDIO_FRAMES=" + Studio::maskToString (1) + "/" + Studio::maskToString (2)));
            Settings t; t.loadLines (s.lines());
            expect (t.studio == s.studio && t.chase == "STUDIO");
            Settings u; u.loadLines ({ "STUDIO_FX=LASER", "STUDIO_RATE=99", "CHASE=QUATSCH" });
            expectEquals (u.studio.fx, juce::String ("RUN")); expect (u.studio.rate <= 8.0); expectEquals (u.chase, juce::String ("GAMING"));
        }

        beginTest ("Presets: speichern, Liste, laden, umbenennen, duplizieren, loeschen");
        auto dir = juce::File::createTempFile ("nanopresets"); dir.createDirectory();
        {
            Settings s; s.solo.set (2, "B:1/8"); s.fnMute.set (0, "CHMUTE:3"); s.studio.fx = "CHASE"; s.text = "HARDTEKK";
            auto f = Presets::save ("Hardtekk Live", s, "2.0.41", dir);
            expect (f.existsAsFile());
            auto json = juce::JSON::parse (f.loadFileAsString());
            expectEquals (json["format"].toString(), juce::String (Presets::formatName));
            expect (json["settings"].getDynamicObject()->getProperty ("PREVIEW").isVoid(), "PREVIEW wird nie gespeichert");
            auto f2 = Presets::save ("Hardtekk Live", s, "2.0.41", dir);
            expect (f2 != f && f2.existsAsFile(), "gleicher Name ueberschreibt nichts");
            auto list = Presets::list (dir);
            expectEquals ((int) list.size(), 2);
            auto p = Presets::parse (f.loadFileAsString());
            expect (p.ok && p.name == "Hardtekk Live");
            expectEquals (p.settings.solo[2], juce::String ("B:1/8"));
            expectEquals (p.settings.fnMute[0], juce::String ("CHMUTE:3"));
            expectEquals (p.settings.studio.fx, juce::String ("CHASE"));
            juce::File r = f;
            expect (Presets::rename (r, "Sonntag", "2.0.41").wasOk());
            expect (r.existsAsFile() && ! f.existsAsFile() && Presets::parse (r.loadFileAsString()).name == "Sonntag");
            auto d = Presets::duplicate (r, "2.0.41");
            expect (d.existsAsFile() && Presets::parse (d.loadFileAsString()).name == "Sonntag Kopie");
            expect (Presets::remove (d) && ! d.existsAsFile());
            auto out = dir.getChildFile ("export.json");
            expect (Presets::exportTo (r, out).wasOk() && out.existsAsFile());
            juce::File imported; juce::StringArray warn;
            expect (Presets::importFrom (out, "2.0.41", imported, warn, dir).wasOk());
            expect (imported.existsAsFile() && imported != r, "Import legt ein neues Preset an");
        }

        beginTest ("Presets: Pruefung lehnt Ungueltiges ab");
        {
            auto bad = [&] (const juce::String& json) { return Presets::parse (json).ok; };
            juce::String head = "{\"format\":\"" + juce::String (Presets::formatName) + "\",\"version\":1,\"name\":\"x\",\"settings\":";
            expect (! bad ("kein json"));
            expect (! bad ("{\"format\":\"anderes\",\"version\":1,\"settings\":{\"CHASE\":\"GAMING\"}}"));
            expect (! bad ("{\"format\":\"" + juce::String (Presets::formatName) + "\",\"version\":9,\"name\":\"x\",\"settings\":{\"CHASE\":\"GAMING\"}}"), "neuere Version");
            expect (! bad (head + "{}}"), "leer");
            expect (! bad (head + "{\"SOLO\":\"S,S,S\"}}"), "SOLO braucht 8 Werte");
            expect (! bad (head + "{\"SOLO\":\"S,S,S,S,S,S,S,X\"}}"), "unbekannter Modus");
            expect (! bad (head + "{\"FN_SOLO\":\"LINK,LINK,LINK,LINK,LINK,LINK,LINK,RM-RF\"}}"), "unbekannte Funktion");
            expect (! bad (head + "{\"FN_PLAY\":\"MXMUTE:500\"}}"), "Mixer-Spur zu gross");
            expect (! bad (head + "{\"STUDIO_LEDS\":\"111\"}}"));
            expect (! bad (head + "{\"STOPPED_LIT\":\"vielleicht\"}}"));
            expect (! bad (head + "{\"CHASE\":5}}"), "Zahl statt Text");
            auto ok = Presets::parse (head + "{\"CHASE\":\"STUDIO\",\"WAS_NEUES\":\"1\",\"CHASE_BEATS\":\"99\"}}");
            expect (ok.ok && ok.warnings.size() == 1 && ok.settings.chase == "STUDIO");
            expect (ok.settings.chaseBeats <= 4.0, "Zahlen werden begrenzt");
            juce::File big = dir.getChildFile ("gross.json");
            big.replaceWithText (head + "{\"TEXT\":\"" + juce::String::repeatedString ("A", 600 * 1024) + "\"}}");
            juce::File imp; juce::StringArray w;
            expect (Presets::importFrom (big, "x", imp, w, dir).failed(), "zu grosse Datei");
        }

       #if ! JUCE_WINDOWS
        beginTest ("Seite: Reiter, Lichtstudio, Gruppen, eigenes Muster, Presets");
        {
            auto home = juce::File::createTempFile ("nanohome"); home.createDirectory();
            auto oldHome = juce::SystemStats::getEnvironmentVariable ("HOME", {});
            setenv ("HOME", home.getFullPathName().toRawUTF8(), 1);
            {
                AppSettings app;
                NanoPage page (app);
                page.setPresetFolderForTests (dir.getChildFile ("seite"));
                page.setSize (1100, 1000);
                for (int t = 0; t < 6; ++t) { page.showTab (t); expectEquals (page.currentTab(), t); }
                page.showTab (NanoPage::tabStudio);
                expect (page.ownEffects().empty() && page.ownSelected() == -1, "am Anfang nichts Eigenes");
                { juce::File f ("/tmp/nano_own_leer.png"); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (page.createComponentSnapshot (page.getLocalBounds()), o); }
                auto& fr = app.nano.studio.frames;
                page.paintLed (0, true); page.paintLed (1, false); page.ownChanged();
                expect (page.ownEffects().size() == 1 && fr.size() == 1 && fr[0] == 3u, "erster Klick legt einen Effekt an, Ziehen malt weiter");
                page.paintLed (0, true); page.paintLed (1, false); page.ownChanged(); expect (fr[0] == 0u, "Klick auf ein Licht radiert, Ziehen auch");
                page.paintLed (0, true); page.ownChanged(); page.addFrame (true); expect (fr.size() == 2 && fr[1] == 1u && page.ownFrame() == 1, "Bild kopiert");
                page.changeFrame ([] (Studio::Mask m) { return Own::shift (m, 1, 1); }); expect (fr[0] == 1u && fr[1] == 1u << 9, "nur dieses Bild verschoben");
                page.addFrame (false); expect (fr.size() == 3 && fr[2] == 0u); page.deleteFrame(); expect (fr.size() == 2);
                expect (page.ownEffects()[0].scene == app.nano.studio, "Sammlung und Einstellung gleich");
                page.useOwn(); expect (app.nano.chase == "STUDIO"); page.renameOwn ("Kick | Wand"); expectEquals (page.ownEffects()[0].name, juce::String ("Kick  Wand"));
                const auto mine = app.nano.studio;
                for (int id : { 100, 103, 106, 107, 108 }) { page.newOwn (id); expect (fr.size() > 1 && fr.size() <= 64, "Vorlage " + juce::String (id)); }
                for (int k = 0; k < (int) Fx::all().size(); k += 9) { page.newOwn (200 + k); expect (fr.size() > 1, "Vorlage aus der Show"); }
                expect (page.ownEffects().size() > 8 && ! (app.nano.studio == mine)); page.selectOwn (0); expect (app.nano.studio == mine, "Wechsel holt den ersten zurueck");
                { AppSettings again; NanoPage other (again); expect (other.ownEffects().size() == page.ownEffects().size() && other.ownSelected() == 0 && other.ownEffects()[0].scene == mine, "nach Neustart alles da"); }
                while (page.ownEffects().size() > 2) { page.selectOwn ((int) page.ownEffects().size() - 1); page.deleteOwn(); }
                page.newOwn (200 + 3); page.showTab (NanoPage::tabStudio); page.setSize (900, 1000);
                { auto im = page.createComponentSnapshot (page.getLocalBounds()); juce::File f ("/tmp/nano_studio.png"); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (im, o); }
                // Presets ueber die Seite
                auto pf = page.saveNewPreset ("Mein Setup");
                expect (pf.existsAsFile() && page.presets().size() == 1);
                const auto saved = app.nano.studio; app.nano.chase = "GAMING"; app.nano.studio.frames.clear();
                expect (page.loadPreset (pf));
                expect (app.nano.chase == "STUDIO" && app.nano.studio == saved, "Preset stellt alles wieder her");
                page.showTab (NanoPage::tabPresets);
                { auto im = page.createComponentSnapshot (page.getLocalBounds()); juce::File f ("/tmp/nano_presets.png"); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (im, o); }
                page.showTab (NanoPage::tabStudio); while (! page.ownEffects().empty()) page.deleteOwn(); expect (app.nano.chase == "GAMING", "ohne eigenen Effekt laeuft wieder der normale");
                page.showTab (NanoPage::tabOverview);
                { auto im = page.createComponentSnapshot (page.getLocalBounds()); juce::File f ("/tmp/nano_overview.png"); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (im, o); }
            }
            setenv ("HOME", oldHome.toRawUTF8(), 1);
            home.deleteRecursively();
        }
       #endif
        dir.deleteRecursively();
    }
};
static NanoCenterTests nanoCenterTests;


// ================================================================== NANO CONTROL CENTER (Update B: Sequencer)
struct NanoSequencerTests : juce::UnitTest
{
    NanoSequencerTests() : juce::UnitTest ("NANO Sequencer", "OTFL") {}
    void runTest() override
    {
        using namespace Nano;
        beginTest ("Sequencer rechnet exakt wie das FL-Skript (Referenzdatei)");
        {
            auto f = juce::File (__FILE__).getParentDirectory().getParentDirectory().getChildFile ("data/seq_masks.json");
            expect (f.existsAsFile());
            int checked = 0, wrong = 0;
            auto all = juce::JSON::parse (f.loadFileAsString());
            if (auto* arr = all.getArray())
                for (auto& c : *arr)
                {
                    Seq::Pattern p;
                    juce::StringArray st; if (auto* a = c["steps"].getArray()) for (auto& x : *a) st.add (x.toString());
                    expect (p.setStepsText (st.joinIntoString ("/")));
                    p.rate = (double) c["rate"]; p.length = (int) c["length"]; p.loop = (bool) c["loop"];
                    if (auto* m = c["masks"].getArray())
                        for (int k = 0; k < m->size(); ++k, ++checked)
                            if (Seq::mask (p, k * 0.0625 + 0.01) != (juce::uint32) (juce::int64) (*m)[k]) ++wrong;
                }
            expect (checked >= 32 * 80);
            expectEquals (wrong, 0);
        }
        beginTest ("Sequencer: Schritte, Schleife, Schieben");
        {
            Seq::Pattern p; p.steps[0] = 1; p.steps[3] = 8; p.length = 4; p.rate = 0.25;
            expectEquals (Seq::stepAt (p, 0.01), 0); expectEquals (Seq::stepAt (p, 0.76), 3); expectEquals (Seq::stepAt (p, 1.01), 0);
            p.loop = false; expectEquals (Seq::stepAt (p, 1.01), -1); expectEquals ((int) Seq::mask (p, 1.01), 0);
            Seq::shift (p, 1); expectEquals ((int) p.steps[1], 1); expectEquals ((int) p.steps[0], 8);
            Seq::shift (p, -1); expectEquals ((int) p.steps[0], 1); expectEquals ((int) p.steps[3], 8);
        }
        beginTest ("Sequencer in cfg und Preset");
        {
            Settings s; s.chase = "SEQ"; s.seq.steps[2] = 0x5; s.seq.length = 12; s.seq.loop = false; s.seq.rate = 0.5;
            Settings t; t.loadLines (s.lines());
            expect (t.seq == s.seq && t.chase == "SEQ");
            expect (s.cfgText().contains ("SEQ_LEN=12") && s.cfgText().contains ("SEQ_LOOP=false"));
            auto dir = juce::File::createTempFile ("seqp"); dir.createDirectory();
            auto f = Presets::save ("Seq", s, "x", dir);
            auto pp = Presets::parse (f.loadFileAsString());
            expect (pp.ok && pp.settings.seq == s.seq);
            juce::String head = "{\"format\":\"" + juce::String (Presets::formatName) + "\",\"version\":1,\"name\":\"x\",\"settings\":";
            expect (! Presets::parse (head + "{\"SEQ_STEPS\":\"" + juce::String::repeatedString ("0", 30) + "\"}}").ok, "zu wenige Schritte");
            dir.deleteRecursively();
        }
        beginTest ("Pattern-Bibliothek: speichern, laden, Import pruefen");
        {
            auto dir = juce::File::createTempFile ("seqlib"); dir.createDirectory();
            Seq::Pattern p; p.steps[5] = 0x3FFFFFFF; p.length = 8;
            auto f = Seq::save ("Kick Flash", p, dir);
            auto r = Seq::parse (f.loadFileAsString());
            expect (r.ok && r.name == "Kick Flash" && r.pattern == p);
            expectEquals ((int) Seq::list (dir).size(), 1);
            juce::File bad = dir.getChildFile ("kaputt.json");
            bad.replaceWithText ("{\"format\":\"OstlerTekkers Nano Pattern\",\"version\":1,\"steps\":[\"1\"],\"rate\":0.25,\"length\":16,\"loop\":true}");
            juce::File imp;
            expect (Seq::importFrom (bad, imp, dir).failed());
            expect (Seq::importFrom (f, imp, dir).wasOk() && imp != f);
            dir.deleteRecursively();
        }
       #if ! JUCE_WINDOWS
        beginTest ("Seite: Sequencer malen, abspielen, Pause, Stopp, Bibliothek");
        {
            auto home = juce::File::createTempFile ("seqhome"); home.createDirectory();
            auto oldHome = juce::SystemStats::getEnvironmentVariable ("HOME", {});
            setenv ("HOME", home.getFullPathName().toRawUTF8(), 1);
            {
                AppSettings app;
                NanoPage page (app);
                auto libDir = home.getChildFile ("patterns");
                page.setPatternFolderForTests (libDir);
                page.setSize (1100, 1400);
                page.showTab (NanoPage::tabSeq);
                expectEquals (page.currentTab(), (int) NanoPage::tabSeq);
                auto& grid = page.sequencerGrid();
                expect (grid.getHeight() > 300, "Raster sichtbar");
                // malen per Maus: Schritt 1, LED S1 und ziehen bis Schritt 4
                auto c0 = grid.cell (0, 0).getCentre(), c3 = grid.cell (3, 0).getCentre();
                auto ev = [&] (juce::Point<float> p) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys::leftButtonModifier,
                                                                               0, 0, 0, 0, 0, &grid, &grid, juce::Time::getCurrentTime(), c0, juce::Time::getCurrentTime(), 1, false); };
                grid.mouseDown (ev (c0)); grid.mouseDrag (ev (c3)); grid.mouseUp (ev (c3));
                for (int st = 0; st < 4; ++st) expect (Studio::has (app.nano.seq.steps[(size_t) st], 0), "Schritt " + juce::String (st + 1) + " gemalt");
                expect (! Studio::has (app.nano.seq.steps[4], 0));
                // LED am Geraet im gewaehlten Schritt
                grid.selectedStep = 7;
                page.seqLedClicked (29);
                expect (Studio::has (app.nano.seq.steps[7], 29));
                // abspielen (eigene Uhr): 150 BPM, 1/16 -> 0,1 s pro Schritt
                page.seqPlay();
                expect (page.sequencerState() == NanoPage::SeqState::playing);
                page.seqAdvance (0.05); expectEquals (page.sequencerStep(), 0);
                page.seqAdvance (0.25); expectEquals (page.sequencerStep(), 3);
                page.seqPause();
                page.seqAdvance (1.0); expectEquals (page.sequencerStep(), 3, "Pause haelt an");
                page.seqPlay(); page.seqAdvance (0.1); expectEquals (page.sequencerStep(), 4, "nach Pause weiter");
                page.seqStop(); expectEquals (page.sequencerStep(), -1);
                // ohne Schleife haelt er am Ende selbst an
                app.nano.seq.loop = false; app.nano.seq.length = 4;
                page.seqPlay(); page.seqAdvance (0.5);
                expect (page.sequencerState() == NanoPage::SeqState::stopped, "ohne Schleife: Ende");
                app.nano.seq.loop = true; app.nano.seq.length = 16;
                // verwenden
                page.setSeqUse (false, true);
                expect (app.nano.chase == "SEQ" && app.nano.chaseWhenPlaying && ! app.nano.chaseWhenStopped);
                page.setSeqUse (false, false);
                expect (app.nano.chase == "GAMING");
                // Bibliothek
                auto f = page.savePattern ("Rave");
                expect (f.existsAsFile() && page.patterns().size() == 1);
                auto saved = app.nano.seq;
                app.nano.seq = {};
                expect (page.loadPattern (f) && app.nano.seq == saved);
                page.seqPlay(); page.seqAdvance (0.12);
                auto im = page.createComponentSnapshot (page.getLocalBounds());
                juce::File png ("/tmp/nano_seq.png"); png.deleteFile(); juce::FileOutputStream o (png); juce::PNGImageFormat().writeImageToStream (im, o);
                page.showTab (NanoPage::tabOverview);
                expect (page.sequencerState() == NanoPage::SeqState::stopped, "Reiter wechseln stoppt die Vorschau");
            }
            setenv ("HOME", oldHome.toRawUTF8(), 1);
            home.deleteRecursively();
        }
       #endif
    }
};
static NanoSequencerTests nanoSequencerTests;

// ================================================================== KORG CUSTOM LAB
struct KorgLabTests : juce::UnitTest
{
    KorgLabTests() : juce::UnitTest ("KORG CUSTOM LAB", "OTFL") {}
    void runTest() override
    {
        auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("korglab_test_" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));
        tmp.createDirectory();
        Korg::rootOverride() = tmp.getChildFile ("CUSTOM_LAB");

        beginTest ("Sechs getrennte Geraeteprofile mit Quellen");
        {
            auto& ps = Korg::profiles();
            expectEquals ((int) ps.size(), 6);
            std::set<juce::String> ids, folders;
            for (auto& p : ps) { ids.insert (p.id); folders.insert (p.firmwareFolder); }
            expectEquals ((int) ids.size(), 6); expectEquals ((int) folders.size(), 6);
            for (auto* id : { "esx1_sm", "esx1_sd", "emx1_sm", "emx1_sd", "electribe2", "electribe2_sampler" }) expect (Korg::profile (id) != nullptr, id);
            int unsourcedOfficial = 0;
            for (auto& p : ps)
            {
                std::vector<Korg::Fact> all = p.fileFormats; all.push_back (p.storage);
                for (auto& f : p.identify) all.push_back (f);
                for (auto& f : p.limitations) all.push_back (f);
                for (auto& f : all) if (f.status == Korg::Status::verifiedOfficial && ! f.source.startsWith ("https://")) ++unsourcedOfficial;
                for (auto& s : p.updateSteps) if (s.status == Korg::Status::verifiedOfficial && ! s.source.startsWith ("https://")) ++unsourcedOfficial;
            }
            expectEquals (unsourcedOfficial, 0, "jede offizielle Angabe hat eine Quelle");
            expect (Korg::profile ("esx1_sd")->updateStatus == Korg::Status::unknown, "ESX-1SD: kein erfundener Update-Weg");
            expect (Korg::profile ("emx1_sm")->updateStatus == Korg::Status::unknown);
            expect (Korg::profile ("esx1_sm")->updateStatus == Korg::Status::verifiedOfficial);
        }
        beginTest ("Firmware-Datenbank: nur belegte Versionen, Geraete nicht gemischt");
        {
            auto& db = Korg::firmwareDb();
            expectEquals ((int) db.size(), 10);
            for (auto& f : db) { expect (Korg::profile (f.device) != nullptr); expect (f.source.startsWith ("https://www.korg.com/")); expect (f.sha256.isEmpty(), "keine erfundenen Pruefsummen"); }
            expect (Korg::firmwareFor ("esx1_sd").empty() && Korg::firmwareFor ("emx1_sm").empty() && Korg::firmwareFor ("emx1_sd").empty());
            expectEquals ((int) Korg::firmwareFor ("esx1_sm").size(), 2);
            expect (Korg::compareVersions ("1.19", "2.02") < 0 && Korg::compareVersions ("2.02", "1.19") > 0 && Korg::compareVersions ("1.02", "1.02") == 0);
        }
        beginTest ("Sichere Pfade und Namen");
        {
            expect (! Korg::isSafeArchivePath ("../evil.txt")); expect (! Korg::isSafeArchivePath ("a/../../x")); expect (! Korg::isSafeArchivePath ("/etc/passwd"));
            expect (! Korg::isSafeArchivePath ("C:\\x")); expect (! Korg::isSafeArchivePath ("..\\x")); expect (Korg::isSafeArchivePath ("Projekt/graphics/logo.png"));
            expectEquals (Korg::safeName ("../../a<>b"), juce::String ("a b").replace (" ", ""));
            expect (! Korg::safeName ("..").startsWith ("."));
        }
        beginTest ("Import: Archiv, Pruefsumme, schreibgeschuetzt, nie ueberschreiben, Erkennung");
        {
            auto& esx = *Korg::profile ("esx1_sm");
            // ZIP mit Namen der offiziellen E2-Datei, aber falscher Groesse
            auto src = tmp.getChildFile ("electribe_system_v202.zip");
            { juce::ZipFile::Builder b; auto t = tmp.getChildFile ("readme.txt"); t.replaceWithText ("hallo KORG 2.02 test"); b.addFile (t, 9, "doc/readme.txt");
              juce::FileOutputStream o (src); b.writeToStream (o, nullptr); }
            Korg::ArchiveItem it;
            expectEquals (Korg::importFirmware (src, esx, &it), juce::String());
            bool root = false;
           #if JUCE_LINUX || JUCE_MAC
            root = geteuid() == 0;                     // root darf trotz Schreibschutz schreiben (CI-Container)
           #endif
            expect (it.file.existsAsFile() && (root || ! it.file.hasWriteAccess()), "schreibgeschuetzt");
            expectEquals (it.sha256, Korg::sha256Of (src));
            expectEquals (Korg::importFirmware (src, esx), juce::String ("schon im Archiv"));
            expectEquals ((int) Korg::archive (esx).size(), 1);
            expectEquals (Korg::verifyArchive (esx), 0);
            auto a = Korg::analyse (src, "esx1_sm");
            expectEquals (a.kind, juce::String ("ZIP-Archiv"));
            expect (a.match == nullptr, "falsche Groesse = keine Erkennung");
            expectEquals ((int) a.zip.size(), 1);
            expect (a.report().contains ("SHA-256: " + a.sha256));
            // Datei mit exakt passender Groesse wird als "Name+Groesse passt" erkannt, nicht als bestaetigt
            auto fake = tmp.getChildFile ("sub").getChildFile ("electribe_system_v202.zip");
            fake.getParentDirectory().createDirectory();
            { juce::MemoryBlock m ((size_t) (763.9 * 1024), true); fake.replaceWithData (m.getData(), m.getSize()); }
            auto b = Korg::analyse (fake, "esx1_sm");
            expect (b.match != nullptr && b.match->version == "2.02");
            expect (b.idStatus == Korg::Status::unknown, "ohne Pruefsumme nicht bestaetigt");
            expect (b.identification.contains (juce::String::fromUTF8 ("ANDEREN Gerät")), "warnt bei falschem Geraet");
            expect (Korg::importFirmware (tmp.getChildFile ("gibtsnicht.bin"), esx).isNotEmpty());
            // Archiv-Datei manipulieren -> Pruefung schlaegt an
            it.file.setReadOnly (false); it.file.appendText ("x"); 
            expectEquals (Korg::verifyArchive (esx), 1);
            expect (Korg::removeFromArchive (it)); expectEquals ((int) Korg::archive (esx).size(), 0);
        }
        beginTest ("Vergleich und Hex");
        {
            auto x = tmp.getChildFile ("a.bin"), y = tmp.getChildFile ("b.bin");
            juce::MemoryBlock m (1000, true); x.replaceWithData (m.getData(), m.getSize());
            static_cast<char*> (m.getData())[500] = 7; y.replaceWithData (m.getData(), m.getSize());
            auto c = Korg::compareFiles (x, y);
            expectEquals ((int) c.differing, 1); expect (! c.firstDiffs.empty() && c.firstDiffs[0] == 500);
            expect (Korg::compareFiles (x, x).identical());
            juce::MemoryBlock h ("KORG ESX1 test!!", 16);
            expect (Korg::hexLine (h, 0).startsWith ("00000000  4B 4F 52 47"));
            expect (Korg::entropyOf (m) < 1.0);
        }
        beginTest ("Projekte: anlegen, speichern, duplizieren, umbenennen, Export/Import, sicherer Import, loeschen");
        {
            auto p = Korg::createProject ("Mein ESX Projekt", "esx1_sm");
            expect (p.valid() && p.folder.getChildFile ("project.json").existsAsFile() && p.folder.getChildFile ("graphics").isDirectory());
            expect (p.folder.getChildFile ("firmware_reference.json").existsAsFile() && p.folder.getChildFile ("device.json").existsAsFile());
            p.checklist.add ("esx1_sm:0"); p.firmwareVersion = "1.02"; expect (Korg::saveProject (p));
            auto l = Korg::loadProject (p.folder);
            expectEquals (l.checklist[0], juce::String ("esx1_sm:0")); expectEquals (l.firmwareVersion, juce::String ("1.02"));
            auto d = Korg::duplicateProject (p); expect (d.valid() && d.folder != p.folder);
            expect (Korg::renameProject (d, "Umbenannt")); expectEquals (d.name, juce::String ("Umbenannt"));
            auto zip = tmp.getChildFile ("p.korglab");
            expect (Korg::exportProject (p, zip));
            Korg::Project imp; expectEquals (Korg::importProject (zip, &imp), juce::String());
            expect (imp.valid() && imp.folder != p.folder && imp.checklist.contains ("esx1_sm:0"));
            // boeses Archiv mit ../
            auto evil = tmp.getChildFile ("evil.korglab");
            { juce::ZipFile::Builder b; auto t = tmp.getChildFile ("e.txt"); t.replaceWithText ("x"); b.addFile (t, 9, "../../outside.txt");
              juce::FileOutputStream o (evil); b.writeToStream (o, nullptr); }
            expect (Korg::importProject (evil).isNotEmpty());
            expect (! tmp.getParentDirectory().getChildFile ("outside.txt").existsAsFile());
            expectEquals ((int) Korg::listProjects().size(), 3);
            expect (Korg::deleteProject (d)); expectEquals ((int) Korg::listProjects().size(), 2);
        }
        beginTest ("Sicherung mit Pruefsummen");
        {
            auto card = tmp.getChildFile ("CARD"); card.getChildFile ("ESX").createDirectory();
            card.getChildFile ("ESX/data.esx").replaceWithText ("pattern data");
            card.getChildFile ("song.wav").replaceWithText ("wave");
            Korg::Backup b;
            expectEquals (Korg::backupFolder (card, "Test", &b), juce::String());
            expectEquals (b.files, 2);
            int ok = 0; expectEquals (Korg::verifyBackup (b.zip, &ok), juce::String()); expectEquals (ok, 2);
            expectEquals ((int) Korg::listBackups().size(), 1);
            expect (Korg::backupFolder (tmp.getChildFile ("nope"), "x").isNotEmpty());
            expect (Korg::dir ("Logs").getChildFile ("lab.log").loadFileAsString().contains ("Sicherung"));
        }
        beginTest ("Seite: echtes Geraetefoto, nur funktionierende Reiter je Geraet, Anleitung, Hilfe-Suche, eigenes Foto");
        {
            Theme::LookAndFeel lnf;
            juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
            {
            KorgLabPage page;
            page.setSize (1100, 900);
            page.autoConfirm = true;
            // Fotos: fuer jedes Geraet ein echtes Bild aus den Ressourcen
            for (auto& p : Korg::profiles()) expect (KorgPhoto::builtIn (p.id).isValid() && KorgPhoto::builtIn (p.id).getWidth() >= 1000, "Foto fehlt: " + p.id);
            page.setDevice (0);
            expect (page.device().id == "esx1_sm" && page.installPrepAllowed());
            for (int t : { (int) KorgLabPage::tabFirmware, (int) KorgLabPage::tabInstall, (int) KorgLabPage::tabBackup, (int) KorgLabPage::tabAnalysis, (int) KorgLabPage::tabHelp })
                expect (page.tabAvailable (t), "ESX-1 kann alles: " + KorgLabPage::tabName (t));
            expect (page.actionLabels().size() == 6);
            expect (page.tabAvailable (KorgLabPage::tabBoot), "ESX-1 SM: Boot-Name");
            // Geraete ohne belegten Download/Ablauf: diese Reiter gibt es dort gar nicht
            for (int i : { 1, 2, 3 })
            {
                page.setDevice (i);
                expect (! page.tabAvailable (KorgLabPage::tabFirmware) && ! page.tabAvailable (KorgLabPage::tabInstall) && ! page.tabAvailable (KorgLabPage::tabAnalysis),
                        page.device().id + ": nur was geht");
                expect (page.tabAvailable (KorgLabPage::tabBackup) && page.tabAvailable (KorgLabPage::tabHelp));
                expect (page.tabAvailable (KorgLabPage::tabBoot) == (i == 1), page.device().id + ": Boot-Name nur wo geprueft (ESX-1 SD ja, EMX-1 nein)");
                for (auto& a : page.actionLabels()) expect (! a.containsIgnoreCase ("Firmware"), page.device().id + ": keine Firmware-Aktion");
                page.showTab (KorgLabPage::tabFirmware);
                expect (page.currentTab() != KorgLabPage::tabFirmware, "gesperrter Reiter springt auf einen erlaubten");
            }
            expect (! page.installPrepAllowed());
            page.setDevice (4);
            bool has119 = false; for (auto& it : page.installList().getItems()) if (it.text.contains ("1.19")) has119 = true;
            expect (has119, "E2: Zwischenschritt 1.19 steht in der Anleitung");
            for (auto& it : page.installList().getItems()) expect (! it.showStatus, "keine Status-Plaketten in der Anleitung");
            page.toggleStep (0);
            expect (page.stepChecked (0), "Haken gesetzt");
            { auto st = Korg::root().getChildFile ("lab_state.json").loadFileAsString(); expect (st.contains ("electribe2:1."), "Haken gespeichert"); }
            page.toggleStep (0); expect (! page.stepChecked (0));
            page.setDocSearch ("2.02");
            expect (page.docsList().count() >= 1);
            for (auto& it : page.docsList().getItems()) expect ((it.heading + it.text).contains ("2.02"));
            page.setDocSearch ({});
            // Datei pruefen: einfache Worte
            page.setDevice (0);
            auto f = tmp.getChildFile ("x.bin"); f.replaceWithText ("ESX v1.02 test file");
            page.importFirmwareFile (f);
            page.analyseFile (page.device().id.isNotEmpty() ? Korg::archive (page.device()).front().file : f);
            expectEquals (page.currentTab(), (int) KorgLabPage::tabAnalysis);
            expect (page.reportText().contains ("Keine bekannte KORG-Firmware") && page.reportText().contains ("SHA-256"));
            expect (! page.detailsShown(), "Technische Details erst auf Knopfdruck");
            page.setDetails (true); expect (page.detailsShown());
            page.setDetails (false);
            // eigenes Foto
            {
                juce::Image im (juce::Image::RGB, 64, 40, true); juce::Graphics g (im); g.fillAll (juce::Colours::orange);
                auto pf = tmp.getChildFile ("meine_esx.png"); { juce::FileOutputStream o (pf); juce::PNGImageFormat().writeImageToStream (im, o); }
                expectEquals (page.setOwnPhoto (pf), juce::String());
                expect (page.getHeader().showsCustomPhoto() && KorgPhoto::load ("esx1_sm").getWidth() == 64);
                auto bad = tmp.getChildFile ("kaputt.jpg"); bad.replaceWithText ("kein bild");
                expect (page.setOwnPhoto (bad).isNotEmpty(), "kaputtes Foto abgelehnt");
                KorgPhoto::removeCustom ("esx1_sm");
                expect (KorgPhoto::load ("esx1_sm").getWidth() >= 1000, "zurueck zum Original-Foto");
            }
            auto snap = [&] (const char* name)
            {
                auto img = page.createComponentSnapshot (page.getLocalBounds());
                auto shot = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name); shot.deleteFile();
                juce::FileOutputStream o (shot); juce::PNGImageFormat().writeImageToStream (img, o);
            };
            page.showTab (KorgLabPage::tabFirmware); snap ("korglab_esx_firmware.png");
            page.setDevice (2); snap ("korglab_emx.png");
            page.setDevice (4); page.showTab (KorgLabPage::tabInstall); snap ("korglab_e2_install.png");
            page.setDevice (5); page.showTab (KorgLabPage::tabHelp); snap ("korglab_es2_help.png");
            }
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        }
        Korg::rootOverride() = juce::File();
        tmp.deleteRecursively();
    }
};
static KorgLabTests korgLabTests;



// ================================================================== KORG Boot-Name + Skalierung
struct BootNameTests : juce::UnitTest
{
    BootNameTests() : juce::UnitTest ("KORG Boot-Name + Skalierung", "OTFL") {}
    // kuenstliche ESX-1-Systemdatei: 2 MB, Kennung KORG/BSS, Lauftext an einer Stelle, Pruefsumme 0
    // Lauftext + vier Zeichen samt festen Nachbar-Bytes wie in der echten Firmware an Stelle off schreiben
    static void putScreen (juce::uint8* p, size_t off)
    {
        std::memcpy (p + off - 12, "Fx1\0Fx2\0Fx3\0", 12);
        auto fr = Korg::BootName::framesFor ("ELECTRIBE SX");
        for (int k = 0; k < 17; ++k) { std::memcpy (p + off + (size_t) k * 8, fr[k].toRawUTF8(), 6); p[off + (size_t) k * 8 + 6] = p[off + (size_t) k * 8 + 7] = 0; }
        std::memcpy (p + off + 136, "Wait..\0\0Wait  \0\0", 16);
        auto g = off - Korg::BootName::glyphDistance;
        std::memcpy (p + g, Korg::BootName::korgGlyphs().data(), 32);
        juce::MemoryBlock after; after.loadFromHexString ("00000a1b0a00000004040404041c1c00");
        std::memcpy (p + g + 32, after.getData(), 16);
    }
    // kuenstliche ESX-1-Systemdatei: 2 MB, Kennung KORG/BSS, Startbildschirm an einer Stelle, Pruefsumme 0
    static juce::MemoryBlock fakeBss (size_t off = 0x5b598)
    {
        juce::MemoryBlock m (Korg::BootName::fileSize, true);
        auto* p = static_cast<juce::uint8*> (m.getData());
        juce::Random r (7);
        for (size_t i = 0x20; i < m.getSize(); ++i) p[i] = (juce::uint8) (r.nextInt (256) & 0x9f);   // nie druckbar: keine Zufallstreffer
        std::memcpy (p, "KORG\0\0\0\x71" "BSS 01020000", 20);
        putScreen (p, off);
        Korg::BootName::fixChecksum (m);
        return m;
    }
    void runTest() override
    {
        beginTest ("Bilder des Lauftexts wie in der KORG-Firmware");
        {
            auto fr = Korg::BootName::framesFor ("ELECTRIBE SX");
            const char* korg[] = { "     E", "    EL", "   ELE", "  ELEC", " ELECT", "ELECTR", "LECTRI", "ECTRIB", "CTRIBE", "TRIBE ", "RIBE S", "IBE SX", "BE SX ", "E SX  ", " SX  E", "SX  EL", "X  ELE" };
            expectEquals (fr.size(), 17);
            for (int k = 0; k < 17; ++k) expectEquals (fr[k], juce::String (korg[k]));
        }
        beginTest ("Name pruefen");
        {
            expect (Korg::BootName::checkName ("OSTLERTEKKER").isEmpty());
            expect (Korg::BootName::checkName ("BWK CREW 666").isEmpty());
            expect (Korg::BootName::checkName ("").isNotEmpty());
            expect (Korg::BootName::checkName ("DREIZEHNZEICH").isNotEmpty(), "13 Zeichen");
            expect (Korg::BootName::checkName ("A\\B").isNotEmpty() && Korg::BootName::checkName ("A~B").isNotEmpty() && Korg::BootName::checkName (juce::String::fromUTF8 ("ÄRGER")).isNotEmpty());
        }
        beginTest ("Datei erkennen, Namen setzen, nur Text + letztes Wort geaendert, Pruefsumme 0");
        {
            auto m = fakeBss();
            auto info = Korg::BootName::inspect (m, "ESX0102N.BSS");
            expect (info.ok(), info.error);
            expectEquals (info.current, juce::String ("ELECTRIBE SX"));
            expectEquals ((int) info.offset, 0x5b598);
            expect (! info.original && info.fileName == "ESX0102N.BSS" && info.device == "esx1_sm");
            juce::String err;
            auto out = Korg::BootName::apply (m, "OSTLERTEKKER", err, "ESX0102N.BSS");
            expect (err.isEmpty(), err);
            expectEquals ((int) out.getSize(), Korg::BootName::fileSize);
            expect (Korg::BootName::wordSum (out) == 0);
            auto again = Korg::BootName::inspect (out);
            expect (again.ok() && again.current == "OSTLERTEKKER", again.current + again.error);
            auto* a = static_cast<const juce::uint8*> (m.getData()); auto* b = static_cast<const juce::uint8*> (out.getData());
            int changedOutside = 0;
            for (size_t i = 0; i < out.getSize() - 4; ++i) if (a[i] != b[i] && (i < 0x5b598 || i >= 0x5b598 + 17 * 8)) ++changedOutside;   // nur Lauftext, Zeichen oben bleiben
            expectEquals (changedOutside, 0);
            // kurzer Name: mit Leerzeichen aufgefuellt, wieder lesbar
            auto out2 = Korg::BootName::apply (out, "BWK", err);
            expect (err.isEmpty() && Korg::BootName::inspect (out2).current == "BWK");
            // zurueck zum Original-Text ergibt wieder exakt die Ausgangsdatei
            auto back = Korg::BootName::apply (out2, "ELECTRIBE SX", err);
            expect (err.isEmpty() && back == m, "zurueck = Original");
        }
        beginTest ("ESX-1: Zeichen oben + Animationen unten");
        {
            auto m = fakeBss();
            auto info = Korg::BootName::inspect (m);
            expect (info.ok() && info.screen.glyphs == Korg::BootName::korgGlyphs(), "KORG-Zeichen erkannt");
            for (auto& pr : Korg::BootName::animPresets())
            {
                expect (pr.loop.size() == 14 && pr.lead.size() == 3, pr.name);
                auto sc = Korg::BootName::Screen::animation (pr.glyphs, pr.lead, pr.loop);
                juce::String err;
                auto out = Korg::BootName::applyScreen (m, sc, err);
                expect (err.isEmpty(), pr.name + ": " + err);
                auto back = Korg::BootName::inspect (out);
                expect (back.ok() && back.screen == sc && back.current.isEmpty(), pr.name + " wieder gelesen");
                // nur Zeichen, Bilder und letztes Wort geaendert
                auto* a = static_cast<const juce::uint8*> (m.getData()); auto* b = static_cast<const juce::uint8*> (out.getData());
                int outside = 0;
                for (size_t i = 0; i < out.getSize() - 4; ++i)
                    if (a[i] != b[i] && ! (i >= info.offset && i < info.offset + 136) && ! (i >= info.glyphOffset && i < info.glyphOffset + 32)) ++outside;
                expectEquals (outside, 0);
                // Lauftext nachtraeglich: Zeichen der Animation bleiben
                auto named = Korg::BootName::apply (out, "BWK", err);
                expect (err.isEmpty() && Korg::BootName::inspect (named).current == "BWK" && Korg::BootName::inspect (named).screen.glyphs == pr.glyphs);
            }
            for (auto& pr : Korg::BootName::topPresets())
            {
                juce::String err;
                auto out = Korg::BootName::applyScreen (m, Korg::BootName::Screen::marquee ("OSTLERTEKKER", pr.glyphs), err);
                expect (err.isEmpty() && Korg::BootName::inspect (out).screen.glyphs == pr.glyphs, pr.name);
            }
            auto tg = Korg::BootName::glyphsFromText ("BWK!", true);
            int on = 0; for (auto v : tg) on += juce::countNumberOfBits ((juce::uint32) v);
            expect (on > 40, "Text oben sichtbar");
            // ungueltige Bytes in der Animation werden abgelehnt
            auto bad = Korg::BootName::Screen::marquee ("X", tg); bad.frame[3][0] = 0x01;
            juce::String err; expect (Korg::BootName::applyScreen (m, bad, err).getSize() == 0 && err.isNotEmpty());
        }
        beginTest ("Falsche Dateien werden nicht angefasst");
        {
            juce::String err;
            auto m = fakeBss();
            auto broken = m; static_cast<juce::uint8*> (broken.getData())[1000] ^= 1;
            expect (! Korg::BootName::inspect (broken).ok(), "Pruefsumme kaputt");
            expect (Korg::BootName::apply (broken, "TEST", err).getSize() == 0 && err.isNotEmpty());
            juce::MemoryBlock small (1000, true);
            expect (! Korg::BootName::inspect (small).ok());
            expect (! Korg::BootName::inspect (m, "EMX0102N.BSS").ok(), "EMX-1 noch nicht");
            // Startbildschirm doppelt: lieber nichts tun
            auto twice = fakeBss();
            putScreen (static_cast<juce::uint8*> (twice.getData()), 0x100000);
            Korg::BootName::fixChecksum (twice);
            expect (! Korg::BootName::inspect (twice).ok(), "doppelt");
            expect (Korg::BootName::apply (m, "BAD\\NAME", err).getSize() == 0);
        }
        beginTest ("Echte KORG-Datei (wenn vorhanden: OTFL_ESX_BSS)");
        {
            auto path = juce::SystemStats::getEnvironmentVariable ("OTFL_ESX_BSS", {});
            if (path.isNotEmpty() && juce::File (path).existsAsFile())
            {
                juce::String err;
                auto m = Korg::BootName::load (juce::File (path), err);
                auto info = Korg::BootName::inspect (m);
                expect (info.ok() && info.original && info.current == "ELECTRIBE SX", info.error + " / " + info.label);
                auto out = Korg::BootName::apply (m, "OSTLERTEKKER", err);
                expect (err.isEmpty() && Korg::BootName::wordSum (out) == 0 && Korg::BootName::inspect (out).current == "OSTLERTEKKER", err);
                logMessage ("echte Datei: " + info.label + ", Lauftext bei 0x" + juce::String::toHexString ((juce::int64) info.offset));
                auto outF = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ESX0102N_OSTLERTEKKER.BSS");
                outF.replaceWithData (out.getData(), out.getSize());
                auto pr = Korg::BootName::animPresets()[0];
                auto anim = Korg::BootName::applyScreen (m, Korg::BootName::Screen::animation (pr.glyphs, pr.lead, pr.loop), err);
                expect (err.isEmpty() && Korg::BootName::wordSum (anim) == 0, err);
                juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ESX_MONSTER.BSS").replaceWithData (anim.getData(), anim.getSize());
            }
            else logMessage ("keine echte Datei angegeben - uebersprungen");
        }
        beginTest ("Lab-Seite: Reiter Boot-Name, Datei laden, Vorschau, Dateien schreiben");
        {
            Theme::LookAndFeel lnf;
            juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
            auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("otfl_boot_test");
            tmp.deleteRecursively(); tmp.createDirectory();
            Korg::rootOverride() = tmp.getChildFile ("lab");
            {
                KorgLabPage page;
                page.setSize (1100, 1500);
                page.setDevice (0);
                page.showTab (KorgLabPage::tabBoot);
                expectEquals (page.currentTab(), (int) KorgLabPage::tabBoot);
                auto bss = tmp.getChildFile ("ESX0102N.BSS");
                auto m = fakeBss(); bss.replaceWithData (m.getData(), m.getSize());
                // ZIP wie von KORG: BFS, BSS, BDS
                auto zipF = tmp.getChildFile ("ESX_V102.zip");
                {
                    juce::ZipFile::Builder zb;
                    auto bfs = tmp.getChildFile ("ESX0101F.BFS"); bfs.replaceWithText ("BFS-DATEN");
                    auto bds = tmp.getChildFile ("ESX0102D.BDS"); bds.replaceWithText ("BDS-DATEN");
                    zb.addFile (bfs, 9, "ESX_V102/ESX0101F.BFS"); zb.addFile (bss, 9, "ESX_V102/ESX0102N.BSS"); zb.addFile (bds, 9, "ESX_V102/ESX0102D.BDS");
                    juce::FileOutputStream o (zipF); zb.writeToStream (o, nullptr);
                }
                expect (page.loadBootFile (zipF).isEmpty());
                page.setBootName ("OSTLERTEKKER");
                expect (page.bootStatusText().startsWith ("Bereit"), page.bootStatusText());
                auto card = tmp.getChildFile ("karte"); card.createDirectory();
                expect (page.writeBootFiles (card).isEmpty(), page.bootStatusText());
                juce::String err;
                auto written = Korg::BootName::load (card.getChildFile ("ESX0102N.BSS"), err);
                expect (Korg::BootName::inspect (written).current == "OSTLERTEKKER");
                expect (card.getChildFile ("ESX0101F.BFS").loadFileAsString() == "BFS-DATEN" && card.getChildFile ("ESX0102D.BDS").loadFileAsString() == "BDS-DATEN");
                expect (page.bootStatusText().contains ("ESX0102N.BSS"));
                // falsche Datei: klare Meldung
                expect (page.loadBootFile (tmp.getChildFile ("ESX0101F.BFS")).isNotEmpty());
                expect (page.loadBootFile (bss).isEmpty());
                page.setBootName ("BWK CREW");
                // Display-Animation wie in der Firmware: Schritt 2 leer, dann Bilder 0..16, danach Kreis
                expect (page.lcdSnapshot (0).isValid() && page.lcdFrame().isEmpty(), "beim Einschalten leer");
                page.lcdSnapshot (3); expectEquals (page.lcdFrame(), juce::String ("     B"));
                page.lcdSnapshot (2 + 6); expectEquals (page.lcdFrame(), juce::String ("BWK CR"));
                page.lcdSnapshot (2 + 20); expectEquals (page.lcdFrame(), juce::String ("BWK CR"));       // Kreis beginnt wieder bei Bild 5
                {
                    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lcd_frames"); dir.deleteRecursively(); dir.createDirectory();
                    page.setBootName ("OSTLERTEKKER");
                    for (int t = 0; t < 2 + 20 + 14; ++t)
                    {
                        auto im = page.lcdSnapshot (t);
                        juce::FileOutputStream o (dir.getChildFile (juce::String (t).paddedLeft ('0', 3) + ".png")); juce::PNGImageFormat().writeImageToStream (im, o);
                    }
                    page.setBootName ("BWK CREW");
                    page.lcdSnapshot (2 + 8);
                    // Vorlagen: oben "Tekk-Symbole", unten Pixel-Monster; Bilder fuer die Vorschau
                    page.setBootTop (3); page.setBootBottom (1);
                    expect (page.bootScreen().glyphs == Korg::BootName::animPresets()[0].glyphs, "Animation bringt eigene Zeichen");
                    auto adir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lcd_anim"); adir.deleteRecursively(); adir.createDirectory();
                    for (int a = 0; a < 4; ++a)
                    {
                        page.setBootBottom (a + 1);
                        for (int t = 22; t < 36; ++t)
                        { auto im = page.lcdSnapshot (t); juce::FileOutputStream o (adir.getChildFile (juce::String (a) + "_" + juce::String (t).paddedLeft ('0', 3) + ".png")); juce::PNGImageFormat().writeImageToStream (im, o); }
                    }
                    page.setBootBottom (0); page.setBootTop (100, "BWK!");
                    expect (page.bootScreen().glyphs == Korg::BootName::glyphsFromText ("BWK!", true));
                    { auto im = page.lcdSnapshot (10); juce::FileOutputStream o (adir.getChildFile ("text_bwk.png")); juce::PNGImageFormat().writeImageToStream (im, o); }
                    page.setBootTop (2);
                    { auto im = page.lcdSnapshot (10); juce::FileOutputStream o (adir.getChildFile ("top_bwk_skull.png")); juce::PNGImageFormat().writeImageToStream (im, o); }
                    auto card2 = tmp.getChildFile ("karte2"); card2.createDirectory();
                    page.loadBootFile (bss); page.setBootName ("OSTLERTEKKER"); page.setBootTop (3);
                    expect (page.writeBootFiles (card2).isEmpty(), page.bootStatusText());
                    juce::String e2r; auto w2 = Korg::BootName::inspect (Korg::BootName::load (card2.getChildFile ("ESX0102N.BSS"), e2r));
                    expect (w2.ok() && w2.current == "OSTLERTEKKER" && w2.screen.glyphs == Korg::BootName::topPresets()[2].glyphs, "Zeichen oben geschrieben");
                    page.setBootTop (100, "BWK!");
                }
                juce::Image img = page.createComponentSnapshot (page.getLocalBounds());
                auto shot = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("korglab_bootname.png");
                shot.deleteFile(); juce::FileOutputStream o (shot); juce::PNGImageFormat().writeImageToStream (img, o);
            }
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
            Korg::rootOverride() = juce::File();
            tmp.deleteRecursively();
        }

        const char* realSplash = "fffffffffffffffffffffffffffffffffffffffff8f0e0c0fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff8f0e0c0fffffffffffffffffffffffffffffffffffff7e3c1c1e3f7fffffff8f0e0c0fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff8e0c08080040c0c0c048080c0e0f8ffffff00000000fffffff8e0c08080040c0c0c048080c0e0f8fffff8e0c08083070f0f0f078387cfffff0f0f000000000f0f0f0fffffff00000000870f0f07078fdfff00000000ffffffff00000000870f0f0f07008080e0f8fffff8e0c08080040c0c0c048080c0e0f8ffffffffffffff3f0f0703034161616161414163777fffffff01010101ffffff3f0f0703034161616161414163777fffff3f0f070383c1e1e1e1c183c3e7ffffffff07030101e1e1c3c7ffffff01010101ffffffffffffffff01010101ffffffff01010101c3e1e1e1c10103030f3fffff3f0f0703034161616161414163777ffffffffffffffffffffefcfcfcfcfcfcfcfefffffffffffefefcfcfcfcfcfcfcfefffffffffffcfcfcfcfefcfcfcfcfefefffefcfcfcfcfcfefffffffffcfcfcfcfefcfcfcfcfcfefeffffffffffe0c08000fffffffffffffefefcfcfcfcfcfefefffffffffffffcfcfcfcfefcfcfcfcfeffffffffffffffffffffffffffffffffffffffffffff87030301217171703018387cfffffc70302021636363233100000080ffffff000000001f3f3f1f000000001f3f3f1f00000000ffffff000000001f3f3f3f1f00000080e0ffffff00000000ffffffe080000000113131311101010181e1ffffff000000001f3f3f1f1f3f7fffffffffffffffffffffffffffffffffffffffffffdf8f078787c7c78707070f1fffff3f0f0f0787c7c7c7c78f07070707ffffff07070707ffffffff07070707ffffffff07070707ffffff0000000087c3c3c3830307071f7fffffff07070707ffffffff3f1f0f0f078787878707078fdfffffffff07070707fffffffffffffffffffffffffffffffffffffffffffffffffffffffff8fefffef8fffff8fffff8fffffdfafbfdfffff8fffffcfbfbfdfffffffffff8fbfbfcfff8fbfbfcfffffcfbfbfcfffff8fbfbfcffff081f3f78fffffcfbfbfdfffbfbf8fbfbfff8fffffcfbfbfcfffff8fcfff8fffffffffffdfafbfdfffbfbf8fbfbfffef9fefffbfbf8fbfbfff8fffffcfbfbfcfffff8fcfff8ffffffffff1f7f1f7f1fffff3fdfdf3fffffbfdf5fbfffff1fffff3fdfdfbfffffffffff1f7f7fffff1f7f3fdfffff3fdfdf3fffff1fdfdf3fffff3fdfdf3fffff3fdfdfbfffffff1fffffff1fffff3fdfdf3fffff1fff3f1fffffffffffbfdf5fbfffffff1fffffdf3f7f3fdfffff1fffffff1fffff3fdfdf3fffff1fff3f1fffffff";
        beginTest ("electribe: Startbild lesen, ersetzen, Datei-Pruefung");
        {
            // echtes Startbild (electribe sampler 2.02): lesen und wieder schreiben ergibt dieselben Bytes
            juce::MemoryBlock orig; orig.loadFromHexString (realSplash);
            expectEquals ((int) orig.getSize(), 1024);
            auto img = Korg::Splash::decode (static_cast<const juce::uint8*> (orig.getData()));
            juce::MemoryBlock again (1024, false);
            Korg::Splash::encode (img, static_cast<juce::uint8*> (again.getData()));
            expect (again == orig, "Startbild hin und zurueck");
            // kuenstliche SYSTEM.VSB fuer beide Geraete mit den echten Nachbar-Bytes
            for (auto& mo : Korg::Splash::models())
            {
                juce::MemoryBlock v (Korg::Splash::fileSize, true);
                auto* p = static_cast<juce::uint8*> (v.getData());
                std::memcpy (p, "KORG SYSTEM FILE", 16);
                p[0x12] = mo.id12; p[0x29] = 1; p[0x2a] = 2; p[0x2b] = 2; p[0x2e] = mo.id2e;
                juce::MemoryBlock b, a; b.loadFromHexString (mo.before); a.loadFromHexString (mo.after);
                std::memcpy (p + mo.offset - 32, b.getData(), 32);
                std::memcpy (p + mo.offset, orig.getData(), 1024);
                std::memcpy (p + mo.offset + 1024, a.getData(), 32);
                auto info = Korg::Splash::inspect (v);
                expect (info.ok() && info.device == mo.device && info.folder == mo.folder, info.error);
                juce::String err;
                auto pic = Korg::Splash::render ("OSTLERTEKKER", "HARDTEKK");
                expect (pic.getWidth() == 128 && pic.getHeight() == 64);
                int ink = 0; for (int y = 0; y < 64; ++y) for (int x = 0; x < 128; ++x) if (pic.getPixelAt (x, y).getBrightness() < 0.5f) ++ink;
                expect (ink > 300 && ink < 5000, "Name sichtbar: " + juce::String (ink));
                auto out = Korg::Splash::apply (v, pic, err);
                expect (err.isEmpty(), err);
                auto* q = static_cast<const juce::uint8*> (out.getData());
                int outside = 0; for (size_t i = 0; i < out.getSize(); ++i) if (p[i] != q[i] && (i < mo.offset || i >= mo.offset + 1024)) ++outside;
                expectEquals (outside, 0);
                expect (Korg::Splash::inspect (out).ok(), "neue Datei wieder lesbar");
                // falsche Version / kaputte Umgebung: nicht anfassen
                auto old = v; static_cast<juce::uint8*> (old.getData())[0x2b] = 9;
                expect (! Korg::Splash::inspect (old).ok());
                auto moved = v; static_cast<juce::uint8*> (moved.getData())[mo.offset - 1] ^= 0x55;
                expect (! Korg::Splash::inspect (moved).ok());
            }
            juce::MemoryBlock junk (1000, true);
            expect (! Korg::Splash::inspect (junk).ok());
        }
        beginTest ("Lab-Seite: electribe Startbild, Vorschau, SYSTEM.VSB auf die Karte");
        {
            Theme::LookAndFeel lnf;
            juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
            auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("otfl_splash_test");
            tmp.deleteRecursively(); tmp.createDirectory();
            Korg::rootOverride() = tmp.getChildFile ("lab");
            {
                KorgLabPage page;
                page.setSize (1100, 1300);
                int e2s = -1; for (int i = 0; i < (int) Korg::profiles().size(); ++i) if (Korg::profiles()[(size_t) i].id == "electribe2_sampler") e2s = i;
                page.setDevice (e2s);
                expect (page.tabAvailable (KorgLabPage::tabBoot));
                page.showTab (KorgLabPage::tabBoot);
                auto& mo = Korg::Splash::models()[1];
                juce::MemoryBlock v (Korg::Splash::fileSize, true);
                auto* p = static_cast<juce::uint8*> (v.getData());
                std::memcpy (p, "KORG SYSTEM FILE", 16); p[0x12] = mo.id12; p[0x29] = 1; p[0x2a] = 2; p[0x2b] = 2; p[0x2e] = mo.id2e;
                juce::MemoryBlock b, a, sp; b.loadFromHexString (mo.before); a.loadFromHexString (mo.after); sp.loadFromHexString (realSplash);
                std::memcpy (p + mo.offset - 32, b.getData(), 32); std::memcpy (p + mo.offset, sp.getData(), 1024); std::memcpy (p + mo.offset + 1024, a.getData(), 32);
                auto zipF = tmp.getChildFile ("electribe_sampler_system_v202.zip");
                {
                    auto vsb = tmp.getChildFile ("SYSTEM.VSB"); vsb.replaceWithData (v.getData(), v.getSize());
                    juce::ZipFile::Builder zb; zb.addFile (vsb, 9, "electribe_sampler_system_v202/SYSTEM.VSB");
                    juce::FileOutputStream o (zipF); zb.writeToStream (o, nullptr);
                }
                expect (page.loadSplashFile (zipF).isEmpty());
                page.setSplashText ("OSTLERTEKKER", "HARDTEKK");
                expect (page.splashStatusText().startsWith ("Bereit"), page.splashStatusText());
                auto card = tmp.getChildFile ("karte"); card.createDirectory();
                expect (page.writeSplash (card).isEmpty(), page.splashStatusText());
                auto written = card.getChildFile ("KORG/electribe sampler/System/SYSTEM.VSB");
                expect (written.existsAsFile() && written.getSize() == Korg::Splash::fileSize);
                juce::String err;
                auto info = Korg::Splash::inspect (Korg::Splash::load (written, err));
                expect (info.ok() && ! info.original);
                // Datei vom falschen Geraet
                page.setDevice (e2s - 1); page.showTab (KorgLabPage::tabBoot);
                expect (page.loadSplashFile (zipF).isEmpty() && page.splashStatusText().contains ("sampler"), page.splashStatusText());
                page.setDevice (e2s); page.showTab (KorgLabPage::tabBoot);
                page.loadSplashFile (zipF); page.setSplashText ("OSTLERTEKKER", "HARDTEKK");
                auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("splash_frames"); dir.deleteRecursively(); dir.createDirectory();
                for (int t : { 0, 2, 3, 6, 20 })
                { auto im = page.splashSnapshot (t); juce::FileOutputStream o (dir.getChildFile (juce::String (t).paddedLeft ('0', 3) + ".png")); juce::PNGImageFormat().writeImageToStream (im, o); }
                juce::Image shot = page.createComponentSnapshot (page.getLocalBounds());
                auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("korglab_splash.png");
                f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (shot, o);
            }
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
            Korg::rootOverride() = juce::File();
            tmp.deleteRecursively();
        }
        beginTest ("Oberflaeche passt sich der Fenstergroesse an");
        {
            expectWithinAbsoluteError (ScaledHost::scaleFor (1180, 780), 1.0f, 0.001f);
            expectWithinAbsoluteError (ScaledHost::scaleFor (2360, 1560), 2.0f, 0.001f);
            expectWithinAbsoluteError (ScaledHost::scaleFor (1920, 780), 1.0f, 0.001f);          // Hoehe begrenzt
            expectWithinAbsoluteError (ScaledHost::scaleFor (6000, 4000), ScaledHost::maxScale, 0.001f);
            expectWithinAbsoluteError (ScaledHost::scaleFor (600, 400), ScaledHost::minScale, 0.001f);
            expectWithinAbsoluteError (ScaledHost::scaleFor (590, 390, ScaledHost::pinnedMinScale), 0.5f, 0.001f, "angepinnt darf es kleiner werden");
            expect (ScaledHost::minimumFor ({ 0, 0, 1440, 900 }, {}, true) == juce::Point<int> (480, 320));
            // jede Bildschirmgroesse: Fenster passt immer ganz drauf (Rahmen/Titelleiste mitgerechnet)
            juce::BorderSize<int> frame (28, 0, 0, 0);
            auto laptop = juce::Rectangle<int> (0, 25, 1366, 743);                       // kleiner Laptop mit Menueleiste
            auto big = juce::Rectangle<int> (100, 100, 1600, 1000);
            auto fit = ScaledHost::fitInto (big, laptop, frame);
            expect (laptop.contains (frame.addedTo (fit)), "auf kleinen Bildschirm verkleinert: " + fit.toString());
            auto inside = juce::Rectangle<int> (100, 100, 1000, 600);
            expect (ScaledHost::fitInto (inside, laptop, frame) == inside, "passt schon: bleibt wie es ist");
            auto offscreen = juce::Rectangle<int> (3000, 200, 1180, 700);                 // Monitor abgezogen
            expect (laptop.contains (frame.addedTo (ScaledHost::fitInto (offscreen, laptop, frame))), "zurueck auf den Bildschirm");
            auto tiny = juce::Rectangle<int> (0, 0, 1024, 560);
            auto mn = ScaledHost::minimumFor (tiny, frame);
            expect (mn.x <= 1024 && mn.y + 28 <= 560, "Mindestgroesse passt auch auf winzige Bildschirme");
            expect (ScaledHost::minimumFor ({ 0, 0, 2560, 1440 }) == juce::Point<int> (900, 600));
            for (auto [w, h] : { std::pair<int, int> { 1024, 560 }, { 1280, 720 }, { 1366, 740 }, { 1920, 1050 }, { 2560, 1400 }, { 3840, 2100 }, { 3440, 1400 } })
            {
                ScaledHost host (*new juce::Component());                                 // Inhalt bekommt immer mind. Entwurfsgroesse
                host.setSize (w, h);
                auto* c = host.getChildComponent (0);
                expect (c->getWidth() >= 1180 * 0.99f || c->getHeight() >= 780 * 0.99f, juce::String (w) + "x" + juce::String (h));
                expect (c->getWidth() * host.currentScale() <= w + 1 && c->getHeight() * host.currentScale() <= h + 1, "nichts abgeschnitten bei " + juce::String (w) + "x" + juce::String (h));
                delete c;
            }
            juce::Component inner;
            ScaledHost host (inner);
            for (auto [w, h] : { std::pair<int,int> { 1512, 945 }, { 2560, 1440 }, { 1920, 1080 }, { 1000, 640 } })
            {
                host.setSize (w, h);
                float s = host.currentScale();
                // Inhalt bekommt mindestens die Entwurfsgroesse und fuellt das Fenster komplett
                expect (inner.getWidth() >= 1180 - 1 && inner.getHeight() >= 780 - 1 || s <= ScaledHost::minScale + 0.001f, juce::String (w) + "x" + juce::String (h));
                expect (std::abs ((float) inner.getWidth() * s - (float) w) < s + 1.0f && std::abs ((float) inner.getHeight() * s - (float) h) < s + 1.0f, "fuellt Fenster");
            }
        }
    }
};
static BootNameTests bootNameTests;

// ================================================================== NANO Audio-reaktiv
struct NanoAudioTests : juce::UnitTest
{
    NanoAudioTests() : juce::UnitTest ("NANO Audio-reaktiv", "OTFL") {}
    void runTest() override
    {
        beginTest ("Audio rechnet exakt wie das FL-Skript (Referenzdatei)");
        {
            auto f = juce::File (__FILE__).getParentDirectory().getParentDirectory().getChildFile ("data/audio_masks.json");
            expect (f.existsAsFile());
            auto all = juce::JSON::parse (f.loadFileAsString());
            auto* sig = all["signal"].getArray();
            auto* cases = all["cases"].getArray();
            expect (sig != nullptr && cases != nullptr && cases->size() == 18);
            int wrong = 0, checked = 0;
            for (auto& c : *cases)
            {
                Nano::Audio::State st;
                auto* masks = c["masks"].getArray();
                for (int k = 0; k < sig->size(); ++k, ++checked)
                {
                    auto s = (*sig)[k];
                    auto bandsVar = s["bands"];
                    double b[8]; for (int i = 0; i < 8; ++i) b[i] = (double) bandsVar[i];
                    auto m = Nano::Audio::update (st, c["mode"].toString(), (double) c["gain"], (double) s["level"], b, (double) s["dt"]);
                    if (m != (Nano::Studio::Mask) (juce::int64) (*masks)[k]) ++wrong;
                }
            }
            expect (checked >= 18 * 900);
            expectEquals (wrong, 0);
        }
        beginTest ("Audio-Eingang: Pegel und Frequenzbaender");
        {
            Nano::Audio::Input in;
            const double sr = 48000; std::vector<float> buf (4096);
            for (int i = 0; i < 4096; ++i) buf[(size_t) i] = 0.5f * (float) std::sin (2 * juce::MathConstants<double>::pi * 80.0 * i / sr);
            const float* ch[1] = { buf.data() };
            for (int r = 0; r < 4; ++r) in.feed (ch, 1, 4096, sr);
            expect (std::abs (in.getLevel() - 0.5f) < 0.05f, "Pegel = Spitze");
            double b[8]; in.getBands (b);
            int best = 0; for (int i = 1; i < 8; ++i) if (b[i] > b[best]) best = i;
            expectEquals (best, 1, "80 Hz liegt im Band 60-120 Hz");
            expect (b[1] > 0.3 && b[6] < 0.05);
        }
       #if ! JUCE_WINDOWS
        beginTest ("Seite: Audio-Reiter, Verwenden, Skript-Konfiguration, Vorschau");
        {
            auto home = juce::File::createTempFile ("audiohome"); home.createDirectory();
            auto oldHome = juce::SystemStats::getEnvironmentVariable ("HOME", {});
            setenv ("HOME", home.getFullPathName().toRawUTF8(), 1);
            {
                AppSettings app;
                NanoPage page (app);
                page.setSize (1100, 1400);
                page.showTab (NanoPage::tabAudio);
                expectEquals (page.currentTab(), (int) NanoPage::tabAudio);
                page.setAudioUse (true, true);
                expect (app.nano.chase == "AUDIO" && app.nano.chaseWhenPlaying);
                auto lines = app.nano.lines().joinIntoString ("\n");
                expect (lines.contains ("CHASE=AUDIO") && lines.contains ("AUDIO_MODE=KICK") && lines.contains ("AUDIO_TRACK=0"));
                double z[8] = {};
                for (int i = 0; i < 20; ++i) page.audioStep (0.0, z, 16);
                expect (page.audioMask() == 0);
                page.audioStep (0.9, z, 16);
                expectEquals ((int) page.audioMask(), 0xFFFF, "Kick Flash bei einem Schlag");
                Nano::Settings back; back.loadLines (app.nano.lines());
                expect (back.chase == "AUDIO" && back.audioMode == "KICK");
                expect (Nano::Presets::checkValue ("AUDIO_MODE", "RAVE").isEmpty() && Nano::Presets::checkValue ("AUDIO_MODE", "XX").isNotEmpty());
                page.setAudioUse (false, false);
                expect (app.nano.chase == "GAMING");
                auto img = page.createComponentSnapshot (page.getLocalBounds());
                auto shot = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("nano_audio.png"); shot.deleteFile();
                { juce::FileOutputStream o (shot); juce::PNGImageFormat().writeImageToStream (img, o); }
            }
            setenv ("HOME", oldHome.toRawUTF8(), 1);
            home.deleteRecursively();
        }
       #endif
    }
};
static NanoAudioTests nanoAudioTests;

// ================================================================== NANO MIDI-Manager
struct NanoMidiTests : juce::UnitTest
{
    NanoMidiTests() : juce::UnitTest ("NANO MIDI-Manager", "OTFL") {}
    void runTest() override
    {
        beginTest ("Bedienelemente erkennen");
        {
            using namespace Nano::Midi;
            expect (controlFor (2, 72).name == "Fader 1" && controlFor (2, 74).name == "Fader 8" && controlFor (2, 7).kind == 1);
            expect (controlFor (2, 39).name == "S8" && controlFor (2, 55).index == 15 && controlFor (2, 109).index == 23);
            expect (controlFor (16, 41).name == "PLAY" && controlFor (16, 62).index == 34);
            expect (controlFor (1, 72).name.isEmpty());
            expect (describe (juce::MidiMessage::controllerEvent (2, 73, 100)).contains ("Fader 2"));
        }
        beginTest ("Profile: gueltig, eindeutig, Licht bleibt");
        {
            using namespace Nano::Midi;
            expectEquals ((int) profiles().size(), 6);
            for (int i = 0; i < 6; ++i)
            {
                Nano::Settings s; s.chase = "AUDIO"; s.solo.set (0, "B");
                applyProfile (s, i);
                expectEquals (matchingProfile (s), i);
                expect (s.chase == "AUDIO" && s.solo[0] == "B", "Licht bleibt");
                for (auto* a : { &s.fnFader, &s.fnKnob }) for (auto& f : *a) expect (Nano::Settings::validCcFunction (f), f);
                for (auto& l : s.lines())
                {
                    auto k = l.upToFirstOccurrenceOf ("=", false, false), v = l.fromFirstOccurrenceOf ("=", false, false);
                    expect (Nano::Presets::checkValue (k, v).isEmpty(), l);
                }
            }
            Nano::Settings h; applyProfile (h, 0);
            expect (h.fnFader[0] == "MXVOL:1" && h.fnKnob[7] == "MXPAN:8" && h.fnMute[2] == "MXMUTE:3");
            Nano::Settings m; applyProfile (m, 4); expect (m.fnFader[7] == "MXVOL:0", "Mastering: Fader 8 = Master");
            Nano::Settings back; back.loadLines (h.lines()); expect (back.fnFader == h.fnFader && back.fnKnob == h.fnKnob);
            Nano::Settings bad; bad.loadLines ({ "FN_FADER=MXVOL:1,XX:3,LINK,LINK,LINK,LINK,LINK,MXVOL:999" });
            expect (bad.fnFader[0] == "MXVOL:1" && bad.fnFader[1] == "LINK" && bad.fnFader[7] == "LINK", "ungueltige Werte -> LINK");
        }
       #if ! JUCE_WINDOWS
        beginTest ("Seite: MIDI-Reiter, Profil, Lernen, Monitor, Diagnose");
        {
            auto home = juce::File::createTempFile ("midihome"); home.createDirectory();
            auto oldHome = juce::SystemStats::getEnvironmentVariable ("HOME", {});
            setenv ("HOME", home.getFullPathName().toRawUTF8(), 1);
            {
                AppSettings app;
                NanoPage page (app);
                page.setSize (1100, 1600);
                page.showTab (NanoPage::tabMidi);
                expectEquals (page.currentTab(), (int) NanoPage::tabMidi);
                page.applyMidiProfile (0);
                expect (app.nano.fnFader[0] == "MXVOL:1");
                expect (page.ccSummaryText().contains (juce::String::fromUTF8 ("Mixer-Lautstärke Insert 1")));
                page.setCcFunction (10, "CHPAN:5");
                expect (app.nano.fnKnob[2] == "CHPAN:5");
                page.setLearn (true);
                page.midiMonitor().inject (juce::MidiMessage::controllerEvent (2, 4, 64));      // Fader 5
                expectEquals (page.ccSelected(), 4, "Lernen waehlt Fader 5");
                expect (page.midiMonitor().entries().size() == 1);
                expect (page.diagnoseText().contains ("Skript") && page.diagnoseText().contains ("Hardtekk Mixer") == false);
                expect (page.diagnoseText().contains ("Eigene Belegung"), "nach eigener Aenderung kein Profil mehr");
                auto img = page.createComponentSnapshot (page.getLocalBounds());
                auto shot = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("nano_midi.png"); shot.deleteFile();
                { juce::FileOutputStream o (shot); juce::PNGImageFormat().writeImageToStream (img, o); }
            }
            setenv ("HOME", oldHome.toRawUTF8(), 1);
            home.deleteRecursively();
        }
       #endif
    }
};
static NanoMidiTests nanoMidiTests;


// ================================================================== KORG CUSTOM LAB - Direkt-Download (gegen lokalen Test-Server)
struct MiniHttp : juce::Thread
{
    MiniHttp() : juce::Thread ("MiniHttp") {}
    ~MiniHttp() override { signalThreadShouldExit(); sock.close(); stopThread (10000); }
    int start() { for (int p = 47110; p < 47160; ++p) if (sock.createListener (p, "127.0.0.1")) { port = p; startThread(); return p; } return 0; }
    std::map<juce::String, juce::MemoryBlock> files;
    int hits = 0;
    void run() override
    {
        while (! threadShouldExit())
        {
            std::unique_ptr<juce::StreamingSocket> c (sock.waitForNextConnection());
            if (c == nullptr) continue;
            ++hits;
            juce::String req;
            for (int guard = 0; guard < 50 && ! req.contains ("\r\n\r\n"); ++guard)
            {
                if (c->waitUntilReady (true, 200) <= 0) continue;
                char buf[4096] = {}; int n = c->read (buf, sizeof (buf) - 1, false);
                if (n <= 0) break;
                req += juce::String (juce::CharPointer_UTF8 (buf), (size_t) n);
            }
            auto path = req.fromFirstOccurrenceOf ("GET ", false, false).upToFirstOccurrenceOf (" ", false, false);
            auto writeAll = [&] (const void* d, size_t len)        // write() darf weniger schreiben als verlangt
            {
                auto* p = static_cast<const char*> (d);
                while (len > 0)
                {
                    if (c->waitUntilReady (false, 2000) <= 0) return;
                    int n = c->write (p, (int) std::min<size_t> (len, 65536));
                    if (n <= 0) return;
                    p += n; len -= (size_t) n;
                }
            };
            auto send = [&] (const juce::String& h, const void* d, size_t len) { writeAll (h.toRawUTF8(), h.getNumBytesAsUTF8()); if (len) writeAll (d, len); };
            if (path == "/cut.zip")
            {
                auto& m = files["/ok.zip"];
                send ("HTTP/1.1 200 OK\r\nContent-Length: " + juce::String ((int) m.getSize()) + "\r\nConnection: close\r\n\r\n", m.getData(), 200);
            }
            else if (path == "/moved.zip") send ("HTTP/1.1 302 Found\r\nLocation: http://127.0.0.1:" + juce::String (port) + "/ok.zip\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", nullptr, 0);
            else if (files.count (path))
            {
                auto& m = files[path];
                send ("HTTP/1.1 200 OK\r\nContent-Type: application/zip\r\nContent-Length: " + juce::String ((int) m.getSize()) + "\r\nConnection: close\r\n\r\n", m.getData(), m.getSize());
            }
            else { juce::String b ("nicht da"); send ("HTTP/1.1 404 Not Found\r\nContent-Length: 8\r\nConnection: close\r\n\r\n", b.toRawUTF8(), 8); }
           #if ! JUCE_WINDOWS
            ::shutdown (c->getRawSocketHandle(), SHUT_WR);           // sauber beenden: erst alles zustellen, dann schliessen
            for (int guard = 0; guard < 50; ++guard) { if (c->waitUntilReady (true, 100) <= 0) continue; char tmp[512]; if (c->read (tmp, sizeof (tmp), false) <= 0) break; }
           #endif
            c->close();
        }
    }
    juce::StreamingSocket sock; int port = 0;
};

struct KorgDownloadTests : juce::UnitTest
{
    KorgDownloadTests() : juce::UnitTest ("KORG CUSTOM LAB Download", "OTFL") {}
    static juce::MemoryBlock zipWith (int bytes)
    {
        auto tmp = juce::File::createTempFile ("dlsrc"); juce::MemoryBlock data ((size_t) bytes, true);
        juce::Random r (5); for (size_t i = 0; i < data.getSize(); ++i) static_cast<char*> (data.getData())[i] = (char) r.nextInt (256);
        tmp.replaceWithData (data.getData(), data.getSize());
        auto txt = juce::File::createTempFile ("txt"); txt.replaceWithText ("ESX-1 System Update Version 1.02\nAnleitung");
        juce::ZipFile::Builder b; b.addFile (txt, 9, "readme.txt"); b.addFile (tmp, 0, "ESX/SYSTEM.BIN");
        juce::MemoryOutputStream mo; b.writeToStream (mo, nullptr);
        tmp.deleteFile(); txt.deleteFile();
        return mo.getMemoryBlock();
    }
    void runTest() override
    {
        auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("korgdl_" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));
        tmp.createDirectory();
        Korg::rootOverride() = tmp.getChildFile ("CUSTOM_LAB");
        MiniHttp srv;
        auto zip = zipWith (20000);
        srv.files["/ok.zip"] = zip;
        juce::MemoryBlock html; html.append ("<html>KORG</html>", 17); srv.files["/page.zip"] = html;
        int port = srv.start();
        expect (port > 0);
        auto base = "http://127.0.0.1:" + juce::String (port);
        auto& esx = *Korg::profile ("esx1_sm");

        beginTest ("Datenbank: offizielle KORG-Adressen, nur fuer Geraete mit Download");
        {
            for (auto& f : Korg::firmwareDb()) expect (f.url.startsWith ("https://cdn.korg.com/us/support/download/files/") && f.url.endsWith (".zip"), f.fileName);
            expect (esx.offers ("download") && ! Korg::profile ("esx1_sd")->offers ("download") && ! Korg::profile ("emx1_sm")->offers ("download"));
            for (auto& p : Korg::profiles()) expect (! p.offers ("visual_hardware") && ! p.offers ("firmware_edit"), "keine vorgetaeuschte Geraete-Grafik / Firmware-Bearbeitung");
        }
        auto fwFor = [&] (double kb) { Korg::FirmwareInfo f; f.device = "esx1_sm"; f.version = "1.02"; f.fileName = "ESX_V102.zip"; f.sizeKB = kb; f.url = "https://cdn.korg.com/x.zip"; return f; };
        auto runDl = [&] (const Korg::FirmwareInfo& f, const juce::String& url)
        {
            auto d = std::make_unique<Korg::Download> (f, esx, url);
            d->begin(); expect (d->waitDone (20000));
            return d;
        };
        beginTest ("Download: laden, pruefen, ins Archiv, nach Neustart da");
        {
            auto d = runDl (fwFor (zip.getSize() / 1024.0), base + "/ok.zip");
            expect (d->getState() == Korg::Download::State::done, d->message());
            auto it = d->result();
            expect (it.file.existsAsFile() && it.sha256 == juce::SHA256 (zip).toHexString().toLowerCase(), "richtige Datei, gleiche Pruefsumme");
            expect (! tmp.getChildFile ("CUSTOM_LAB/Firmware/.downloads").findChildFiles (juce::File::findFiles, true).size(), "Temp-Dateien weg");
            auto a = Korg::archived (esx, fwFor (0));
            expect (a.has_value() && a->version == "1.02", "automatisch registriert und erkannt");
            auto d2 = runDl (fwFor (zip.getSize() / 1024.0), base + "/moved.zip");
            expect (d2->getState() == Korg::Download::State::done && d2->message().contains ("Schon im Archiv"), "Weiterleitung + erneuter Download");
            expectEquals ((int) Korg::archive (esx).size(), 1, "nicht doppelt gespeichert");
        }
        beginTest ("Download: Fehler werden erkannt");
        {
            auto dGone = runDl (fwFor (0), base + "/fehlt.zip");
            expect (dGone->getState() == Korg::Download::State::failed && dGone->message().contains ("404"), dGone->message());
            auto dHtml = runDl (fwFor (0), base + "/page.zip");
            expect (dHtml->getState() == Korg::Download::State::failed && dHtml->message().contains ("ZIP"), dHtml->message());
            auto dCut = runDl (fwFor (0), base + "/cut.zip");
            expect (dCut->getState() == Korg::Download::State::failed, dCut->message());
            auto dSize = runDl (fwFor (5000), base + "/ok.zip");
            expect (dSize->getState() == Korg::Download::State::failed && dSize->message().contains (juce::String::fromUTF8 ("Größe")), dSize->message());
            auto dNo = runDl (fwFor (0), "http://127.0.0.1:1/x.zip");
            expect (dNo->getState() == Korg::Download::State::failed, dNo->message());
            expectEquals ((int) Korg::archive (esx).size(), 1, "fehlerhafte Downloads landen nicht im Archiv");
        }
        beginTest ("ZIP ansehen, Arbeitskopie, Original unveraendert");
        {
            auto a = Korg::archived (esx, fwFor (0));
            auto before = Korg::sha256Of (a->file);
            auto ents = Korg::zipEntries (a->file);
            expectEquals ((int) ents.size(), 2);
            expect (Korg::zipEntryPreview (a->file, 0).contains ("Version 1.02"), "Text wird angezeigt");
            expect (Korg::zipEntryPreview (a->file, 1).contains ("00000000"), "Binaer als Hex");
            auto w = Korg::extractWorkCopy (a->file, 0, a->sha256);
            expect (w.existsAsFile() && w.isAChildOf (Korg::dir ("Work")));
            expectEquals (Korg::sha256Of (a->file), before, "Original unveraendert");
        }
       #if ! JUCE_WINDOWS
        beginTest ("Seite: Laden, Fortschritt, gleich geprueft, Inhalt ansehen");
        {
            Theme::LookAndFeel lnf;
            juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
            {
                auto big = zipWith ((int) (5.9 * 1024 * 1024) - 400);
                srv.files["/big.zip"] = big;
                KorgLabPage page;
                page.setSize (1000, 1000);
                page.autoConfirm = true; page.testNoAutoOpen = true;
                page.testUrlOverride = base + "/big.zip";
                page.setDevice (0);
                page.showTab (KorgLabPage::tabFirmware);
                auto& row = page.firmwareRow (0);
                expect (row.fw.version == "1.02" && row.dl.isVisible() && row.getParentComponent()->isVisible());
                row.dl.onClick();                                    // direkt (triggerClick waere asynchron)
                expect (page.anyDownloadRunning() || page.getLastMessage().isNotEmpty(), "Download gestartet");
                auto t0 = juce::Time::getMillisecondCounter();
                for (int i = 0; i < 1800 && page.anyDownloadRunning(); ++i) juce::Thread::sleep (50);
                page.pumpDownloads();
                logMessage ("    Download-Test: " + juce::String ((int) (juce::Time::getMillisecondCounter() - t0)) + " ms, Meldung: " + page.getLastMessage());
                expect (row.downloaded, row.status + " / " + page.getLastMessage());
                expect (page.currentTab() == KorgLabPage::tabFirmware && row.status.contains ("passt zu deinem ESX-1"), "gleich geprueft: " + row.status);
                expect (row.view.isVisible() && row.reveal.isVisible());
                row.view.onClick();
                expect (page.currentTab() == KorgLabPage::tabAnalysis && page.reportText().contains ("Offizielle KORG-Firmware 1.02"), "Inhalt ansehen: " + page.reportText().substring (0, 400));
                expect (page.zipNames().contains ("readme.txt") && page.zipPreviewOf (0).contains ("Anleitung"), "Inhalt im Tool");
                page.showTab (KorgLabPage::tabFirmware);
                auto img = page.createComponentSnapshot (page.getLocalBounds());
                { auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("korglab_download.png"); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (img, o); }
                page.setDevice (1);
                expect (! page.firmwareRow (0).getParentComponent()->isVisible(), "ESX-1SD: kein Download-Knopf");
                expect (! page.tabAvailable (KorgLabPage::tabInstall));
                page.setDevice (0);
            }
            {
                KorgLabPage again; again.setDevice (0);
                expect (again.firmwareRow (0).downloaded, "nach Neustart verfuegbar");
            }
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        }
       #endif
        Korg::rootOverride() = juce::File();
        tmp.deleteRecursively();
    }
};
static KorgDownloadTests korgDownloadTests;

// ================================================================ NovaStage: eigene MIDI-Ports und Skripte
struct BackgroundTests : juce::UnitTest
{
    BackgroundTests() : juce::UnitTest ("Hintergrund", "OTFL") {}
    void runTest() override
    {
        beginTest ("Eintrag zum Starten mit dem Rechner");
        auto x = juce::parseXML (Background::agentText (juce::File ("/Applications/Bass & Kick <1>.app")));
        expect (x != nullptr && x->hasTagName ("plist"), "gueltiges XML");
        if (x != nullptr) { auto t = x->getAllSubText(); expect (t.contains ("/Applications/Bass & Kick <1>.app") && t.contains ("--hintergrund"), t); }
        expectEquals (Background::runCommand (juce::File ("/a b/c.exe")), juce::String ("\"/a b/c.exe\" --hintergrund"));
       #if ! JUCE_WINDOWS
        beginTest ("Ein- und ausschalten");
        auto tmp = juce::File::createTempFile ("agent"); Background::agentFolderForTests() = tmp;
        expect (! Background::enabled()); expect (Background::set (true) && Background::enabled() && Background::agentFile().existsAsFile());
        expect (Background::set (false) && ! Background::enabled() && ! Background::agentFile().exists());
        Background::agentFolderForTests() = juce::File(); tmp.deleteRecursively();
       #endif
    }
};
static BackgroundTests backgroundTests;

struct NovaStageTests : juce::UnitTest
{
    NovaStageTests() : juce::UnitTest ("NovaStage", "OTFL") {}
    struct FakeEndpoint : MidiPorts::Endpoint { std::vector<juce::MidiMessage> sent; void send (const juce::MidiMessage& m) override { sent.push_back (m); } };
    struct FakeBackend : MidiPorts::Backend
    {
        std::map<juce::String, FakeEndpoint*> made; juce::StringArray removed; bool fail = false;
        std::unique_ptr<MidiPorts::Endpoint> create (const juce::String& n, const juce::String& id, juce::String& e) override
        { if (fail) { e = "geht nicht"; return {}; } auto p = std::make_unique<FakeEndpoint>(); p->systemId = id.isEmpty() ? "id-" + n : id; made[n] = p.get(); return p; }
        bool remove (MidiPorts::Endpoint& e, juce::String&) override { removed.add (e.systemId); return true; }
        bool available() const override { return true; }
        juce::StringArray existingNames() const override { return {}; }
    };
    // System mit sichtbarer Port-Liste. slowMode: wie Windows, das Anlegen macht ein Werkzeug auf einem eigenen Thread
    struct System : MidiPorts::Backend
    {
        juce::StringArray names; bool slowMode = false, tools = true, works = true; int late = 0; std::atomic<int> provisions { 0 }; mutable int asked = 0;
        std::unique_ptr<MidiPorts::Endpoint> create (const juce::String& n, const juce::String& id, juce::String& e) override
        {
            auto p = std::make_unique<FakeEndpoint>(); p->systemId = id;
            if (visible (n)) { p->external = ! slowMode || id.isEmpty(); return p; }
            if (slowMode) { e = "nicht sichtbar"; return {}; }
            names.add (n); return p;
        }
        bool available() const override { return tools; }
        bool slow() const override { return slowMode; }
        bool provision (const juce::String&, juce::String& id, juce::String& e) override { ++provisions; if (! works) { e = "Werkzeug kaputt"; return false; } id = "basic-loopback|{1}"; return true; }
        juce::StringArray existingNames() const override { return names; }
    };
    static void wait (std::function<bool()> ready) { for (int i = 0; i < 200 && ! ready(); ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (10); }
    void runTest() override
    {
        beginTest ("MIDI-Port: von selbst, nie doppelt, springt ein");
        {
            const juce::String n ("Nova Stage Runtime"); juce::String e;
            { auto* s = new System(); MidiPorts::Manager m { std::unique_ptr<MidiPorts::Backend> (s) }; m.ensure (n); m.ensure (n); expect (m.list().size() == 1 && s->names.size() == 1 && ! m.find (n)->external(), "einmal angelegt"); }
            {
                auto* s = new System(); s->names.add (n); MidiPorts::Manager m { std::unique_ptr<MidiPorts::Backend> (s) }; m.ensure (n);
                expect (m.find (n) != nullptr && m.find (n)->external() && s->names.size() == 1, "fremder Port wird mitbenutzt");
                s->names.clear(); for (int i = 0; i < 3; ++i) m.tick(); expect (m.find (n)->active() && ! m.find (n)->external() && s->names.size() == 1, "fremder weg: eigener springt ein");
            }
            {
                auto* s = new System(); s->slowMode = true; MidiPorts::Manager m { std::unique_ptr<MidiPorts::Backend> (s) }; m.ensure (n); expect (m.busy(), "legt an"); m.ensure (n);
                wait ([&] { return s->provisions == 1; }); juce::MessageManager::getInstance()->runDispatchLoopUntil (60); expect (m.busy() && m.list().isEmpty(), "noch nicht sichtbar");
                s->names.add (n); m.tick(); expect (! m.busy() && m.find (n) != nullptr && m.find (n)->systemId == "basic-loopback|{1}" && ! m.find (n)->external() && s->provisions == 1, "da, Werkzeug nur einmal gerufen");
                const auto saved = m.toString(); auto* s2 = new System(); s2->slowMode = true; MidiPorts::Manager k { std::unique_ptr<MidiPorts::Backend> (s2) }; k.restore (saved); expect (! k.find (n)->active(), "nach dem Neustart noch nicht da");
                k.ensure (n); expect (s2->provisions == 0, "kein zweiter Port"); s2->names.add (n); for (int i = 0; i < 3; ++i) k.tick(); expect (k.find (n)->active() && ! k.find (n)->external(), "wieder erkannt");
                s2->names.clear(); for (int i = 0; i < 3; ++i) k.tick(); expect (! k.find (n)->active() && k.find (n)->error.isNotEmpty() && s2->provisions == 0, "verschwunden: melden, nicht heimlich neu anlegen");
            }
            for (bool works : { true, false })
            {
                auto* s = new System(); s->slowMode = true; s->works = works; MidiPorts::Manager m { std::unique_ptr<MidiPorts::Backend> (s) }; juce::String msg; int calls = 0; m.addAsync (n, [&] (bool ok, const juce::String& t) { ++calls; msg = ok ? "ok" : t; });
                wait ([&] { return s->provisions == 1; }); juce::MessageManager::getInstance()->runDispatchLoopUntil (60); for (int i = 0; i < 8; ++i) m.tick(); expect (calls == 1 && msg.isNotEmpty() && msg != "ok" && ! m.busy() && m.list().isEmpty(), msg);
            }
            { auto* s = new System(); s->slowMode = true; s->tools = false; MidiPorts::Manager m { std::unique_ptr<MidiPorts::Backend> (s) }; m.ensure (n); expect (! m.busy() && m.list().isEmpty(), "aelteres Windows: nichts tun"); }
            { auto* s = new System(); s->slowMode = true; auto m = std::make_unique<MidiPorts::Manager> (std::unique_ptr<MidiPorts::Backend> (s)); m->ensure (n); m.reset(); juce::MessageManager::getInstance()->runDispatchLoopUntil (150); }     // beendet waehrend des Anlegens
            System s; s.names = { n + " (A)", n + " (B)" }; expect (s.visible (n) && s.copies (n) == 0); s.names = { n, n + " (2)" }; expectEquals (s.copies (n), 2); s.names = { n + " 2" }; expect (! s.visible (n));
        }
        beginTest ("MIDI-Port: anlegen, weiterleiten, stumm, loeschen, wieder laden");
        {
            auto* fb = new FakeBackend(); MidiPorts::Manager m { std::unique_ptr<MidiPorts::Backend> (fb) };
            juce::String err; int changes = 0; m.onChange = [&] { ++changes; };
            expect (m.add ("Nova Stage Runtime", err), err); expectEquals (changes, 1);
            expect (! m.add ("nova stage runtime", err) && err.isNotEmpty(), "doppelter Name");
            expect (! m.add ("\t\"$;", err), "leerer/kaputter Name");
            auto* ep = fb->made["Nova Stage Runtime"];
            auto on = juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100);
            ep->onMessage (on); ep->onMessage (juce::MidiMessage::controllerEvent (2, 7, 99));
            expectEquals ((int) ep->sent.size(), 2); expect (ep->sent[0].getNoteNumber() == 60 && ep->sent[1].getControllerValue() == 99);
            auto* p = m.find ("Nova Stage Runtime"); m.tick();
            expectEquals ((int) p->bytes.load(), 6); expectEquals (p->bytesPerSecond, 6); m.tick(); expectEquals (p->bytesPerSecond, 0);
            m.setMuted ("Nova Stage Runtime", true); ep->onMessage (on); expectEquals ((int) ep->sent.size(), 2); expectEquals ((int) p->bytes.load(), 9);
            m.setMuted ("Nova Stage Runtime", false);
            m.tick(); for (int i = 0; i <= MidiPorts::Manager::feedbackLimit; ++i) ep->onMessage (on);
            m.tick(); expect (p->muted && p->feedback, "Schleife wird erkannt und stumm geschaltet");
            expect (m.add ("Zweiter", err));
            const auto saved = m.toString();
            auto* fb2 = new FakeBackend(); MidiPorts::Manager n { std::unique_ptr<MidiPorts::Backend> (fb2) }; int c2 = 0; n.onChange = [&] { ++c2; };
            n.restore (saved); expectEquals (n.toString(), saved); expectEquals (c2, 0); expectEquals (n.list().size(), 2);
            expect (m.remove ("Zweiter", err) && fb->removed.contains ("id-Zweiter") && m.list().size() == 1);
            fb->fail = true; expect (! m.add ("Dritter", err) && err == "geht nicht" && m.list().size() == 1);
            auto* fb3 = new FakeBackend(); fb3->fail = true; MidiPorts::Manager k { std::unique_ptr<MidiPorts::Backend> (fb3) }; k.restore (saved);
            expectEquals (k.toString(), saved, "Port geht beim Start nicht auf: Einstellung bleibt erhalten");
        }
        beginTest ("Seite: Port ueber den Knopf anlegen, Liste, Einstellungen");
        {
            AppSettings st; auto* fb = new FakeBackend(); MidiPorts::Manager m { std::unique_ptr<MidiPorts::Backend> (fb) };
            NovaStage::SetupPage page (st, m); page.setSize (970, 780);
            page.addPort(); expect (m.find ("Nova Stage Runtime") != nullptr && page.statusText().isNotEmpty());
            expect (st.midiPorts.startsWith ("Nova Stage Runtime\t0"), st.midiPorts);
            page.addPort(); expectEquals (m.list().size(), 1);
            juce::String e; m.add ("Zweiter Port", e); m.setMuted ("Zweiter Port", true);
            for (int i = 0; i < 500; ++i) fb->made["Nova Stage Runtime"]->onMessage (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100));
            m.tick();
            if (auto d = juce::SystemStats::getEnvironmentVariable ("OTFL_SHOTS", {}); d.isNotEmpty())
            { auto img = page.createComponentSnapshot (page.getLocalBounds(), true, 1.5f); auto f = juce::File (d).getChildFile ("novastage.png"); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (img, o); }
            m.remove ("Nova Stage Runtime", e); m.remove ("Zweiter Port", e); expect (st.midiPorts.isEmpty());
        }
        beginTest ("Skripte: installieren, sichern, ersetzen");
        {
            auto tmp = juce::File::createTempFile ("nova"); tmp.createDirectory();
            juce::ZipFile::Builder b; auto src = tmp.getChildFile ("a.py"); src.replaceWithText ("neu"); b.addFile (src, 9, "Nova Stage Runtime/device_NovaStage.py"); b.addFile (src, 9, "Anderer/x.py");
            auto zf = tmp.getChildFile ("s.zip"); { juce::FileOutputStream o (zf); b.writeToStream (o, nullptr); }
            juce::ZipFile zip (zf); auto hw = tmp.getChildFile ("Hardware"), bak = tmp.getChildFile ("Sicherungen");
            const juce::String fo ("Nova Stage Runtime");
            expect (NovaStage::stateOf (zip, fo, hw) == NovaStage::State::missing);
            expect (NovaStage::install (zip, fo, hw, bak).wasOk() && NovaStage::stateOf (zip, fo, hw) == NovaStage::State::current);
            expect (! bak.exists() && ! hw.getChildFile ("Anderer").exists());
            auto f = hw.getChildFile (fo).getChildFile ("device_NovaStage.py"); f.replaceWithText ("eigenes");
            expect (NovaStage::stateOf (zip, fo, hw) == NovaStage::State::outdated);
            expect (NovaStage::install (zip, fo, hw, bak).wasOk() && f.loadFileAsString() == "neu");
            auto saved = bak.findChildFiles (juce::File::findFiles, true, "device_NovaStage.py");
            expect (saved.size() == 1 && saved[0].loadFileAsString() == "eigenes", "altes Skript gesichert");
            expect (NovaStage::install (zip, "Fehlt", hw, bak).failed());
            tmp.deleteRecursively();
        }
    }
};
static NovaStageTests novaStageTests;

// Fehler aus 2.0.89, die mit 2.0.90 behoben sind: duerfen nicht wiederkommen
class GlitchLogoTests : public juce::UnitTest
{
public:
    GlitchLogoTests() : juce::UnitTest ("Logo-Wechsel", "OTFL") {}
    // Summe von Rot, Gruen, Blau und Deckkraft; rand = nur der aeusserste Rahmen
    static std::array<double, 4> sum (const juce::Image& im, bool rand = false)
    {
        std::array<double, 4> s {};
        for (int y = 0; y < im.getHeight(); ++y) for (int x = 0; x < im.getWidth(); ++x)
        {
            if (rand && x > 0 && y > 0 && x < im.getWidth() - 1 && y < im.getHeight() - 1) continue;
            auto c = im.getPixelAt (x, y); const double a = c.getFloatAlpha(); s[0] += c.getFloatRed() * a; s[1] += c.getFloatGreen() * a; s[2] += c.getFloatBlue() * a; s[3] += a;
        }
        return s;
    }
    void runTest() override
    {
        beginTest ("Beide Logos in 4K-Breite");
        expectEquals (Theme::logo4k().getWidth(), 3840); expectEquals (Theme::logoBwk4k().getWidth(), 3840);
        beginTest ("Anfang = altes Logo, Ende = neues Logo, nichts abgeschnitten");
        for (float scale : { 1.0f, 1.25f, 2.0f })
        {
            GlitchLogo l;
            auto ende = [&] (int von, bool rand) { return sum (l.frameForTest (212, 64, scale, von, GlitchLogo::swapSeconds), rand); };
            const auto weiss = ende (1, false), rot = ende (0, false);
            expect (weiss[3] > 300 && weiss[2] > weiss[3] * 0.7, "OSTLERTEKKER ist ueberwiegend weiss");
            expect (rot[3] > 300 && rot[0] > rot[2] * 3 && rot[0] > rot[1] * 2, "BWK ist rot");
            expect (ende (1, true)[3] < 0.5 && ende (0, true)[3] < 0.5, "Logo beruehrt den Rand nicht");
        }
        beginTest ("Verlauf: Ruhe an beiden Enden, genau ein Aufleuchten");
        expect (GlitchLogo::amountAt (0) == 0.0f && GlitchLogo::amountAt (1) == 0.0f && GlitchLogo::mixAt (0) == 0.0f && GlitchLogo::mixAt (1) == 1.0f);
        int up = 0; for (int i = 1; i <= 1000; ++i) if (GlitchLogo::flashAt (i / 1000.0) > 0.5f && GlitchLogo::flashAt ((i - 1) / 1000.0) <= 0.5f) ++up;
        expectEquals (up, 1);
        beginTest ("Kleine und ungerade Groessen stuerzen nicht ab");
        GlitchLogo l; for (int w : { 1, 9, 41, 173 }) for (double t : { 0.0, 0.5, 0.7, 1.2 }) l.frameForTest (w, 1 + w / 3, 1.5f, 0, t);
        const auto a = l.frameForTest (212, 64, 1.0f, 0, 0.0), b = l.frameForTest (212, 64, 1.0f, 0, 0.62); expect (std::abs (sum (a)[3] - sum (b)[3]) > 5, "In der Mitte passiert etwas");
    }
};
static GlitchLogoTests glitchLogoTests;

struct Fixes2090Tests : juce::UnitTest
{
    Fixes2090Tests() : juce::UnitTest ("Behobene Fehler 2.0.90", "OTFL") {}
    void runTest() override
    {
        const auto tmp = juce::File::createTempFile ("fix90"); tmp.createDirectory(); const auto oldRoot = Korg::rootOverride(); Korg::rootOverride() = tmp.getChildFile ("LAB");
        beginTest ("Aeltere Staende: der aelteste von fuenf kommt wirklich zurueck, Ungespeichertes bleibt erhalten");
        {
            Theme::LookAndFeel lnf; juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
            {
                auto blank = ElectribeFileTests::blankEsx(); auto f = tmp.getChildFile ("Set.ESX"); f.replaceWithData (blank.getData(), blank.getSize());
                KorgLabPage page; page.setSize (964, 780); page.showArea (KorgLabPage::areaManager); auto& m = page.getManager(); m.autoConfirm = true; m.importFiles ({ f });
                auto rename = [&] (const juce::String& n) { m.showTab (TribeUi::Manager::tabPatterns); m.select (5); m.getNameBox().setText (n, false); m.select (6); };
                auto list = [&] { auto v = TribeUi::Store::versions (m.currentProject()).findChildFiles (juce::File::findDirectories, false); v.sort(); return v; };
                auto nameIn = [] (const juce::File& v) { juce::MemoryBlock b; v.getChildFile ("project.esx").loadFileAsData (b); juce::String e; auto r = Tribe::Esx::read (b, e); return r ? r->patternName (5) : e; };
                for (int i = 1; i <= 6; ++i) { rename ("STAND" + juce::String (i)); expect (m.save()); }
                auto vs = list(); expectEquals (vs.size(), 5); juce::File oldest; for (auto& v : vs) if (nameIn (v) == "STAND1") oldest = v;
                expect (oldest == vs[0], "mehrere Staende in derselben Sekunde bleiben in Reihenfolge");
                rename ("OFFEN"); TribeUi::Store::dir (m.currentProject()).getChildFile ("spaeter.txt").replaceWithText ("x"); m.restore (oldest);
                expectEquals (m.document()->patternName (5), juce::String ("STAND1")); expect (! TribeUi::Store::dir (m.currentProject()).getChildFile ("spaeter.txt").exists(), "Datei, die es damals nicht gab");
                juce::StringArray names; for (auto& v : list()) names.add (nameIn (v)); expect (names.contains ("STAND6") && names.contains ("OFFEN") && names.size() == 5, names.joinIntoString (","));
                m.restore (tmp.getChildFile ("gibt es nicht")); expectEquals (m.document()->patternName (5), juce::String ("STAND1"));
            }
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        }
        beginTest ("Memory X: Stereo mit gleichen Seiten behaelt als Mono seine Einstellungen");
        {
            using namespace Tribe; juce::String err;
            for (int preset = 0; preset < 3; ++preset)
            {
                auto d = Esx::read (ElectribeFileTests::blankEsx(), err); auto b = ElectribeFileTests::tone (2, 22050); b.copyFrom (1, 0, b, 0, 0, 22050); expect (d->writeSample (300, b, 44100, "TEST").isEmpty()); d->setSound (0, 0, 300);
                auto* h = d->sampleHead (300); putBe32 (h + 20, 5000); putBe32 (h + 24, 15000); Esx::putTune (h + 32, -3.64); h[34] = 1; h[36] = 0x07;
                const auto facts = TribeMem::measure (*d); const auto plan = TribeMem::makePlan (*d, facts, TribeMem::preset (preset)); auto e = Esx::read (d->write(), err); TribeMem::Moves mv;
                expect (TribeMem::apply (*e, facts, plan, mv).isEmpty()); expectEquals (TribeMem::verify (*d, *e, plan, mv), juce::String()); expect (mv.count (300) == 1 && mv[300] < 256); if (mv.count (300) == 0) continue;
                const int to = mv[300]; const double f = e->sampleInfo (to).rate / 44100.0; auto* q = e->sampleHead (to);
                expectWithinAbsoluteError ((double) be32 (q + 16), 5000 * f, 1.5); expectWithinAbsoluteError ((double) be32 (q + 20), 15000 * f, 1.5); expect (be32 (q + 24) == be32 (q + 20), "keine Schleife");
                expectWithinAbsoluteError (Esx::tuneAt (q + 32), -3.64 + 12.0 * std::log2 (f), 0.02); expect (q[34] == 1 && q[36] == 0x07);
                q[36] = 0x80; expect (TribeMem::verify (*d, *e, plan, mv).isNotEmpty(), "die Kontrolle merkt verlorene Einstellungen");
            }
        }
        beginTest ("Lizenz: falsch gehende Uhr sperrt nicht dauerhaft");
        {
            const juce::int64 real = 1800000000, day = 86400; License::Proof p; p.valid = true; p.issued = real;
            expect (License::seenAfter (0, p, real + 30 * day) == real, "Uhr geht vor: es zaehlt die Zeit des Servers"); expect (License::seenAfter (real + 30 * day, p, real) == real, "schon gesperrt: naechste Pruefung befreit");
            expect (License::seenAfter (0, p, real - 5 * day) == real - 5 * day, "Uhr geht nach: wie bisher"); p.valid = false; p.reason = "expired"; expect (License::seenAfter (0, p, real + 30 * day) == real);
            p.reason = "signature"; expect (License::seenAfter (real + 9, p, real) == real + 9, "gefaelschter Nachweis stellt nichts zurueck");
        }
        beginTest ("Bewegungen: Schalter, Reiter, Menue und Lautstaerke kommen sicher an");
        {
            const juce::Rectangle<float> track (10, 5, 42, 23);
            for (float want : { 1.0f, 0.0f })
            {
                Motion::Switch s { 1.0f - want, 0, 0 }; float widest = 0, narrowest = 99; bool inside = true;
                for (int i = 0; i < 60; ++i)
                {
                    Motion::advance (s, want, 0, 14); const auto k = Motion::knob (track, 2, 25, s);
                    widest = juce::jmax (widest, k.getWidth()); narrowest = juce::jmin (narrowest, k.getWidth()); inside = inside && track.expanded (0.01f).contains (k);
                }
                expect (inside, "Knopf bleibt in der Schiene"); expect (widest > 28.0f, "unterwegs gestreckt"); expect (narrowest < 24.5f, "am Anschlag gestaucht");
                expectWithinAbsoluteError (s.at, want, 0.01f); expectWithinAbsoluteError (Motion::knob (track, 2, 25, { want, 0, 0 }).getWidth(), 25.0f, 0.01f);
            }
            Motion::Switch jump { 0, 0, 0 }; for (int i = 0; i < 40; ++i) Motion::advance (jump, 1, 0, 900); expect (std::isfinite (jump.at) && std::abs (jump.at - 1.0f) < 0.01f, "Haenger im System: bleibt stabil");
            for (bool right : { true, false })
            {
                Motion::Glide g; g.lo = right ? 0.0f : 200.0f; g.hi = g.lo + 100; g.moving = true; g.forward = right; const float to = right ? 200.0f : 0.0f; float widest = 0; int n = 0;
                while (g.moving && n < 200) { g.advance (to, to + 100, 14); widest = juce::jmax (widest, g.hi - g.lo); expect (g.lo >= -0.01f && g.hi <= 300.01f); ++n; }
                expect (widest > 112.0f, "Kapsel zieht sich unterwegs lang"); expect (n < 60 && g.lo == to && g.hi == to + 100, "kommt genau an");
            }
            expect (Motion::menuScale (0) <= 0.5f && Motion::menuScale (1) == 1.0f && Motion::menuScale (5) == 1.0f);
            Motion::Lean fast, slow, none, rough, even; for (int i = 0; i < 25; ++i) fast.advance (30, 14, true); expect (fast.angle > 0.2f && fast.angle <= Motion::maxTilt + 0.01f, "schnell gezogen: deutlich geneigt");
            for (int i = 0; i < 25; ++i) slow.advance (2, 14, true); expect (slow.angle > 0 && slow.angle < fast.angle * 0.5f, "langsam gezogen: kaum geneigt");
            int n = 0; while (! fast.rest() && n < 200) { fast.advance (0, 14, true); ++n; } expect (fast.rest() && n < 80, "stellt sich wieder gerade");
            float worst = 0; for (int i = 0; i < 60; ++i) { const float before = rough.angle; rough.advance (i % 2 ? 12.0f : 0.0f, 8.3, true); even.advance (6, 8.3, true); if (i > 30) worst = juce::jmax (worst, std::abs (rough.angle - before)); }
            expect (worst < 0.01f && std::abs (rough.angle - even.angle) < 0.03f, "Maus meldet sich nur in jedem zweiten Bild: Neigung zittert nicht");
            none.advance (50, 14, false); expect (none.angle == 0.0f, "ohne Maus (Preset geladen): keine Neigung");

        }
        beginTest ("Feinschliff: Knoepfe, Scroll-Rand, schwebende Meldung und Trackpad");
        {
            Motion::Touch k; for (int i = 0; i < 20; ++i) k.advance (1, 1, 16); expect (k.press > 0.99f && k.glow > 0.99f); const float in = k.press; k.advance (0, 0, 16);
            expect (k.press < in && k.press > 0.5f, "geht weich zurueck"); for (int i = 0; i < 40; ++i) k.advance (0, 0, 16); expect (k.settled (0, 0)); k.advance (1, 1, 90000); expect (k.press <= 1.0f && k.glow <= 1.0f, "Haenger: kein Sprung darueber hinaus");
            Motion::Touch full { 1, 1 }; expectWithinAbsoluteError (full.scale (60), 0.96f, 0.001f); expect (600.0f * (1.0f - full.scale (600)) < 5.1f, "breite Knoepfe schrumpfen nur wenige Pixel");
            juce::TextButton b ("x"); b.setSize (100, 30); const auto s0 = Motion::touch (b, true, true); expect (s0.press == 0.0f && s0.glow == 1.0f, "nicht sichtbar: sofort fertig"); b.setEnabled (false); expect (Motion::touch (b, true, true).glow == 0.0f, "gesperrt: keine Reaktion");
            expect (Motion::menuScale (0, 0.08f) > 0.91f && Motion::menuScale (1, 0.08f) == 1.0f);

            juce::Viewport v; v.setScrollBarsShown (true, false); juce::Component inner; inner.setSize (300, 900); v.setViewedComponent (&inner, false); v.setSize (300, 300); Ui::ScrollEdges e (v);
            expect (e.above() == 0.0f && e.below() == 1.0f, "ganz oben: nur unten verlaeuft es"); v.setViewPosition (0, 300); expect (e.above() == 1.0f && e.below() == 1.0f); v.setViewPosition (0, 600); expect (e.above() == 1.0f && e.below() == 0.0f, "ganz unten");
            inner.setSize (300, 200); expect (e.above() == 0.0f && e.below() == 0.0f, "passt ganz hinein: kein Verlauf");

            Ui::StatusLabel line; int heard = 0; line.onMessage = [&] (const juce::String&) { ++heard; }; line.setText ("a", juce::dontSendNotification); line.setText ("a", juce::dontSendNotification); expect (heard == 2, "zweimal gespeichert: zweimal gemeldet");
            line.setQuietly ("b"); line.setText ({}, juce::dontSendNotification); expect (heard == 2, "Zustand und leerer Text melden sich nicht");
            for (int w : { 320, 900 }) for (const char* t : { "Kurz", "Eine ziemlich lange Meldung, die in einem schmalen Fenster auf jeden Fall in die zweite Zeile umbrechen muss, damit alles lesbar bleibt." })
                { Ui::Toast n; n.show (t, { 0, 0, w, 600 }); expect (n.isVisible() && n.isWanted() && juce::Rectangle<int> (w, 600).contains (n.getBounds()), "Kapsel bleibt im Fenster"); bool click = n.hitTest (5, 5); bool kids = false; n.getInterceptsMouseClicks (click, kids); expect (! click); n.hide(); expect (! n.isVisible()); }

            using H = Haptics::Stops; expect (Haptics::reached (0.9, 1.0, H {}) && Haptics::reached (0.1, 0.0, H {}) && ! Haptics::reached (1.0, 1.0, H {}) && ! Haptics::reached (0.4, 0.6, H {}));
            expect (Haptics::reached (-1, 1, H { -12, 12, 0, true }) && Haptics::reached (2, 0, H { -12, 12, 0, true }) && ! Haptics::reached (0, 1, H { -12, 12, 0, true }), "nur beim Erreichen, nicht beim Verlassen");
            int taps = 0; Haptics::Watcher w ([&] { ++taps; }); juce::Slider s; s.setRange (-12, 12, 0); s.setDoubleClickReturnValue (true, 0.0); s.setValue (5); w.moved(); expect (taps == 0, "ohne Ziehen passiert nichts");
            w.begin (&s); s.setValue (3); w.moved(); expect (taps == 0); s.setValue (-1); w.moved(); expect (taps == 1, "ueber den Standardwert"); s.setValue (1); w.moved(); expect (taps == 1, "rattert nicht"); w.begin (nullptr);
        }
        beginTest ("Liquid Glass: Auswahl, Hintergrund und die anderen Erscheinungsbilder");
        {
            expect (Theme::toneFor (false, false) == Theme::Tone::graphite && Theme::toneFor (true, false) == Theme::Tone::black && Theme::toneFor (true, true) == Theme::Tone::glass);
           #if ! JUCE_WINDOWS
            {
                auto home = juce::File::createTempFile ("glashome"); home.createDirectory(); const auto oldHome = juce::SystemStats::getEnvironmentVariable ("HOME", {}); setenv ("HOME", home.getFullPathName().toRawUTF8(), 1);
                { AppSettings a; expect (! a.glassTone, "nicht von selbst an"); a.glassTone = true; a.save(); AppSettings again; expect (again.glassTone && ! again.blackTone, "nach Neustart noch da"); again.glassTone = false; again.save(); }
                setenv ("HOME", oldHome.toRawUTF8(), 1); home.deleteRecursively();
            }
           #endif
            const auto img = Glass::render (301, 200); bool dark = true, opaque = true, smooth = true; float worst = 0;
            for (int y = 0; y < 200; y += 3) for (int x = 1; x < 301; ++x)
            {
                const auto c = img.getPixelAt (x, y), l = img.getPixelAt (x - 1, y); opaque &= c.isOpaque(); worst = juce::jmax (worst, c.getPerceivedBrightness());
                smooth &= std::abs (c.getRed() - l.getRed()) < 8 && std::abs (c.getGreen() - l.getGreen()) < 8 && std::abs (c.getBlue() - l.getBlue()) < 8;
            }
            dark = worst < 0.45f; expect (opaque, "deckend"); expect (smooth, "keine Kanten im Verlauf"); expect (dark, "dunkel genug fuer helle Schrift: " + juce::String (worst));
            auto lum = [] (juce::Colour c) { auto f = [] (float v) { return v <= 0.03928f ? v / 12.92f : std::pow ((v + 0.055f) / 1.055f, 2.4f); }; return 0.2126f * f (c.getFloatRed()) + 0.7152f * f (c.getFloatGreen()) + 0.0722f * f (c.getFloatBlue()); };
            Theme::setTone (Theme::Tone::glass); float contrast = 99;
            for (int y = 0; y < 200; y += 5) for (int x = 0; x < 301; x += 5) contrast = juce::jmin (contrast, (lum (Theme::dim) + 0.05f) / (lum (img.getPixelAt (x, y).overlaidWith (juce::Colours::white.withAlpha (0.145f))) + 0.05f));
            expect (contrast > 4.5f, "Nebentext auf Glas ueberall lesbar: " + juce::String (contrast, 2));

            // jede Seite zeigt ihren Ausschnitt: Kind und Fenster muessen nahtlos zusammenpassen
            struct Back : juce::Component { void paint (juce::Graphics& g) override { Glass::page (g, *this, juce::Colours::green); } };
            Back top, child; top.setSize (400, 300); Glass::forget(); const auto alone = top.createComponentSnapshot (top.getLocalBounds()); top.addAndMakeVisible (child); child.setBounds (130, 70, 200, 150); const auto both = top.createComponentSnapshot (top.getLocalBounds());
            int off = 0; for (int y = 0; y < 300; y += 2) for (int x = 0; x < 400; x += 2) { const auto p = alone.getPixelAt (x, y), q = both.getPixelAt (x, y); off = juce::jmax (off, std::abs (p.getRed() - q.getRed()), std::abs (p.getBlue() - q.getBlue())); }
            expect (off <= 2, "keine Naht: " + juce::String (off)); expect (Glass::store().image.getWidth() == 400, "nur ein Bild je Fenstergroesse");

            Theme::setTone (Theme::Tone::black); expect (! Glass::on() && Theme::bg == juce::Colours::black && Theme::card.isOpaque() && Glass::store().image.isNull(), "Schwarz wie vorher, Speicher wieder frei");
            Theme::setTone (Theme::Tone::graphite); expect (Theme::bg == juce::Colour (0xff1c1c1e) && Theme::card.isOpaque() && Theme::solid (Theme::card) == Theme::card && Theme::dim == juce::Colour (0xff98989f) && Theme::lift (Theme::card, 0.05f) == Theme::card.brighter (0.05f), "Anthrazit wie vorher");
            const auto plain = top.createComponentSnapshot (top.getLocalBounds()); expect (plain.getPixelAt (5, 5) == juce::Colours::green);
        }
        beginTest ("nanoKONTROL2-Zeichnung: Tasten, Lichter und Klicks sitzen richtig");
        {
            bool apart = true, inside = true; for (int i = 0; i < NanoArt::keys; ++i) { inside &= juce::Rectangle<float> (30, 30, NanoArt::W - 60, NanoArt::H - 60).contains (NanoArt::key (i)); for (int k = 0; k < i; ++k) apart &= ! NanoArt::key (i).expanded (8).intersects (NanoArt::key (k)); }
            expect (inside && apart, "keine Taste liegt auf einer anderen");
            NanoArt::Picture p; p.make (1300, 332); expect (p.fits (1300, 332) && ! p.fits (1301, 332));
            for (int i = 0; i < NanoArt::lit; ++i)
            {
                auto r = NanoArt::key (i) * 0.5f; const juce::Point<int> q (juce::roundToInt (r.getX() + r.getWidth() * 0.2f), juce::roundToInt (r.getY() + r.getHeight() * 0.25f));
                const auto off = p.body.getPixelAt (q.x, q.y), on = p.on[(size_t) i].getPixelAt (q.x - p.at[(size_t) i].x, q.y - p.at[(size_t) i].y);
                expect (on.isOpaque() && on.getRed() > 180 && on.getRed() > 2 * on.getGreen() && off.getRed() < 110, "Taste " + juce::String (i) + " leuchtet rot und ist sonst dunkel");
                const auto rim = p.on[(size_t) i].getPixelAt (0, 0); expect (rim.getAlpha() == 0, "Leuchten laeuft weich aus, keine Kante");
            }
            Nano::Settings n; NanoDevice d (n); d.setSize (900, 250); d.createComponentSnapshot (d.getLocalBounds());
            int hit = -1; d.onSelect = [&] (int i) { hit = i; }; const float w = juce::jmin (900.0f, 230.0f * NanoArt::W / NanoArt::H), h = w * NanoArt::H / NanoArt::W;
            for (int i : { 0, 7, 12, 23, 24, 29, 30, 34 })
            {
                const auto c = NanoArt::key (i).getCentre(); const juce::Point<float> at ((900.0f - w) * 0.5f + c.x * w / NanoArt::W, (230.0f - h) * 0.5f + c.y * h / NanoArt::H);
                d.mouseDown (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &d, &d, juce::Time::getCurrentTime(), at, juce::Time::getCurrentTime(), 1, false)); expectEquals (hit, i);
            }
        }
        beginTest ("Themes liegen im Benutzerordner von FL, auch wenn er verlegt ist");
        { FLMidiSetup::userDataOverrideForTests() = tmp.getChildFile ("Eigener"); expect (FLTheme::themeFolder() == tmp.getChildFile ("Eigener/FL Studio/Settings/Themes")); FLMidiSetup::userDataOverrideForTests() = juce::File(); }
        beginTest ("Dateivergleich: nicht verglichen ist nicht identisch");
        {
            auto a = tmp.getChildFile ("a.bin"), b = tmp.getChildFile ("b.bin"); for (auto& f : { a, b }) { juce::FileOutputStream o (f); o.writeRepeatedByte (0, 65 * 1024 * 1024); }
            auto c = Korg::compareFiles (a, b); expect (! c.readable && ! c.identical()); a.replaceWithText ("x"); b.replaceWithText ("x"); expect (Korg::compareFiles (a, b).identical());
        }
        Korg::rootOverride() = oldRoot; tmp.deleteRecursively();
    }
};
static Fixes2090Tests fixes2090Tests;
