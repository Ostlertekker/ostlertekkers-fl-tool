#pragma once
#include <JuceHeader.h>
#include "Text.h"

// Updates ueber GitHub Releases: https://github.com/Ostlertekker/ostlertekkers-fl-tool/releases
// Jedes Release enthaelt den Windows-Installer, Mac-DMG + Mac-PKG und SHA256SUMS.txt (vom Release-Workflow).
// Updates: Windows = Setup.exe, Mac = PKG (ueber Apples Installer).
// Ablauf: pruefen -> herunterladen (mit Fortschritt) -> Pruefsumme vergleichen -> installieren.
namespace UpdateConfig
{
    inline juce::String repository()
    {
        // Zum Testen ueberschreibbar, sonst fest das offizielle Repository
        auto env = testSwitch ("OTFL_UPDATE_REPO");
        return env.isNotEmpty() ? env : juce::String ("Ostlertekker/ostlertekkers-fl-tool");
    }

    inline juce::String installedVersion()
    {
        auto env = testSwitch ("OTFL_FAKE_VERSION");
        return env.isNotEmpty() ? env : juce::String (JUCE_APPLICATION_VERSION_STRING);
    }

    inline juce::String assetName()
    {
       #if JUCE_WINDOWS
        return "OstlerTekkers-FL-Tool-Windows-Setup.exe";
       #elif JUCE_MAC
        return "OstlerTekkers-FL-Tool-Mac.pkg";      // PKG: Apples Installer darf die App in "Programme" ersetzen
       #else
        return "OstlerTekkers-FL-Tool-Linux.zip";          // nur fuer Tests
       #endif
    }

    constexpr const char* checksumName = "SHA256SUMS.txt";

    // Eigener Update-Server (liefert Update-Info und Dateien, auch wenn das GitHub-Repo privat ist)
    inline juce::String server()
    {
        auto env = testSwitch ("OTFL_UPDATE_SERVER");
        return env.isNotEmpty() ? env : juce::String ("https://fltool-downloads.fatbroslife.workers.dev");
    }

    // Nur Dateien aus dem offiziellen Repository auf github.com oder vom eigenen Update-Server
    inline bool trustedUrl (const juce::String& url, const juce::String& repo)
    {
        if (url.contains ("..")) return false;
        return url.startsWith ("https://github.com/" + repo + "/releases/download/") || url.startsWith (server() + "/file/");
    }

    // Erwartete Pruefsumme fuer genau diese Datei aus SHA256SUMS.txt ("<64 hex>  <name>")
    inline juce::String expectedHash (const juce::String& sums, const juce::String& file)
    {
        for (auto& line : juce::StringArray::fromLines (sums))
        {
            auto parts = juce::StringArray::fromTokens (line.trim(), " \t", "");
            parts.removeEmptyStrings();
            if (parts.size() == 2 && parts[1].trimCharactersAtStart ("*") == file
                && parts[0].length() == 64 && parts[0].containsOnly ("0123456789abcdefABCDEF"))
                return parts[0].toLowerCase();
        }
        return {};
    }
}

namespace UpdateConfig
{
    // Zwei unabhaengige Quellen: Die Pruefsumme vom Update-Server muss mit der auf GitHub uebereinstimmen, wenn GitHub antwortet.
    // So reicht es nicht, nur einen der beiden Zugaenge zu uebernehmen, um ein falsches Update zu verteilen.
    inline juce::String agreedHash (const juce::String& fromServer, int githubStatus, const juce::String& githubSums, const juce::String& file)
    {
        if (fromServer.isEmpty()) return {};
        if (githubStatus != 200) return fromServer;                     // Repo privat oder GitHub nicht erreichbar
        return expectedHash (githubSums, file) == fromServer ? fromServer : juce::String ("mismatch");
    }
    inline bool plainVersion (const juce::String& v) { return v.isNotEmpty() && v.length() < 24 && v.containsOnly ("0123456789."); }
}

// MAJOR.MINOR.PATCH vergleichen ("v2.1.0" geht auch)
inline int compareVersions (juce::String a, juce::String b)
{
    a = a.trimCharactersAtStart ("vV").upToFirstOccurrenceOf ("-", false, false);
    b = b.trimCharactersAtStart ("vV").upToFirstOccurrenceOf ("-", false, false);
    auto pa = juce::StringArray::fromTokens (a, ".", ""), pb = juce::StringArray::fromTokens (b, ".", "");
    for (int i = 0; i < 3; ++i)
    {
        int x = pa[i].getIntValue(), y = pb[i].getIntValue();
        if (x != y) return x < y ? -1 : 1;
    }
    return 0;
}

class Updater : public juce::ChangeBroadcaster, private juce::Thread, private juce::URL::DownloadTaskListener
{
public:
    enum class State { idle, checking, upToDate, available, offline, error, downloading, verifying, ready };

    struct Release
    {
        juce::String version, notes, published, pageUrl, assetUrl, checksumUrl;
        juce::int64 assetSize = 0;
    };

    Updater() : juce::Thread ("OstlerTekker Updater") {}
    ~Updater() override { task.reset(); stopThread (4000); }

    // ---------- Zustand (nur im Haupt-Thread lesen)
    State getState() const          { return state; }
    const Release& getRelease() const { return release; }
    juce::String getMessage() const { return message; }
    double& progressRef()           { return progressValue; }
    juce::Time getLastCheck() const { return lastCheck; }
    void setLastCheck (juce::Time t) { lastCheck = t; }
    bool updateAvailable() const    { return state == State::available || state == State::downloading
                                          || state == State::verifying || state == State::ready; }

    void checkNow()
    {
        if (isThreadRunning() || state == State::downloading || state == State::verifying) return;
        job = Job::check;
        setState (State::checking, de ("Suche nach Updates …"));
        startThread();
    }

    void download()
    {
        if (release.assetUrl.isEmpty() || state == State::downloading || isThreadRunning()) return;
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("OstlerTekkersFLTool-Update");
        dir.deleteRecursively();
        dir.createDirectory();
        downloaded = dir.getChildFile (UpdateConfig::assetName());
        progressValue = 0.0;
        setState (State::downloading, de ("Update wird heruntergeladen …"));
        juce::Logger::writeToLog ("Update: Download " + release.assetUrl);
        task = juce::URL (release.assetUrl).downloadToFile (downloaded,
                   juce::URL::DownloadTaskOptions().withExtraHeaders ("User-Agent: OstlerTekkersFLTool\r\n").withListener (this));
        if (task == nullptr)
            setState (State::error, de ("Der Download konnte nicht gestartet werden."));
    }

    // Startet die Installation. Danach muss das Programm sich beenden (true = beenden).
    juce::Result install()
    {
        if (state != State::ready || ! downloaded.existsAsFile())
            return juce::Result::fail (de ("Das Update ist noch nicht bereit."));
        // Direkt vor dem Start noch einmal pruefen: Zwischen Download und Klick koennen Stunden liegen
        if (verifiedHash.isEmpty() || juce::SHA256 (downloaded).toHexString().toLowerCase() != verifiedHash)
        {
            juce::Logger::writeToLog ("Update: Datei wurde nach der Pruefung veraendert - nicht installiert");
            downloaded.deleteFile(); setState (State::error, de ("Die Datei ist beschädigt (Prüfsumme stimmt nicht). Bitte erneut versuchen."));
            return juce::Result::fail (message);
        }
        juce::Logger::writeToLog ("Update: Installation von " + release.version);
       #if JUCE_WINDOWS
        // Inno-Setup-Installer: leise mit Fortschrittsfenster, schliesst das FL Tool und startet es danach neu
        if (! downloaded.startAsProcess ("/SP- /SILENT /SUPPRESSMSGBOXES /NORESTART /CLOSEAPPLICATIONS"))
            return juce::Result::fail (de ("Der Installer konnte nicht gestartet werden."));
        return juce::Result::ok();
       #elif JUCE_MAC
        auto app = juce::File::getSpecialLocation (juce::File::currentApplicationFile);
        auto script = downloaded.getSiblingFile ("install.sh");
        script.replaceWithText (macScript(), false, false, "\n");
        juce::String cmd = "nohup /bin/sh " + quote (script.getFullPathName()) + " $PPID "
                         + quote (downloaded.getFullPathName()) + " " + quote (app.getFullPathName()) + " >/dev/null 2>&1 &";
        juce::ChildProcess launcher;
        if (! launcher.start (juce::StringArray { "/bin/sh", "-c", cmd }))
            return juce::Result::fail (de ("Die Installation konnte nicht gestartet werden."));
        launcher.waitForProcessToFinish (3000);
        return juce::Result::ok();
       #else
        return juce::Result::fail (de ("Auf diesem System gibt es keine automatische Installation."));
       #endif
    }

private:
    enum class Job { check, verify };

    static juce::String quote (const juce::String& s) { return "'" + s.replace ("'", "'\\''") + "'"; }

    // Mac: wartet bis das FL Tool beendet ist und installiert das PKG mit Apples Installer.
    // (Seit macOS 13 duerfen Apps andere Apps in "Programme" nicht einfach austauschen - der Installer schon.)
    // macOS fragt dabei einmal nach dem Passwort. Abbrechen = alte Version bleibt.
    static juce::String macScript()
    {
        return R"SH(#!/bin/sh
PID="$1"; PKG="$2"; DEST="$3"
while kill -0 "$PID" 2>/dev/null; do sleep 0.3; done
LOG="$HOME/Library/Application Support/OstlerTekkers FL Tool/update-install.log"
echo "$(date) installiere $PKG" >> "$LOG"
/usr/bin/osascript - "$PKG" >> "$LOG" 2>&1 <<'APPLESCRIPT'
on run argv
    do shell script "/usr/sbin/installer -pkg " & quoted form of (item 1 of argv) & " -target /" with administrator privileges with prompt "OstlerTekkers FL Tool wird aktualisiert."
end run
APPLESCRIPT
echo "$(date) fertig: $?" >> "$LOG"
APP="/Applications/OstlerTekkers FL Tool.app"
[ -d "$APP" ] || APP="$DEST"
open "$APP"
)SH";
    }

    void setState (State s, const juce::String& msg)
    {
        state = s;
        message = msg;
        sendChangeMessage();
    }

    // Ergebnis aus dem Hintergrund-Thread in den Haupt-Thread bringen
    void post (std::function<void()> fn)
    {
        juce::MessageManager::callAsync ([safe = juce::WeakReference<Updater> (this), fn]
        {
            if (safe != nullptr) fn();
        });
    }

    static juce::String fetch (const juce::String& url, int& status)
    {
        status = 0;
        auto stream = juce::URL (url).createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                                             .withExtraHeaders ("Accept: application/vnd.github+json\r\nUser-Agent: OstlerTekkersFLTool")
                                                             .withConnectionTimeoutMs (8000)
                                                             .withNumRedirectsToFollow (5)
                                                             .withStatusCode (&status));
        return stream != nullptr ? stream->readEntireStreamAsString() : juce::String();
    }

    void run() override
    {
        if (job == Job::check) runCheck();
        else runVerify();
    }

    void runCheck()
    {
        int status = 0;
        auto api = testSwitch ("OTFL_UPDATE_API");        // nur fuer Tests
        juce::String text;
        if (api.isNotEmpty()) text = fetch (api, status);
        else
        {
            // zuerst der eigene Server (funktioniert auch mit privatem Repo), sonst direkt GitHub
            text = fetch (UpdateConfig::server() + "/api/update/latest", status);
            if (status != 200)
            {
                juce::Logger::writeToLog ("Update: eigener Server antwortet " + juce::String (status) + ", frage GitHub");
                int st2 = 0;
                auto t2 = fetch ("https://api.github.com/repos/" + UpdateConfig::repository() + "/releases/latest", st2);
                if (st2 == 200 || status == 0) { text = t2; status = st2; }
            }
        }
        auto now = juce::Time::getCurrentTime();
        if (threadShouldExit()) return;

        if (status == 0)
        {
            juce::Logger::writeToLog ("Update: keine Verbindung zu GitHub");
            post ([this, now] { lastCheck = now; setState (State::offline, de ("Keine Internetverbindung. Später erneut versuchen.")); });
            return;
        }
        if (status == 404)
        {
            // Noch kein Release veroeffentlicht
            post ([this, now] { lastCheck = now; setState (State::upToDate, de ("Noch keine Version veröffentlicht – du bist aktuell.")); });
            return;
        }
        if (status != 200)
        {
            juce::Logger::writeToLog ("Update: GitHub antwortet mit Status " + juce::String (status));
            post ([this, now, status] { lastCheck = now; setState (State::error, de ("Der Update-Server ist gerade nicht erreichbar (Fehler ")
                                                                                + juce::String (status) + ")."); });
            return;
        }

        auto json = juce::JSON::parse (text);
        Release r;
        r.version = json["tag_name"].toString().trimCharactersAtStart ("vV");
        r.notes = json["body"].toString().trim();
        r.published = json["published_at"].toString();
        r.pageUrl = json["html_url"].toString();
        if (auto* assets = json["assets"].getArray())
            for (auto& a : *assets)
            {
                auto name = a["name"].toString();
                if (name == UpdateConfig::assetName()) { r.assetUrl = a["browser_download_url"].toString(); r.assetSize = (juce::int64) a["size"]; }
                if (name == UpdateConfig::checksumName) r.checksumUrl = a["browser_download_url"].toString();
            }

        // Nur Dateien aus dem offiziellen Repository auf github.com annehmen
        auto trusted = [api] (const juce::String& url)
        {
            if (api.isNotEmpty()) return true;                                 // Testmodus
            return UpdateConfig::trustedUrl (url, UpdateConfig::repository());
        };
        if (! trusted (r.assetUrl))    r.assetUrl = {};
        if (! trusted (r.checksumUrl)) r.checksumUrl = {};

        bool newer = r.version.isNotEmpty() && compareVersions (UpdateConfig::installedVersion(), r.version) < 0;
        juce::Logger::writeToLog ("Update: installiert " + UpdateConfig::installedVersion() + ", neueste " + r.version);
        post ([this, r, newer, now]
        {
            lastCheck = now;
            release = r;
            if (! newer) setState (State::upToDate, de ("Du hast die neueste Version."));
            else if (r.assetUrl.isEmpty()) setState (State::error, de ("Version ") + r.version + de (" ist erschienen, aber ohne Installationsdatei für dieses System."));
            else setState (State::available, de ("Version ") + r.version + de (" ist verfügbar."));
        });
    }

    // Echte Updates zaehlen: kurze anonyme Meldung (nur Version + System) an die eigene Download-Statistik.
    // Der Server zaehlt Updates aus OSTLERTEKKERs eigenem Netz nicht mit. Fehler sind egal (Update geht trotzdem).
    static void reportUpdate (const juce::String& version)
    {
       #if JUCE_WINDOWS || JUCE_MAC
        auto endpoint = testSwitch ("OTFL_PING_URL"); if (endpoint.isEmpty()) endpoint = "https://fltool-downloads.fatbroslife.workers.dev/api/ping";
        if (testSwitch ("OTFL_NO_PING").isNotEmpty()) return;
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("kind", "update");
        o->setProperty ("version", version);
       #if JUCE_WINDOWS
        o->setProperty ("os", "windows");
       #else
        o->setProperty ("os", "mac");
       #endif
        auto body = juce::JSON::toString (juce::var (o.get()), true);
        auto in = juce::URL (endpoint).withPOSTData (body).createInputStream (
            juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                .withExtraHeaders ("Content-Type: application/json\r\nUser-Agent: OstlerTekkersFLTool\r\n").withConnectionTimeoutMs (4000));
        if (in != nullptr) in->readEntireStreamAsString();
        juce::Logger::writeToLog ("Update gemeldet (Statistik): " + juce::String (in != nullptr ? "ok" : "nicht erreichbar"));
       #else
        juce::ignoreUnused (version);
       #endif
    }

    void runVerify()
    {
        // Pruefsumme aus SHA256SUMS.txt mit der heruntergeladenen Datei vergleichen
        juce::String expected;
        if (release.checksumUrl.isNotEmpty())
        {
            int status = 0;
            auto sums = fetch (release.checksumUrl, status);
            expected = UpdateConfig::expectedHash (sums, UpdateConfig::assetName());
            if (! release.checksumUrl.startsWith ("https://github.com/") && testSwitch ("OTFL_UPDATE_API").isEmpty() && UpdateConfig::plainVersion (release.version))
            {
                int st2 = 0; auto second = fetch ("https://github.com/" + UpdateConfig::repository() + "/releases/download/v" + release.version + "/" + UpdateConfig::checksumName, st2);
                expected = UpdateConfig::agreedHash (expected, st2, second, UpdateConfig::assetName());
                juce::Logger::writeToLog ("Update: Gegenprobe bei GitHub, Antwort " + juce::String (st2) + (expected == "mismatch" ? ", ABWEICHUNG" : ""));
            }
        }
        auto actual = juce::SHA256 (downloaded).toHexString().toLowerCase();
        bool ok = expected.isNotEmpty() && expected == actual;
        juce::Logger::writeToLog ("Update: SHA-256 erwartet " + expected + ", berechnet " + actual);
        verifiedHash = ok ? expected : juce::String();
        if (ok) reportUpdate (release.version);
        post ([this, ok, expected]
        {
            if (ok) { setState (State::ready, de ("Update ist heruntergeladen und geprüft.")); return; }
            downloaded.deleteFile();
            setState (State::error, expected.isEmpty()
                                        ? de ("Für dieses Update fehlt die Prüfsumme. Aus Sicherheitsgründen wird es nicht installiert.")
                                        : de ("Die Datei ist beschädigt (Prüfsumme stimmt nicht). Bitte erneut versuchen."));
        });
    }

    // ---------- Download-Rueckmeldungen (kommen aus dem Download-Thread)
    void progress (juce::URL::DownloadTask*, juce::int64 done, juce::int64 total) override
    {
        auto t = total > 0 ? total : release.assetSize;
        if (t > 0) post ([this, done, t] { progressValue = (double) done / (double) t; sendChangeMessage(); });
    }

    void finished (juce::URL::DownloadTask* t, bool success) override
    {
        bool ok = success && ! t->hadError() && t->statusCode() < 400;
        post ([this, ok]
        {
            task.reset();
            if (! ok)
            {
                juce::Logger::writeToLog ("Update: Download fehlgeschlagen");
                downloaded.deleteFile();
                setState (State::error, de ("Der Download ist fehlgeschlagen. Bitte Internetverbindung prüfen und erneut versuchen."));
                return;
            }
            progressValue = 1.0;
            setState (State::verifying, de ("Update wird geprüft …"));
            job = Job::verify;
            startThread();
        });
    }

    State state = State::idle;
    Job job = Job::check;
    Release release;
    juce::String message;
    double progressValue = 0.0;
    juce::Time lastCheck;
    juce::File downloaded;
    juce::String verifiedHash;
    std::unique_ptr<juce::URL::DownloadTask> task;

    JUCE_DECLARE_WEAK_REFERENCEABLE (Updater)
};
