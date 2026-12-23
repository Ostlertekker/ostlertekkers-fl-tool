#pragma once
#include <JuceHeader.h>
#include <thread>
#include <atomic>

// Kleiner Web-Server nur auf diesem Rechner (127.0.0.1). Liefert die Hintergrund-Seiten aus,
// damit YouTube & Co. eine echte Web-Adresse als Herkunft sehen (von lokalen Dateien aus
// verweigert YouTube das Einbetten). Unterstuetzt Byte-Bereiche, die Video-Player brauchen.
class LocalServer : private juce::Thread
{
public:
    static LocalServer& get() { static LocalServer s; return s; }

    // Ordner, aus dem ausgeliefert wird (darunter: startscreen/, overlay/, flbg/)
    static juce::File root()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("OstlerTekkers FL Tool");
    }

    bool start()
    {
        if (port > 0) return true;
        stopping = false;
        for (int p = preferredPort; p < preferredPort + 10; ++p)
        {
            auto s = std::make_unique<juce::StreamingSocket>();
            if (s->createListener (p, "127.0.0.1"))
            {
                listener = std::move (s);
                port = p;
                startThread();
                return true;
            }
        }
        return false;
    }

    void stop()
    {
        stopping = true;                                    // laufende Auslieferungen (z. B. Video) brechen ab
        signalThreadShouldExit();
        if (listener) listener->close();
        stopThread (2000);
        listener.reset();                                   // Socket freigeben (nicht erst beim Programmende)
        port = 0;
        // auf die Anfrage-Threads warten: sie duerfen nach dem Programmende nicht mehr laufen (Absturz beim Beenden)
        for (int i = 0; i < 300 && active.load() > 0; ++i) juce::Thread::sleep (10);
    }
    static int activeClients() { return active.load(); }

    int getPort() const { return port; }
    bool isRunning() const { return port > 0; }

    // http://127.0.0.1:<port>/<relativ zu root()>
    juce::String urlFor (const juce::File& f) const
    {
        if (port <= 0 || ! f.isAChildOf (root())) return {};
        auto rel = f.getRelativePathFrom (root()).replaceCharacter ('\\', '/');
        juce::StringArray parts;
        parts.addTokens (rel, "/", "");
        for (auto& p : parts) p = juce::URL::addEscapeChars (p, false);
        return "http://127.0.0.1:" + juce::String (port) + "/" + parts.joinIntoString ("/");
    }

    static constexpr int preferredPort = 47666;

    // Nur die Hintergrund-Seiten und ihre Medien ausliefern - nie Einstellungen, Protokolle oder Setups
    static bool servable (const juce::String& relPath, const juce::File& file)
    {
        auto top = relPath.upToFirstOccurrenceOf ("/", false, false);
        if (! (top == "startscreen" || top == "overlay" || top == "flbg")) return false;
        if (! relPath.containsChar ('/') || relPath.contains ("..") || relPath.containsChar ('\\')) return false;
        return mimeFor (file.getFileExtension()).isNotEmpty();
    }

    ~LocalServer() override { stop(); }

private:
    LocalServer() : juce::Thread ("OstlerTekker LocalServer") {}

    void run() override
    {
        while (! threadShouldExit())
        {
            std::unique_ptr<juce::StreamingSocket> client (listener->waitForNextConnection());
            if (client == nullptr) continue;
            if (stopping || active.load() >= maxClients) continue; // Schutz gegen Ueberflutung / Programmende
            ++active;
            std::thread ([c = std::shared_ptr<juce::StreamingSocket> (std::move (client))]
                         { serve (*c); --active; }).detach();
        }
    }

    static juce::String mimeFor (const juce::String& ext)
    {
        auto e = ext.toLowerCase();
        if (e == ".html") return "text/html; charset=utf-8";
        if (e == ".png")  return "image/png";
        if (e == ".jpg" || e == ".jpeg") return "image/jpeg";
        if (e == ".gif")  return "image/gif";
        if (e == ".webp") return "image/webp";
        if (e == ".mp4" || e == ".m4v") return "video/mp4";
        if (e == ".mov")  return "video/quicktime";
        if (e == ".webm") return "video/webm";
        return {};
    }


    static void sendText (juce::StreamingSocket& s, const juce::String& t)
    {
        s.write (t.toRawUTF8(), (int) t.getNumBytesAsUTF8());
    }

    static void serve (juce::StreamingSocket& s)
    {
        // Anfrage lesen (bis Leerzeile)
        juce::MemoryBlock buf;
        char tmp[2048];
        while (buf.getSize() < 16384)
        {
            int ready = 0;
            for (int w = 0; w < 30 && ready == 0 && ! stopping; ++w) ready = s.waitUntilReady (true, 100);   // max. 3 s
            if (ready != 1 || stopping) return;
            int n = s.read (tmp, sizeof (tmp), false);
            if (n <= 0) return;
            buf.append (tmp, (size_t) n);
            if (buf.toString().contains ("\r\n\r\n")) break;
        }
        auto request = buf.toString();
        auto lines = juce::StringArray::fromLines (request);
        auto first = juce::StringArray::fromTokens (lines[0], " ", "");
        if (first.size() < 2 || (first[0] != "GET" && first[0] != "HEAD"))
        {
            sendText (s, "HTTP/1.1 405 Method Not Allowed\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
            return;
        }
        // Nur Anfragen an 127.0.0.1/localhost (schuetzt vor "DNS-Rebinding" fremder Webseiten)
        bool hostOk = false;
        for (auto& l : lines)
            if (l.startsWithIgnoreCase ("Host:"))
            {
                auto h = l.fromFirstOccurrenceOf (":", false, false).trim().upToLastOccurrenceOf (":", false, false).toLowerCase();
                hostOk = (h == "127.0.0.1" || h == "localhost");
            }
        if (! hostOk)
        {
            sendText (s, "HTTP/1.1 403 Forbidden\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
            return;
        }
        auto path = juce::URL::removeEscapeChars (first[1].upToFirstOccurrenceOf ("?", false, false)).trimCharactersAtStart ("/");
        if (path.isEmpty() || path.endsWithChar ('/')) path += "index.html";
        auto file = root().getChildFile (path);
        if (path.contains ("..") || path.containsChar ('\\') || ! file.isAChildOf (root())
            || ! servable (path, file) || ! file.existsAsFile())
        {
            sendText (s, "HTTP/1.1 404 Not Found\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
            return;
        }

        juce::int64 size = file.getSize(), from = 0, to = size - 1;
        bool partial = false;
        for (auto& l : lines)
            if (l.startsWithIgnoreCase ("Range:") && l.containsIgnoreCase ("bytes="))
            {
                auto spec = l.fromFirstOccurrenceOf ("bytes=", false, true).trim();
                auto a = spec.upToFirstOccurrenceOf ("-", false, false).trim();
                auto b = spec.fromFirstOccurrenceOf ("-", false, false).trim();
                if (a.isNotEmpty()) from = a.getLargeIntValue();
                if (b.isNotEmpty()) to = b.getLargeIntValue();
                if (a.isEmpty() && b.isNotEmpty()) { from = size - b.getLargeIntValue(); to = size - 1; }
                from = juce::jlimit ((juce::int64) 0, juce::jmax ((juce::int64) 0, size - 1), from);
                to = juce::jlimit (from, juce::jmax ((juce::int64) 0, size - 1), to);
                partial = true;
            }

        juce::String head;
        head << (partial ? "HTTP/1.1 206 Partial Content\r\n" : "HTTP/1.1 200 OK\r\n")
             << "Content-Type: " << mimeFor (file.getFileExtension()) << "\r\n"
             << "Content-Length: " << juce::String (to - from + 1) << "\r\n"
             << "Accept-Ranges: bytes\r\n"
             << "Cache-Control: no-cache\r\n"
             << "X-Content-Type-Options: nosniff\r\n"
             << "Connection: close\r\n";
        if (partial) head << "Content-Range: bytes " << juce::String (from) << "-" << juce::String (to) << "/" << juce::String (size) << "\r\n";
        head << "\r\n";
        sendText (s, head);
        if (first[0] == "HEAD") return;

        juce::FileInputStream in (file);
        if (! in.openedOk()) return;
        in.setPosition (from);
        juce::HeapBlock<char> chunk (65536);
        auto left = to - from + 1;
        while (left > 0)
        {
            int n = in.read (chunk, (int) juce::jmin ((juce::int64) 65536, left));
            if (n <= 0 || stopping || s.write (chunk, n) != n) break;
            left -= n;
        }
    }

    static constexpr int maxClients = 24;
    static inline std::atomic<int> active { 0 };
    static inline std::atomic<bool> stopping { false };
    std::unique_ptr<juce::StreamingSocket> listener;
    int port = 0;
};
