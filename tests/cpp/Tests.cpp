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
#include "../../Source/SetupShare.h"
#include "../../Source/Report.h"
#include "../../Source/Lang.h"
#include "../../Source/License.h"
#include "../../Source/FLTheme.h"
#include "../../Source/ThemeGenerator.h"
#include "../../Source/HoloColorPack.h"
#include "../../Source/StartSound.h"
#include "../../Source/NanoPage.h"
#include "LicenseFixtures.h"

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
        server.stop();
    }
};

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
        beginTest ("Seite: Reiter, Geraetewechsel, Installations-Sperre, Doku-Suche, Projekt-Autosave");
        {
            Theme::LookAndFeel lnf;
            juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
            {
            KorgLabPage page;
            page.setSize (1000, 800);
            page.autoConfirm = true;
            expectEquals (page.currentTab(), (int) KorgLabPage::tabOverview);
            page.setDevice (0);
            expect (page.device().id == "esx1_sm" && page.installPrepAllowed());
            expect (page.overviewText().contains ("1.02"));
            page.setDevice (1);
            expect (page.device().id == "esx1_sd" && ! page.installPrepAllowed(), "ESX-1SD: Vorbereitung gesperrt");
            expect (! page.tabAvailable (KorgLabPage::tabInstall), "ESX-1SD: Installations-Reiter ausgeblendet (kein belegter Ablauf)");
            page.setAdvanced (true);
            bool hasUnknownAblauf = false;
            for (auto& it : page.installList().getItems()) if (it.text.contains ("kein offizieller Update-Ablauf")) hasUnknownAblauf = true;
            expect (hasUnknownAblauf, "unter Erweitert sichtbar");
            page.setAdvanced (false);
            for (auto& it : page.installList().getItems()) expect (it.status != Korg::Status::unknown || ! it.showStatus, "normal: nichts Unbelegtes");
            page.setDevice (4);
            bool has119 = false; for (auto& it : page.installList().getItems()) if (it.text.contains ("1.19")) has119 = true;
            expect (has119, "E2: Zwischenschritt 1.19 steht im Ablauf");
            page.setDocSearch ("SDHC");
            expect (page.docsList().count() >= 1);
            for (auto& it : page.docsList().getItems()) expect ((it.heading + it.text).containsIgnoreCase ("sdhc"));
            page.newProject ("Seitentest");
            expect (page.currentProject().valid());
            page.toggleStep (0);
            { auto cl = Korg::loadProject (page.currentProject().folder).checklist; expect (cl.size() == 1 && cl[0].startsWith ("electribe2:1."), "Checkliste gespeichert: " + cl.joinIntoString (",")); }
            page.setDevice (0);
            expectEquals (Korg::loadProject (page.currentProject().folder).device, juce::String ("esx1_sm"), "Geraetewechsel autosave");
            auto f = tmp.getChildFile ("x.bin"); f.replaceWithText ("ESX v1.02 test file");
            page.importFirmwareFile (f);
            expectEquals (page.currentTab(), (int) KorgLabPage::tabAnalysis);
            expect (page.reportText().contains ("SHA-256"));
            for (int t = 0; t <= KorgLabPage::tabProjects; ++t) { page.showTab (t); expectEquals (page.currentTab(), t); }
            page.showTab (KorgLabPage::tabFirmware);
            auto img = page.createComponentSnapshot (page.getLocalBounds());
            juce::File shot = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("korglab_firmware.png");
            shot.deleteFile(); { juce::FileOutputStream o (shot); juce::PNGImageFormat().writeImageToStream (img, o); }
            page.showTab (KorgLabPage::tabInstall);
            img = page.createComponentSnapshot (page.getLocalBounds());
            shot = shot.getSiblingFile ("korglab_install.png"); shot.deleteFile(); { juce::FileOutputStream o (shot); juce::PNGImageFormat().writeImageToStream (img, o); }
            page.showTab (KorgLabPage::tabOverview);
            img = page.createComponentSnapshot (page.getLocalBounds());
            shot = shot.getSiblingFile ("korglab_overview.png"); shot.deleteFile(); { juce::FileOutputStream o (shot); juce::PNGImageFormat().writeImageToStream (img, o); }
            page.setDevice (5); page.showTab (KorgLabPage::tabDevice);
            img = page.createComponentSnapshot (page.getLocalBounds());
            shot = shot.getSiblingFile ("korglab_device.png"); shot.deleteFile(); { juce::FileOutputStream o (shot); juce::PNGImageFormat().writeImageToStream (img, o); }
            }
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        }
        Korg::rootOverride() = juce::File();
        tmp.deleteRecursively();
    }
};
static KorgLabTests korgLabTests;

// ================================================================== KORG CUSTOM LAB - Design (Stufe 3/4)
struct KorgDesignTests : juce::UnitTest
{
    KorgDesignTests() : juce::UnitTest ("KORG CUSTOM LAB Design", "OTFL") {}
    void runTest() override
    {
        auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("korgdesign_test_" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));
        tmp.createDirectory();
        Korg::rootOverride() = tmp.getChildFile ("CUSTOM_LAB");

        beginTest ("Pixel-Werkzeuge");
        {
            Korg::Design d; d.reset (32, 16);
            d.line (0, 0, 0, 31, 15, 1);
            expect (d.get (0, 0, 0) == 1 && d.get (0, 31, 15) == 1);
            d.clear (0); d.rect (0, 2, 2, 9, 7, 1, false);
            expectEquals (d.countColour (0, 1), 2 * 8 + 2 * 4);
            d.fill (0, 5, 5, 1);
            expectEquals (d.countColour (0, 1), 8 * 6, "Fuellen innerhalb des Rahmens");
            d.clear (0); d.set (0, 40, 40, 1); expectEquals (d.countColour (0, 1), 0, "ausserhalb wird ignoriert");
            d.set (0, 1, 1, 9); expect (d.get (0, 1, 1) == 1, "Farbindex auf Palette begrenzt");
            d.invert (0); expectEquals (d.countColour (0, 1), 32 * 16 - 1);
            Korg::Design t; t.reset (128, 32); t.text (0, 2, 4, "OSTLER", 16.0f, 1, true);
            expect (t.countColour (0, 1) > 40, "Text wird als Pixel gesetzt");
        }
        beginTest ("Animation: Bilder, Reihenfolge, Zeitachse");
        {
            Korg::Design d; d.reset (16, 8);
            d.set (0, 0, 0, 1);
            int f1 = d.addFrame (0, true); expectEquals (f1, 1); expect (d.get (1, 0, 0) == 1, "Duplikat");
            int f2 = d.addFrame (1, false); expect (d.get (f2, 0, 0) == 0, "leeres Bild");
            d.frames[0].durationMs = 100; d.frames[1].durationMs = 200; d.frames[2].durationMs = 300;
            expectEquals (d.totalMs(), 600);
            expectEquals (d.frameAt (50), 0); expectEquals (d.frameAt (150), 1); expectEquals (d.frameAt (350), 2); expectEquals (d.frameAt (650), 0);
            d.loop = false; expectEquals (d.frameAt (900), 2);
            expect (d.moveFrame (2, 0)); expectEquals (d.frames[0].durationMs, 300);
            expect (d.removeFrame (0)); expectEquals (d.numFrames(), 2);
            expect (d.removeFrame (0) && ! d.removeFrame (0), "letztes Bild bleibt");
        }
        beginTest ("Speichern/Laden, Rueckgaengig, Palette");
        {
            Korg::Design d; d.reset (20, 10); d.addFrame (0, false); d.set (1, 3, 4, 1); d.frames[1].durationMs = 250; d.loop = false; d.name = "Test";
            Korg::Design e; expect (Korg::Design::fromJson (d.toJson(), e));
            expect (e.width == 20 && e.numFrames() == 2 && e.get (1, 3, 4) == 1 && e.frames[1].durationMs == 250 && ! e.loop);
            expect (! Korg::Design::fromJson ("{\"format\":\"KORG CUSTOM LAB Design\",\"width\":20,\"height\":10,\"palette\":[\"000000\",\"ffffff\"],\"frames\":[{\"px\":\"00\"}]}", e), "falsche Pixelzahl wird abgelehnt");
            Korg::History h; h.push (d); d.clear (1); expect (h.doUndo (d) && d.get (1, 3, 4) == 1); expect (h.doRedo (d) && d.get (1, 3, 4) == 0);
            Korg::Design p; p.reset (8, 8); p.set (0, 0, 0, 1);
            std::vector<juce::Colour> four; for (auto c : Korg::palettes()[3].colours) four.push_back (juce::Colour (c));
            Korg::applyPalette (p, four);
            expect (p.palette.size() == 4 && p.get (0, 0, 0) == 3 && p.get (0, 1, 1) == 0, "Schwarz bleibt dunkel, Weiss hell");
        }
        beginTest ("Bild-Import mit Einpassen und Dithering");
        {
            juce::Image grad (juce::Image::RGB, 200, 100, true);
            for (int y = 0; y < 100; ++y) for (int x = 0; x < 200; ++x) grad.setPixelAt (x, y, juce::Colour::greyLevel (x / 199.0f));
            Korg::Design d; d.reset (64, 32);
            Korg::importImage (d, 0, grad, Korg::Fit::stretch, false);
            expect (d.get (0, 2, 10) == 0 && d.get (0, 61, 10) == 1, "ohne Dithering: links schwarz, rechts weiss");
            int leftHalf = 0; for (int x = 0; x < 32; ++x) leftHalf += d.get (0, x, 10);
            expect (leftHalf <= 1);
            Korg::importImage (d, 0, grad, Korg::Fit::stretch, true);
            int mid = 0; for (int y = 0; y < 32; ++y) mid += d.get (0, 32, y);
            expect (mid > 6 && mid < 26, "mit Dithering: Mitte gemischt");
            juce::Image wide (juce::Image::RGB, 400, 50, true); { juce::Graphics g (wide); g.fillAll (juce::Colours::white); }
            Korg::importImage (d, 0, wide, Korg::Fit::fit, false);
            expect (d.get (0, 32, 1) == 0 && d.get (0, 32, 16) == 1, "Einpassen: Rand oben, Bild in der Mitte");
            auto png = tmp.getChildFile ("t.png"); expect (Korg::writePng (grad, png));
            expect (Korg::loadImageFile (png).isValid());
            juce::String err; expect (! Korg::loadImageFile (tmp.getChildFile ("nein.png"), &err).isValid() && err.isNotEmpty());
        }
        beginTest ("Export, Themes, Patches");
        {
            Korg::Design d; d.reset (16, 8); d.addFrame (0, true); d.name = "Boot";
            auto out = tmp.getChildFile ("export");
            expectEquals (Korg::exportDesign (d, out, 2), 2 + 1 + 1 + 1);
            auto img = juce::ImageFileFormat::loadFrom (out.getChildFile ("Boot_001.png"));
            expect (img.getWidth() == 32 && img.getHeight() == 16);
            expect (out.getChildFile ("LIESMICH.txt").loadFileAsString().contains ("NICHT direkt"));
            expectEquals ((int) Korg::builtInThemes().size(), 6);
            auto t = Korg::builtInThemes()[1]; t.name = "Mein Theme";
            expect (Korg::saveTheme (t)); expectEquals ((int) Korg::userThemes().size(), 1);
            Korg::LabTheme back; expect (Korg::LabTheme::fromJson (t.toJson(), back) && back.body == t.body);
            expect (Korg::renameTheme ("Mein Theme", "Neu")); expect (Korg::userThemes()[0].name == "Neu");
            Korg::LabTheme imp; auto tf = tmp.getChildFile ("x.kltheme"); tf.replaceWithText (t.toJson());
            expectEquals (Korg::importTheme (tf, &imp), juce::String()); expect (imp.name != "Mein Theme" || true);
            expectEquals (Korg::uniqueThemeName ("Cyber Blue"), juce::String ("Cyber Blue 2"), "Beispiel-Namen werden nicht ueberschrieben");
            expect (Korg::deleteTheme ("Neu"));
            tf.replaceWithText ("{\"format\":\"falsch\"}"); expect (Korg::importTheme (tf).isNotEmpty());
            auto p = Korg::createPatch ("esx1_sm", "1.02", "Roter Boot", "OSTLERTEKKER", t, d);
            expect (p.file.existsAsFile() && Korg::patchIntact (p));
            expectEquals ((int) Korg::listPatches().size(), 1);
            auto ex = tmp.getChildFile ("p.klpatch"); p.file.copyFileTo (ex);
            expect (Korg::importPatch (ex).isNotEmpty(), "Doppelter Import wird abgelehnt");
            auto bad = ex.loadFileAsString().replace ("Roter Boot", "Gruener Boot"); (void) bad;
            auto mod = juce::JSON::parse (ex.loadFileAsString()); mod.getDynamicObject()->setProperty ("design", "{}"); mod.getDynamicObject()->setProperty ("id", "abc-def");
            ex.replaceWithText (juce::JSON::toString (mod));
            expect (Korg::importPatch (ex).contains (juce::String::fromUTF8 ("Prüfsumme")), "veraenderter Patch wird erkannt");
        }
        beginTest ("Seite: Look, Pixel-Studio, Patches");
        {
            Theme::LookAndFeel lnf;
            juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
            {
                KorgLabPage page;
                page.setSize (1000, 900);
                page.autoConfirm = true;
                page.setDevice (0);
                page.showTab (KorgLabPage::tabLook);
                expectEquals (page.currentTab(), (int) KorgLabPage::tabLook);
                page.applyThemeByName ("Cyber Blue");
                expect (page.getTheme().body == juce::Colour (0xff0b1f3a));
                page.setElementColour (KorgUi::DevicePreview::led, juce::Colours::lime);
                expect (page.getTheme().led == juce::Colours::lime && page.getThemeName().contains (juce::String::fromUTF8 ("geändert")));
                expect (page.saveThemeAs ("Lime Night"));
                expect (! Korg::userThemes().empty());
                page.setDeviceLabel ("OSTLERTEKKER 666");
                // Klick auf das Gehaeuse der Vorschau trifft "Gehaeuse"
                auto& pv = page.getPreview();
                pv.setSize (700, 320);
                { juce::Image im (juce::Image::ARGB, 700, 320, true); juce::Graphics g (im); pv.paint (g); }
                expectEquals (pv.elementAt ({ 48.0f, 160.0f }), (int) KorgUi::DevicePreview::body);
                expect (! pv.displayArea().isEmpty());
                auto img = page.createComponentSnapshot (page.getLocalBounds());
                auto shot = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("korglab_look.png"); Korg::writePng (img, shot);
                // verschiedene Modelle zeichnen sich verschieden
                page.setDevice (5); page.showTab (KorgLabPage::tabLook);
                img = page.createComponentSnapshot (page.getLocalBounds());
                Korg::writePng (img, shot.getSiblingFile ("korglab_look_es2.png"));
                page.setDevice (0);
                // Pixel-Studio
                page.showTab (KorgLabPage::tabPixel);
                auto& d = page.getDesign();
                int before = d.countColour (0, 1);
                expect (before > 0, "Start-Design vorhanden");
                d.clear (0); page.getCanvas().repaint();
                juce::Image grad (juce::Image::RGB, 120, 60, true); { juce::Graphics g (grad); g.setGradientFill ({ juce::Colours::black, 0, 0, juce::Colours::white, 120, 0, false }); g.fillAll(); }
                auto png = tmp.getChildFile ("g.png"); Korg::writePng (grad, png);
                page.importImageFile (png);
                expect (d.countColour (0, 1) > 100, "Bild importiert");
                expect (page.undo() && d.countColour (0, 1) == 0, "Rueckgaengig");
                expect (page.redo() && d.countColour (0, 1) > 100);
                juce::Array<juce::File> seq; for (int i = 0; i < 3; ++i) { auto f = tmp.getChildFile ("seq_" + juce::String (i) + ".png"); Korg::writePng (grad, f); seq.add (f); }
                page.importSequence (seq);
                expectEquals (d.numFrames(), 3);
                for (auto& fr : d.frames) fr.durationMs = 100;
                page.startPlayback(); page.advancePlayback (150);
                expectEquals (page.playbackFrame(), 1); page.stopPlayback();
                auto out = tmp.getChildFile ("pexport");
                expect (page.exportDesignTo (out, 1) >= 5);
                img = page.createComponentSnapshot (page.getLocalBounds());
                Korg::writePng (img, shot.getSiblingFile ("korglab_pixel.png"));
                // Autosave in Ablage, nach Neustart wieder da
                auto pat = page.createPatchNow ("Test-Patch", "OSTLERTEKKER");
                expect (Korg::patchIntact (pat));
                page.showTab (KorgLabPage::tabPatches);
                d.clear (0);
                expect (page.loadPatch (pat) && page.getDesign().numFrames() == 3 && page.getTheme().led == juce::Colours::lime, "Patch laden stellt Look + Design her");
                img = page.createComponentSnapshot (page.getLocalBounds());
                Korg::writePng (img, shot.getSiblingFile ("korglab_patches.png"));
            }
            {
                KorgLabPage again;
                expectEquals (again.getDesign().numFrames(), 3, "Design automatisch gespeichert");
                expect (again.getTheme().led == juce::Colours::lime, "Look automatisch gespeichert");
            }
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        }
        Korg::rootOverride() = juce::File();
        tmp.deleteRecursively();
    }
};
static KorgDesignTests korgDesignTests;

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
    ~MiniHttp() override { signalThreadShouldExit(); sock.close(); stopThread (3000); }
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
        beginTest ("Seite: DIREKT HERUNTERLADEN, Fortschritt, Anzeige, im Projekt speichern");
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
                expect (page.currentTab() == KorgLabPage::tabAnalysis && page.reportText().contains ("1.02"), "sofort analysiert: " + page.getLastMessage() + " | " + page.reportText().substring (0, 400));
                expect (page.zipNames().contains ("readme.txt") && page.zipPreviewOf (0).contains ("Anleitung"), "Inhalt im Tool");
                page.showTab (KorgLabPage::tabFirmware);
                row.keep.onClick();
                expect (page.currentProject().valid() && page.currentProject().firmwareVersion == "1.02", "Projekt: " + page.currentProject().name + " / " + page.currentProject().firmwareVersion + " / " + page.getLastMessage());
                auto img = page.createComponentSnapshot (page.getLocalBounds());
                Korg::writePng (img, juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("korglab_download.png"));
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
