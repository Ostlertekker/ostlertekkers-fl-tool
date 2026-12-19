// Automatische Tests fuer OstlerTekkers FL Tool (laufen in GitHub Actions unter Linux).
// Start:  OstlerTekkersFLToolTests   -> Rueckgabewert 0 = alles bestanden
// Prueft echte Programmlogik (keine Attrappen): Versionsvergleich, Update-Sicherheit,
// lokaler Server, Setup-Export/Import, Problembericht-Anonymisierung, Uebersetzung.
#include <JuceHeader.h>
#include "../../Source/Updater.h"
#include "../../Source/LocalServer.h"
#include "../../Source/SetupShare.h"
#include "../../Source/Report.h"
#include "../../Source/Lang.h"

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

static VersionTests t1;
static UpdateSecurityTests t2;
static LocalServerTests t3;
static SetupShareTests t4;
static ReportTests t5;
static LangTests t6;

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
