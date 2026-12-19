#pragma once
#include <JuceHeader.h>
#include "Text.h"

// Updates ueber GitHub Releases: https://github.com/Ostlertekker/ostlertekkers-fl-tool/releases
// Jedes Release enthaelt den Windows-Installer, die Mac-DMG und SHA256SUMS.txt (vom Release-Workflow).
// Ablauf: pruefen -> herunterladen (mit Fortschritt) -> Pruefsumme vergleichen -> installieren.
namespace UpdateConfig
{
    inline juce::String repository()
    {
        // Zum Testen ueberschreibbar, sonst fest das offizielle Repository
        auto env = juce::SystemStats::getEnvironmentVariable ("OTFL_UPDATE_REPO", {});
        return env.isNotEmpty() ? env : juce::String ("Ostlertekker/ostlertekkers-fl-tool");
    }

    inline juce::String installedVersion()
    {
        auto env = juce::SystemStats::getEnvironmentVariable ("OTFL_FAKE_VERSION", {});
        return env.isNotEmpty() ? env : juce::String (JUCE_APPLICATION_VERSION_STRING);
    }

    inline juce::String assetName()
    {
       #if JUCE_WINDOWS
        return "OstlerTekkers-FL-Tool-Windows-Setup.exe";
       #elif JUCE_MAC
        return "OstlerTekkers-FL-Tool-Mac.dmg";
       #else
        return "OstlerTekkers-FL-Tool-Linux.zip";          // nur fuer Tests
       #endif
    }

    constexpr const char* checksumName = "SHA256SUMS.txt";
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
        juce::Logger::writeToLog ("Update: Installation von " + release.version);
       #if JUCE_WINDOWS
        // Inno-Setup-Installer: leise mit Fortschrittsfenster, schliesst das FL Tool und startet es danach neu
        if (! downloaded.startAsProcess ("/SP- /SILENT /SUPPRESSMSGBOXES /NORESTART /CLOSEAPPLICATIONS"))
            return juce::Result::fail (de ("Der Installer konnte nicht gestartet werden."));
        return juce::Result::ok();
       #elif JUCE_MAC
        auto app = juce::File::getSpecialLocation (juce::File::currentApplicationFile);
        if (! app.getParentDirectory().hasWriteAccess())
        {
            downloaded.startAsProcess();      // DMG oeffnen, App von Hand in "Programme" ziehen
            return juce::Result::fail (de ("Keine Schreibrechte für ") + app.getParentDirectory().getFullPathName()
                                       + de (". Die DMG wurde geöffnet – bitte die App von Hand in „Programme“ ziehen."));
        }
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

    // Mac: wartet bis das FL Tool beendet ist, tauscht die App aus der DMG aus (alte bleibt bei Fehler erhalten)
    static juce::String macScript()
    {
        return R"SH(#!/bin/sh
PID="$1"; DMG="$2"; DEST="$3"
while kill -0 "$PID" 2>/dev/null; do sleep 0.3; done
MNT=$(mktemp -d /tmp/otfl.XXXXXX)
if ! hdiutil attach -nobrowse -quiet -mountpoint "$MNT" "$DMG"; then open "$DEST"; exit 1; fi
SRC=$(find "$MNT" -maxdepth 1 -name "*.app" | head -n 1)
if [ -z "$SRC" ]; then hdiutil detach -quiet "$MNT"; open "$DEST"; exit 1; fi
rm -rf "$DEST.new" "$DEST.old"
if ! ditto "$SRC" "$DEST.new"; then hdiutil detach -quiet "$MNT"; rm -rf "$DEST.new"; open "$DEST"; exit 1; fi
hdiutil detach -quiet "$MNT"
if mv "$DEST" "$DEST.old" && mv "$DEST.new" "$DEST"; then rm -rf "$DEST.old"; else [ -d "$DEST.old" ] && mv "$DEST.old" "$DEST"; fi
xattr -cr "$DEST" 2>/dev/null
codesign --force --deep -s - "$DEST" 2>/dev/null
open "$DEST"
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
        auto api = juce::SystemStats::getEnvironmentVariable ("OTFL_UPDATE_API", {});        // nur fuer Tests
        auto text = fetch (api.isNotEmpty() ? api : "https://api.github.com/repos/" + UpdateConfig::repository() + "/releases/latest", status);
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
            post ([this, now, status] { lastCheck = now; setState (State::error, de ("GitHub ist gerade nicht erreichbar (Fehler ")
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

    void runVerify()
    {
        // Pruefsumme aus SHA256SUMS.txt mit der heruntergeladenen Datei vergleichen
        juce::String expected;
        if (release.checksumUrl.isNotEmpty())
        {
            int status = 0;
            auto sums = fetch (release.checksumUrl, status);
            for (auto& line : juce::StringArray::fromLines (sums))
                if (line.trim().endsWith (UpdateConfig::assetName()))
                    expected = line.trim().upToFirstOccurrenceOf (" ", false, false).toLowerCase();
        }
        auto actual = juce::SHA256 (downloaded).toHexString().toLowerCase();
        bool ok = expected.isNotEmpty() && expected == actual;
        juce::Logger::writeToLog ("Update: SHA-256 erwartet " + expected + ", berechnet " + actual);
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
    std::unique_ptr<juce::URL::DownloadTask> task;

    JUCE_DECLARE_WEAK_REFERENCEABLE (Updater)
};
