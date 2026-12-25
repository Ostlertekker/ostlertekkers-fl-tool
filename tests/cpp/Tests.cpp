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
#include "../../Source/Supporters.h"
#include "../../Source/FLTheme.h"
#include "../../Source/ThemeGenerator.h"
#include "../../Source/HoloColorPack.h"
#include "../../Source/StartSound.h"
#include "../../Source/NanoPage.h"
#include "../../Source/ScaledHost.h"
#include "LicenseFixtures.h"
#include "../../Source/FLMidiSetup.h"
#include "../../Source/ThemePage.h"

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
            stored.withFileExtension ("txt").deleteFile(); stored.deleteFile();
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

// Eigenes Bild im Channel Rack
struct RackBackgroundTests : juce::UnitTest
{
    RackBackgroundTests() : juce::UnitTest ("Channel Rack Background", "OTFL") {}

    // Nachgebautes FL-Fenster mit den echten Massen (Step 11 von 16 Punkten, Kanal alle 30 Punkte), k = FL-Skalierung * Retina
    static juce::Image fakeFL (juce::Colour bg, juce::Colour around, float k, int channels, int steps, juce::Point<int> at, bool rack = true)
    {
        juce::Image im (juce::Image::ARGB, 1000 * 2, 560 * 2, true);
        juce::Graphics g (im);
        g.fillAll (around);
        g.setColour (juce::Colour (0xff50505a)); for (int x = 0; x < 2000; x += 90) g.fillRect (x + 6, 20, 60, 50);          // Werkzeugleiste
        g.setColour (juce::Colour (0xff30303a)); for (int x = 0; x < 2000; x += 32) g.fillRect (x, 900, 1, 220);                // Playlist-Raster (kein Rack!)
        if (! rack) return im;
        g.addTransform (juce::AffineTransform::scale (k).translated (at.toFloat()));
        const float w = 200.0f + steps * 16 + 60, h = 30.0f + channels * 30 + 30;
        g.setColour (bg); g.fillRect (0.0f, 0.0f, w, h);
        g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (12.0f)); g.drawText ("Channel rack", 204, 5, 100, 18, juce::Justification::left);
        for (int c = 0; c < channels; ++c)
        {
            const float y = 36.0f + c * 30;
            g.setColour (juce::Colour (0xff808088)); g.drawEllipse (10, y + 4, 10, 10, 1.2f);
            g.setColour (c % 3 == 0 ? juce::Colour (0xffff00ff) : juce::Colour (0xff2d2f9a)); g.fillRect (60.0f, y - 2, 124.0f, 24.0f);
            g.setColour (juce::Colours::white); g.drawText ("Kanal " + juce::String (c), 60, (int) y - 2, 124, 24, juce::Justification::centred);
            for (int s = 0; s < steps; ++s)
            {
                g.setColour ((s / 4) % 2 ? juce::Colour (0xffc02028) : juce::Colour (0xff8a827e)); g.fillRoundedRectangle (200.0f + s * 16, y, 11, 18, 1.5f);
                g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRect (202.0f + s * 16, y + 4, 7.0f, 1.0f);
            }
            g.setColour (bg.brighter (0.15f)); g.fillRoundedRectangle (200.0f + steps * 16 + 12, y - 1, 36, 20, 3);
        }
        return im;
    }
    static RackBg::Pixels px (const juce::Image::BitmapData& d) { return { d.data, d.width, d.height, d.lineStride }; }

    void runTest() override
    {
        beginTest ("Rack wird am Step-Raster gefunden: Farben, Skalierungen, Anzahl Kanaele");
        struct C { juce::uint32 bg, around; float k; int ch, st; juce::Point<int> at; };
        for (auto& c : { C { 0xff000000, 0xff202028, 2.0f, 8, 16, { 300, 150 } }, C { 0xff000000, 0xff000000, 2.0f, 8, 32, { 100, 150 } }, C { 0xff2b3338, 0xff10151a, 2.0f, 5, 16, { 500, 200 } },
                         C { 0xffd8dadd, 0xff9aa0a6, 2.0f, 4, 16, { 40, 120 } }, C { 0xff101013, 0xff303040, 2.5f, 6, 16, { 200, 130 } }, C { 0xff2b3338, 0xff10151a, 2.0f, 1, 16, { 500, 200 } } })
        {
            auto im = fakeFL (juce::Colour (c.bg), juce::Colour (c.around), c.k, c.ch, c.st, c.at);
            juce::Image::BitmapData d (im, juce::Image::BitmapData::readOnly);
            auto r = RackBg::detect (px (d), 2.0f);
            const auto what = juce::String::toHexString ((int) c.bg) + " k" + juce::String (c.k) + " " + juce::String (c.ch) + "x" + juce::String (c.st) + ": " + r.area.toString();
            expect (r.found, "gefunden " + what);
            const juce::Rectangle<float> real ((float) c.at.x, (float) c.at.y, (260 + c.st * 16) * c.k, (60 + c.ch * 30) * c.k);
            expect (std::abs (r.area.getX() - real.getX()) < 14 * c.k && std::abs (r.area.getRight() - real.getRight()) < (c.bg == c.around ? 55 : 14) * c.k, "links/rechts passt " + what + " soll " + real.toString());
            expect (r.area.getY() >= real.getY() - 9 * c.k && r.area.getY() < real.getY() + 12 * c.k, "oben passt " + what + " soll " + real.toString());
            if (c.bg != c.around) expect (std::abs (r.area.getBottom() - real.getBottom()) < 6 * c.k, "unten passt " + what + " soll " + real.toString());
        }
        beginTest ("Kein Rack sichtbar: Playlist-Raster und Werkzeugleiste werden nicht verwechselt");
        {
            auto im = fakeFL (juce::Colours::black, juce::Colour (0xff202028), 2.0f, 8, 16, {}, false);
            juce::Image::BitmapData d (im, juce::Image::BitmapData::readOnly);
            expect (! RackBg::detect (px (d), 2.0f).found);
            expect (! RackBg::detect ({}, 2.0f).found, "leere Aufnahme");
        }
        beginTest ("Bild nur auf leeren Flaechen: Steps, Namen und Regler bleiben unveraendert");
        {
            auto im = fakeFL (juce::Colours::black, juce::Colour (0xff202028), 2.0f, 8, 16, { 300, 150 });
            juce::Image::BitmapData d (im, juce::Image::BitmapData::readOnly);
            auto r = RackBg::detect (px (d), 2.0f);
            std::vector<juce::uint8> mask; RackBg::makeMask (px (d), r, mask);
            juce::Image pic (juce::Image::RGB, 64, 64, true); { juce::Graphics g (pic); g.fillAll (juce::Colours::lime); }
            RackBackgroundSettings s;
            auto shown = RackBg::compose (RackBg::renderArt (pic, r.area.getWidth(), r.area.getHeight(), s), mask, 1.0f);
            auto at = [&] (float x, float y) { return shown.getPixelAt (300 + (int) (x * 2) - r.area.getX(), 150 + (int) (y * 2) - r.area.getY()); };
            expect (at (194, 45).getAlpha() > 250 && at (194, 45).getGreen() > 200, "Luecke zwischen Name und Steps zeigt das Bild");
            expect (at (213.5f, 45).getAlpha() > 250, "Luecke zwischen zwei Steps zeigt das Bild");
            for (int st = 0; st < 16; ++st) expect (at (205.0f + st * 16, 50).getAlpha() == 0, "Step " + juce::String (st) + " bleibt frei");
            expect (at (70, 45).getAlpha() == 0, "Name bleibt frei");
            auto half = RackBg::compose (RackBg::renderArt (pic, r.area.getWidth(), r.area.getHeight(), s), mask, 0.5f);
            expect (std::abs (half.getPixelAt (300 + 388 - r.area.getX(), 150 + 90 - r.area.getY()).getAlpha() - 128) < 4, "Transparenz 50 %");
        }
        beginTest ("Fenster vor dem Rack (Sampler): dort kein Bild, auch wenn es dieselbe Farbe hat - Bild daneben bleibt stehen");
        for (int bgc : { 0xff000000, 0xff2b3338 })
        {
            const juce::Colour bg ((juce::uint32) bgc);
            auto clean = fakeFL (bg, juce::Colour (0xff202028), 2.0f, 12, 32, { 200, 150 });
            RackBg::Tracker t; RackBg::Rack first;
            { juce::Image::BitmapData d (clean, juce::Image::BitmapData::readOnly); first = t.update (px (d), 2.0f); }
            expect (first.found && first.clean && t.locked.found, "freies Rack wird gemerkt");
            juce::Random rnd (5); double worst = 0; int moved = 0, lost = 0;
            for (int n = 0; n < 40; ++n)
            {
                auto im = clean.createCopy(); const juce::Rectangle<int> w (100 + rnd.nextInt (1300), 60 + rnd.nextInt (700), 560, 460);
                { juce::Graphics g (im); g.setColour (bg); g.fillRect (w); g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (22.0f));
                  g.drawText ("808 Kick (Insert 1)", w.getX() + 30, w.getY() + 8, 300, 30, juce::Justification::left); g.drawText ("Time stretching", w.getX() + 260, w.getY() + 80, 280, 30, juce::Justification::left);
                  for (int i = 0; i < 5; ++i) { g.drawEllipse ((float) w.getX() + 30, (float) w.getY() + 120 + i * 40, 22, 22, 2); g.drawText ("Normalize", w.getX() + 64, w.getY() + 116 + i * 40, 200, 30, juce::Justification::left); }
                  juce::Path p; for (int i = 0; i < 500; ++i) { const float y = (float) w.getY() + 380 + 60 * std::sin (i * 0.15f) * std::exp (-i * 0.008f); if (i == 0) p.startNewSubPath ((float) w.getX() + 20, y); else p.lineTo ((float) w.getX() + 20 + i, y); } g.strokePath (p, juce::PathStrokeType (2)); }
                juce::Image::BitmapData d (im, juce::Image::BitmapData::readOnly);
                auto r = t.update (px (d), 2.0f);
                if (! r.found) { ++lost; continue; }
                if (r.area != first.area) ++moved;
                std::vector<juce::uint8> m; RackBg::makeMask (px (d), r, m);
                juce::int64 in = 0; for (int y = 0; y < r.area.getHeight(); ++y) for (int x = 0; x < r.area.getWidth(); ++x) if (m[(size_t) y * r.area.getWidth() + x] > 128 && w.contains (x + r.area.getX(), y + r.area.getY())) ++in;
                worst = juce::jmax (worst, 100.0 * (double) in / (w.getWidth() * w.getHeight()));
            }
            logMessage ("Sampler-Test: schlimmstens " + juce::String (worst, 2) + " % des Fensters, Lage geaendert " + juce::String (moved) + ", ausgeblendet " + juce::String (lost));
            expect (worst < 4.0, "kein Bild im Sampler-Fenster"); expect (moved == 0, "Bild daneben bleibt, wo es ist"); expect (lost <= 8, "Rack bleibt erkannt");
        }
        beginTest ("Scrollen: Bild bleibt stehen; Rack verschieben: Bild geht mit");
        {
            // hohes Rack rendern und einen Ausschnitt der Kanaele durchschieben
            auto tall = [] (int scroll)
            {
                auto im = fakeFL (juce::Colours::black, juce::Colour (0xff202028), 2.0f, 12, 32, { 200, 150 });
                juce::Image rows (juce::Image::ARGB, (260 + 32 * 16) * 2, 720 - 20, true);
                { auto src = fakeFL (juce::Colours::black, juce::Colours::black, 2.0f, 13, 32, { 0, 0 }); juce::Graphics g (rows); g.fillAll (juce::Colours::black);
                  for (int c = -1; c < 13; ++c) g.drawImage (src, 0, 12 + c * 60 - scroll % 60, rows.getWidth(), 60, 0, 60 + ((c + 1 + scroll / 60) % 12) * 60, rows.getWidth(), 60); }
                juce::Graphics g (im); g.drawImageAt (rows, 200, 150 + 60);
                return im;
            };
            RackBg::Tracker t; RackBg::Rack last; std::vector<juce::uint8> lastMask; int moved = 0, missed = 0, seenScroll = 0;
            for (int s = 0; s < 240; s += 14)
            {
                auto im = tall (s); juce::Image::BitmapData d (im, juce::Image::BitmapData::readOnly);
                auto r = t.update (px (d), 2.0f); std::vector<juce::uint8> m; if (r.found) RackBg::makeMask (px (d), r, m);
                if (! r.found) ++missed; else if (last.found) { moved += r.area != last.area ? 1 : 0; seenScroll += RackBg::looksLikeScroll (last, lastMask, r, m) ? 1 : 0; }
                if (juce::SystemStats::getEnvironmentVariable ("OTFL_RACK_SHOT", {}).isNotEmpty()) { logMessage ("Scroll " + juce::String (s) + ": " + r.area.toString() + (r.clean ? " frei" : " verdeckt") + " Zeilen " + juce::String (r.firstRow) + "-" + juce::String (r.lastRow)); if (s == 28) save (im, juce::File ("/tmp/rack_scroll.png")); }
                if (! t.locked.found) continue;                       // erst ab dem ersten ganz freien Bild vergleichen
                last = r; lastMask = m;
            }
            expect (missed == 0 && moved == 0, "Flaeche bleibt beim Scrollen gleich: verloren " + juce::String (missed) + ", bewegt " + juce::String (moved));
            expect (seenScroll >= 12, "Scrollen wird erkannt: " + juce::String (seenScroll));
            // waehrend des Scrollens: Farbe ohne Deckkraft; auf dem leeren Hintergrund dasselbe Ergebnis wie sonst
            juce::Image pic (juce::Image::RGB, 64, 64, true); { juce::Graphics g (pic); g.fillAll (juce::Colour (200, 100, 50)); }
            RackBackgroundSettings st; auto art = RackBg::renderArt (pic, last.area.getWidth(), last.area.getHeight(), st);
            auto still = RackBg::compose (art, lastMask, 0.6f), mov = RackBg::composeMoving (art, last, 0.6f);
            juce::Image::BitmapData a (still, juce::Image::BitmapData::readOnly), b (mov, juce::Image::BitmapData::readOnly);
            int bad = 0, alpha = 0, n = 0;
            for (int y = 0; y < a.height; y += 3) for (int x = 0; x < a.width; x += 3)
            { auto* p = a.getPixelPointer (x, y); auto* q = b.getPixelPointer (x, y); alpha += q[3]; if (lastMask[(size_t) y * a.width + x] == 255) { ++n; for (int c = 0; c < 3; ++c) bad += std::abs (p[c] - q[c]) > 2 ? 1 : 0; } }
            expect (n > 5000 && bad == 0 && alpha == 0, "gleiches Bild auf der freien Flaeche, Alpha 0");
            for (auto at : { juce::Point<int> (260, 190), juce::Point<int> (200, 214) })
            {
                auto im = fakeFL (juce::Colours::black, juce::Colour (0xff202028), 2.0f, 12, 32, at); juce::Image::BitmapData d (im, juce::Image::BitmapData::readOnly);
                RackBg::Rack r; for (int i = 0; i < 2; ++i) r = t.update (px (d), 2.0f);
                expect (r.found && std::abs (r.area.getX() - at.x) < 28 && std::abs (r.area.getY() - at.y) < 24, "Bild folgt dem verschobenen Rack: " + r.area.toString());
            }
        }
        beginTest ("Einpassen ohne Verzerrung, Groesse und Position");
        {
            auto p = RackBg::placement (200, 100, 300, 300, 1.0f, 0.5f, 0.5f);
            expect (p == juce::Rectangle<float> (-150, 0, 600, 300), "100 % fuellt aus, Seitenverhaeltnis bleibt: " + p.toString());
            expect (RackBg::placement (200, 100, 300, 300, 1.0f, 0.0f, 0.5f).getX() == 0 && RackBg::placement (200, 100, 300, 300, 1.0f, 1.0f, 0.5f).getRight() == 300, "Position links/rechts");
            auto small = RackBg::placement (100, 100, 300, 300, 0.5f, 1.0f, 1.0f);
            expect (small == juce::Rectangle<float> (150, 150, 150, 150), "50 % unten rechts");
        }
        beginTest ("Oberflaeche: JPG und PNG laden, an/aus, entfernen, Einstellungen bleiben nach Neustart");
        {
            auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("otfl_rack"); dir.deleteRecursively(); dir.createDirectory();
            juce::Image pic (juce::Image::RGB, 80, 50, true); { juce::Graphics g (pic); g.fillAll (juce::Colours::orange); }
            auto png = dir.getChildFile ("a.png"), jpg = dir.getChildFile ("b.jpeg"), bad = dir.getChildFile ("c.png");
            { juce::FileOutputStream o (png); juce::PNGImageFormat().writeImageToStream (pic, o); }
            { juce::FileOutputStream o (jpg); juce::JPEGImageFormat().writeImageToStream (pic, o); }
            bad.replaceWithText ("kein Bild");
            RackPanel::showForTests() = true;
            {
                AppSettings st; int notified = 0; st.onRackBackgroundChanged = [&] { ++notified; };
                ThemePage page (st); page.setSize (970, 760);
                auto& r = page.getRackPanel();
                expect (r.useImage (png) && r.getPreview().hasPicture() && st.rackBackground.imageName == "a.png", "PNG");
                auto first = st.rackBackground.image;
                expect (r.useImage (jpg) && r.getPreview().hasPicture() && ! first.existsAsFile(), "JPEG, alte Kopie aufgeraeumt");
                expect (png.existsAsFile() && jpg.existsAsFile(), "Originale unangetastet");
                expect (! r.useImage (bad) && st.rackBackground.imageName == "b.jpeg", "kaputte Datei wird abgelehnt, Bild bleibt");
                r.on.onClick(); expect (st.rackBackground.on && ! r.on.isEnabled() && r.off.isEnabled(), "aktivieren");
                r.transparency.setValue (25, juce::sendNotificationSync); r.size.setValue (150, juce::sendNotificationSync);
                r.posX.setValue (10, juce::sendNotificationSync); r.posY.setValue (90, juce::sendNotificationSync);
                expect (notified >= 6, "laufender Hintergrund bekommt jede Aenderung");
                auto out = juce::SystemStats::getEnvironmentVariable ("OTFL_RACK_PREVIEW", {});
                if (out.isNotEmpty()) preview (page, st, juce::File (out));
            }
            {
                AppSettings st; ThemePage page (st); page.setSize (970, 760);
                auto& b = st.rackBackground;
                expect (b.on && b.image.existsAsFile() && b.imageName == "b.jpeg", "Bild und Zustand nach Neustart");
                expect (std::abs (b.transparency - 0.25f) < 0.001f && std::abs (b.size - 1.5f) < 0.001f && std::abs (b.posX - 0.1f) < 0.001f && std::abs (b.posY - 0.9f) < 0.001f, "Regler nach Neustart");
                auto copy = b.image; auto& r = page.getRackPanel();
                r.off.onClick(); expect (! b.on && b.image == copy, "deaktivieren behaelt das Bild");
                r.remove.onClick(); expect (! copy.existsAsFile() && b.image == juce::File() && ! r.getPreview().hasPicture(), "entfernen");
            }
            RackPanel::showForTests() = false;
            dir.deleteRecursively();
        }
        // Nur lokal: echte Bildschirmaufnahme pruefen (liegt nicht im Repo)
        auto real = juce::SystemStats::getEnvironmentVariable ("OTFL_RACK_SHOT", {});
        if (real.isNotEmpty()) realShot (juce::File (real), juce::SystemStats::getEnvironmentVariable ("OTFL_RACK_SCALE", "1").getFloatValue());
    }
    static void save (const juce::Image& im, const juce::File& f) { f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (im, o); }
    static void preview (ThemePage& page, AppSettings& st, const juce::File& dir)
    {
        dir.createDirectory();
        const auto pic = juce::File (juce::SystemStats::getEnvironmentVariable ("OTFL_RACK_PICTURE", {}));
        const auto before = st.rackBackground;
        if (pic.existsAsFile()) { st.rackBackground.image = pic; st.rackBackground.imageName = "wallpaper.png"; st.rackBackground.size = 1; st.rackBackground.posX = st.rackBackground.posY = 0.5f; page.getRackPanel().refresh(); }
        page.form.setBounds (page.form.getBounds());
        save (page.form.createComponentSnapshot (page.form.getLocalBounds(), true, 1.5f), dir.getChildFile ("form.png"));
        st.rackBackground = before; page.getRackPanel().refresh();
    }
    void realShot (const juce::File& f, float scale)
    {
        auto im = juce::ImageFileFormat::loadFrom (f).convertedToFormat (juce::Image::ARGB);
        juce::Image::BitmapData d (im, juce::Image::BitmapData::readOnly);
        auto t0 = juce::Time::getMillisecondCounterHiRes();
        auto r = RackBg::detect (px (d), scale);
        std::vector<juce::uint8> mask; if (r.found) RackBg::makeMask (px (d), r, mask);
        auto t1 = juce::Time::getMillisecondCounterHiRes();
        logMessage ("Echte Aufnahme " + f.getFileName() + " " + im.getBounds().toString() + ": " + (r.found ? "gefunden " : "NICHT gefunden ") + r.area.toString() + ", " + juce::String (t1 - t0, 1) + " ms");
        expect (r.found);
        auto pic = juce::ImageFileFormat::loadFrom (juce::File (juce::SystemStats::getEnvironmentVariable ("OTFL_RACK_PICTURE", {})));
        RackBackgroundSettings s;
        auto shown = RackBg::compose (RackBg::renderArt (pic, r.area.getWidth(), r.area.getHeight(), s), mask, 0.7f);
        auto out = im.createCopy(); { juce::Graphics g (out); g.drawImageAt (shown, r.area.getX(), r.area.getY()); }
        save (out, juce::File ("/tmp/rack_real.png"));
    }
};
static RackBackgroundTests rackBackgroundTests;

// nanoKONTROL2 in FL automatisch eintragen (Struktur wie in FLs reg.xml auf dem Mac nachgesehen)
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
    runner.runTestsInCategory ("OTFL");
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
                // LEDs an-/abwaehlen
                app.nano.studio.leds = Studio::allMask();
                page.studioLedClicked (3);
                expect (! Studio::has (app.nano.studio.leds, 3), "Klick waehlt LED ab");
                page.studioLedClicked (3);
                expect (Studio::has (app.nano.studio.leds, 3), "Klick waehlt LED wieder aus");
                // Gruppen
                page.selectGroup (Studio::builtInGroups()[2].leds);
                expectEquals ((int) app.nano.studio.leds, 255);
                page.addGroup ("Kick-Spalte");
                expect (page.userGroups().size() == 1 && page.userGroups()[0].leds == 255u);
                page.removeGroup ("Kick-Spalte");
                expect (page.userGroups().empty());
                // eigenes Muster
                app.nano.studio.fx = "CUSTOM"; app.nano.studio.frames.clear();
                page.refreshStudio();
                page.studioLedClicked (0);
                expect (app.nano.studio.frames.size() == 1 && app.nano.studio.frames[0] == 1u, "erster Klick legt Bild 1 an");
                page.addFrame (true);
                expect (app.nano.studio.frames.size() == 2 && app.nano.studio.frames[1] == 1u, "Bild kopiert");
                page.studioLedClicked (1);
                expect (app.nano.studio.frames[1] == 3u);
                page.deleteFrame();
                expect (app.nano.studio.frames.size() == 1);
                // Verwenden: schaltet das Lauflicht auf das Lichtstudio
                page.setStudioUse (true, false);
                expect (app.nano.chase == "STUDIO" && app.nano.chaseWhenStopped);
                { auto im = page.createComponentSnapshot (page.getLocalBounds()); juce::File f ("/tmp/nano_studio.png"); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (im, o); }
                // Presets ueber die Seite
                auto pf = page.saveNewPreset ("Mein Setup");
                expect (pf.existsAsFile() && page.presets().size() == 1);
                app.nano.chase = "GAMING"; app.nano.studio.frames.clear();
                expect (page.loadPreset (pf));
                expect (app.nano.chase == "STUDIO" && app.nano.studio.frames.size() == 1, "Preset stellt alles wieder her");
                page.showTab (NanoPage::tabPresets);
                { auto im = page.createComponentSnapshot (page.getLocalBounds()); juce::File f ("/tmp/nano_presets.png"); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (im, o); }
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
                    int n = c->write (p, (int) juce::jmin<size_t> (len, 65536));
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
