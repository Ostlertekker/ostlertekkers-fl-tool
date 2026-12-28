#pragma once
#include <JuceHeader.h>
#include "Text.h"
#if JUCE_MAC || JUCE_LINUX
 #include <sys/stat.h>
#endif

// Lizenz fuer bezahlte Bereiche (Kick Builder).
// - Konto + Freischaltung laufen ueber den Server (server/download-stats, Endpunkte /api/account/*, /api/license/*).
// - Der Server stellt einen signierten Nachweis aus (RSA-SHA256, 14 Tage gueltig). Die App prueft die Signatur
//   mit dem eingebauten oeffentlichen Schluessel. Eine veraenderte lokale Datei schaltet daher nichts frei.
// - Offline: der letzte Nachweis gilt bis zu seinem Ablauf; danach muss einmal online geprueft werden.
namespace License
{
    // Oeffentlicher Schluessel (RSA-Modulus, hex) aus ~/.fltool-downloads/license_public_modulus.txt.
    // Leer = Lizenzsystem noch nicht eingerichtet (dann zeigt die App das ehrlich an).
    static const char* const publicModulusHex =
        "D470E05785FBF9EF1B8C76E09CB2110CB6B898A58F71E255479DBD83792ACA2F61F847938AD0818A544CD5830A9AE7E555673090FFCDEAD428D10AA81743DEBE"
        "4A6208911995C287B6011F6F5DD2F813DE8A35D116F0430D28DE5E8925A4D4A720CA6B04F098B101DC3AFC0A6C3BA1EF0EECF64A892A88CE26D3A590BE8BBA94"
        "030092E3C717FD72553D5DC5EC7A2195B8DA746DB16F148D610AF005955FCC1D870C54D9C4E320692F6F38C862C56F0CABA72D263F72205902939054C0C8D7FE"
        "6387FF8409BFD82D872BFD1B5226D16C618AC849716EF7D3CE41961805734A787C84790657EC30BF7AA4E957598C2DE015C2153C582A772849990E00B0730739";

    inline juce::String serverUrl()
    {
        auto env = testSwitch ("OTFL_LICENSE_SERVER");   // nur fuer Tests
        return env.isNotEmpty() ? env : juce::String ("https://fltool-downloads.fatbroslife.workers.dev");
    }

    inline juce::String modulus()
    {
        auto env = testSwitch ("OTFL_LICENSE_MODULUS");  // nur fuer Tests
        return env.isNotEmpty() ? env : juce::String (publicModulusHex);
    }

    inline bool configured() { return modulus().length() >= 256; }

    // Geraete-Kennung (Hash, verraet nichts ueber den Rechner)
    inline juce::String deviceId()
    {
        auto test = testSwitch ("OTFL_DEVICE_ID");      // nur fuer Tests
        if (test.isNotEmpty()) return test;
        static juce::String id = juce::SHA256 (("otfl|" + juce::SystemStats::getUniqueDeviceID()).toUTF8())
                                     .toHexString().substring (0, 32);
        return id;
    }

    // ---------------------------------------------------------------- Signaturpruefung (RSASSA-PKCS1-v1_5, SHA-256)
    inline juce::MemoryBlock fromBase64Url (juce::String s)
    {
        s = s.replaceCharacter ('-', '+').replaceCharacter ('_', '/');
        while (s.length() % 4 != 0) s << "=";
        juce::MemoryOutputStream out;
        if (! juce::Base64::convertFromBase64 (out, s)) return {};
        return out.getMemoryBlock();
    }

    inline juce::BigInteger fromBigEndian (const juce::MemoryBlock& b)
    {
        juce::MemoryBlock little (b.getSize());
        for (size_t i = 0; i < b.getSize(); ++i)
            little[i] = b[b.getSize() - 1 - i];
        juce::BigInteger v;
        v.loadFromMemoryBlock (little);
        return v;
    }

    inline bool verifySignature (const juce::String& message, const juce::MemoryBlock& signature, const juce::String& modulusHex)
    {
        juce::BigInteger n;
        n.parseString (modulusHex.trim(), 16);
        const int k = (n.getHighestBit() + 8) / 8;
        if (n.getHighestBit() < 2047 || (int) signature.getSize() != k) return false;

        auto s = fromBigEndian (signature);
        if (s.compare (n) >= 0) return false;
        s.exponentModulo (juce::BigInteger (65537), n);                       // s^e mod n

        // erwartet: 00 01 FF..FF 00 || DigestInfo(SHA-256) || Hash
        static const juce::uint8 digestInfo[] = { 0x30, 0x31, 0x30, 0x0d, 0x06, 0x09, 0x60, 0x86, 0x48, 0x01, 0x65,
                                                  0x03, 0x04, 0x02, 0x01, 0x05, 0x00, 0x04, 0x20 };
        auto hash = juce::SHA256 (message.toUTF8()).getRawData();
        juce::MemoryBlock em ((size_t) k, true);
        auto* p = static_cast<juce::uint8*> (em.getData());
        const int tail = (int) sizeof (digestInfo) + 32;
        p[0] = 0x00; p[1] = 0x01;
        for (int i = 2; i < k - tail - 1; ++i) p[i] = 0xff;
        p[k - tail - 1] = 0x00;
        memcpy (p + k - tail, digestInfo, sizeof (digestInfo));
        memcpy (p + k - 32, hash.getData(), 32);
        return s == fromBigEndian (em);
    }

    struct Proof
    {
        bool valid = false;
        juce::String reason;                 // warum ungueltig ("signature", "expired", "device", ...)
        juce::String username;
        juce::StringArray products;
        juce::int64 expires = 0, issued = 0;
    };

    inline Proof checkProof (const juce::String& proof, const juce::String& modulusHex, const juce::String& device, juce::int64 nowSeconds)
    {
        Proof r;
        auto body = proof.upToFirstOccurrenceOf (".", false, false);
        auto sig = proof.fromFirstOccurrenceOf (".", false, false);
        if (body.isEmpty() || sig.isEmpty() || modulusHex.length() < 256) { r.reason = "missing"; return r; }
        if (! verifySignature (body, fromBase64Url (sig), modulusHex)) { r.reason = "signature"; return r; }
        auto json = juce::JSON::parse (fromBase64Url (body).toString());
        r.username = json["n"].toString();
        r.expires = (juce::int64) json["exp"];
        r.issued = (juce::int64) json["iat"];
        if (auto* list = json["p"].getArray())
            for (auto& v : *list) r.products.add (v.toString());
        if (json["d"].toString() != device) { r.reason = "device"; return r; }
        if (r.expires <= nowSeconds) { r.reason = "expired"; return r; }
        r.valid = true;
        return r;
    }

    // Groesste gesehene Uhrzeit nach einer Antwort des Servers. Ein frischer, echter Nachweis traegt die Uhrzeit des Servers:
    // Die gilt dann, sonst bliebe die Lizenz gesperrt, wenn die Uhr des Rechners einmal vorging.
    inline juce::int64 seenAfter (juce::int64 before, const Proof& fresh, juce::int64 now)
    {
        const bool genuine = (fresh.valid || fresh.reason == "expired") && fresh.issued > 0;
        return genuine ? juce::jmin (fresh.issued, now) : juce::jmax (before, now);
    }

    // ---------------------------------------------------------------- Lokale Daten (Sitzung + letzter Nachweis)
    inline juce::File storeFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("OstlerTekkers FL Tool").getChildFile ("license.json");
    }

    struct Store
    {
        juce::String session, username, proof;
        juce::int64 latestSeen = 0;          // groesste gesehene Uhrzeit (gegen Zuruckstellen der Uhr)

        void load()
        {
            auto json = juce::JSON::parse (storeFile());
            session = json["session"].toString();
            username = json["username"].toString();
            proof = json["proof"].toString();
            latestSeen = (juce::int64) json["seen"];
        }

        void save() const
        {
            juce::DynamicObject::Ptr o = new juce::DynamicObject();
            o->setProperty ("session", session);
            o->setProperty ("username", username);
            o->setProperty ("proof", proof);
            o->setProperty ("seen", latestSeen);
            auto f = storeFile();
            f.getParentDirectory().createDirectory();
            f.replaceWithText (juce::JSON::toString (juce::var (o.get())));
           #if JUCE_MAC || JUCE_LINUX
            chmod (f.getFullPathName().toRawUTF8(), 0600);                  // nur fuer den eigenen Benutzer lesbar
           #endif
        }
    };

    // ---------------------------------------------------------------- Server-Anfragen (im Hintergrund)
    struct Answer
    {
        int status = 0;                      // 0 = keine Verbindung
        juce::var json;
        juce::String error() const { return json.getProperty ("error", status == 0 ? "offline" : "server").toString(); }
        bool ok() const { return status == 200 && (bool) json.getProperty ("ok", false); }
    };

    inline Answer request (const juce::String& path, const juce::String& method, const juce::var& body, const juce::String& session)
    {
        Answer a;
        juce::String headers = "Content-Type: application/json\r\nUser-Agent: OstlerTekkersFLTool\r\nX-Device: " + deviceId() + "\r\n";
        if (session.isNotEmpty()) headers << "Authorization: Session " << session << "\r\n";
        auto url = juce::URL (serverUrl() + path);
        if (method == "POST") url = url.withPOSTData (juce::JSON::toString (body, true));
        auto options = juce::URL::InputStreamOptions (method == "POST" ? juce::URL::ParameterHandling::inPostData
                                                                         : juce::URL::ParameterHandling::inAddress)
                           .withExtraHeaders (headers).withConnectionTimeoutMs (12000).withStatusCode (&a.status)
                           .withHttpRequestCmd (method);
        if (auto stream = url.createInputStream (options))
            a.json = juce::JSON::parse (stream->readEntireStreamAsString());
        else
            a.status = 0;
        return a;
    }

    // Zwei getrennte Lizenzen mit eigenen Schluesseln: KB-... = Kick Builder, NS-... = NovaStage und APC Mini MK2
    static const char* const kickBuilder = "kickbuilder";
    static const char* const novaStage = "novastage";
    inline juce::String prefixOf (const juce::String& product) { return product == novaStage ? "NS" : "KB"; }
    inline juce::String productOfKey (const juce::String& key)
    {
        auto k = key.trim().toUpperCase();
        return k.startsWith ("NS") ? novaStage : k.startsWith ("KB") ? kickBuilder : "";
    }

    // Verstaendliche Meldung fuer einen Fehlercode des Servers
    inline juce::String message (const juce::String& code)
    {
        if (code == "invalid_key")      return de ("Ungültiger Lizenzschlüssel. Bitte genau so eingeben, wie du ihn bekommen hast.");
        if (code == "already_redeemed") return de ("Dieser Schlüssel wurde bereits mit einem anderen Konto eingelöst.");
        if (code == "already_owned")    return de ("Dein Konto hat diese Lizenz schon – der Schlüssel wurde nicht verbraucht.");
        if (code == "needs_kickbuilder") return de ("Das ist ein NovaStage-Schlüssel. Gib ihn auf der Seite NovaStage oder APC Mini MK2 ein.");
        if (code == "needs_novastage")   return de ("Das ist ein Kick-Builder-Schlüssel. NovaStage und APC Mini MK2 haben einen eigenen Schlüssel (NS-…).");
        if (code == "revoked")          return de ("Dieser Schlüssel wurde gesperrt. Bitte melde dich bei OSTLERTEKKER.");
        if (code == "expired")          return de ("Dieser Schlüssel ist abgelaufen.");
        if (code == "rate_limited")     return de ("Zu viele Versuche. Bitte warte etwas und versuch es dann nochmal.");
        if (code == "offline")          return de ("Server momentan nicht erreichbar. Prüfe deine Internetverbindung und versuch es nochmal.");
        if (code == "not_configured")   return de ("Das Lizenzsystem wird gerade eingerichtet. Bitte später nochmal versuchen.");
        if (code == "wrong_login")      return de ("Benutzername oder Passwort stimmt nicht.");
        if (code == "username_taken")   return de ("Diesen Benutzernamen gibt es schon.");
        if (code == "bad_username")     return de ("Benutzername: 3–24 Zeichen, nur a–z, 0–9, Punkt, Strich oder Unterstrich.");
        if (code == "bad_password")     return de ("Passwort: mindestens 8 Zeichen.");
        if (code == "not_logged_in")    return de ("Bitte melde dich erneut an.");
        if (code == "invalid_code")     return de ("Benutzername oder Wiederherstellungscode stimmt nicht.");
        if (code == "device_limit")     return de ("Zu viele Gerätewechsel (höchstens 2 in 30 Tagen). Bitte melde dich bei OSTLERTEKKER – er kann deinen Rechner freigeben.");
        if (code == "ticket_expired")   return de ("Die Anfrage ist abgelaufen. Bitte melde dich noch einmal an.");
        if (code == "device_replaced")  return de ("Dein Konto wurde auf einen anderen Rechner übertragen. Dieser Rechner ist abgemeldet.");
        if (code == "device_mismatch")  return de ("Diese Anmeldung gehört zu einem anderen Rechner. Bitte hier neu anmelden.");
        if (code == "code_expired")     return de ("Dieser Reset-Code ist abgelaufen. Bitte OSTLERTEKKER um einen neuen.");
        if (code == "bad_name")         return de ("Name: 2–32 Zeichen – Buchstaben, Ziffern, Leerzeichen, Punkt, Strich, Unterstrich oder #. Keine Links.");
        if (code == "not_owner")        return de ("In die Supporter-Liste kann sich nur eintragen, wer den Kick Builder gekauft hat.");
        return de ("Unerwarteter Fehler (") + code + "). " + de ("Bitte später nochmal versuchen.");
    }

    // ---------------------------------------------------------------- Oeffentliche Supporter-Liste
    struct Supporters
    {
        bool ok = false;                     // false = Server nicht erreichbar
        juce::StringArray names;             // in Kauf-Reihenfolge (aelteste zuerst)
        int others = 0;                      // Kaeufer, die nicht genannt werden wollen
        static Supporters parse (const Answer& a)
        {
            Supporters r;
            if (! a.ok()) return r;
            r.ok = true;
            if (auto* arr = a.json["supporters"].getArray())
                for (auto& x : *arr) if (auto n = x["name"].toString().trim(); n.isNotEmpty()) r.names.add (n.substring (0, 40));
            r.others = juce::jmax (0, (int) a.json.getProperty ("others", 0));
            return r;
        }
    };
    // Im Hintergrund laden; done laeuft im Haupt-Thread
    inline void fetchSupporters (std::function<void (Supporters)> done)
    {
        juce::Thread::launch ([done]
        {
            auto r = Supporters::parse (request ("/api/supporters", "GET", {}, {}));
            juce::MessageManager::callAsync ([done, r] { done (r); });
        });
    }

    // ---------------------------------------------------------------- Zustand fuer die Oberflaeche
    class Manager : public juce::ChangeBroadcaster
    {
    public:
        Manager() { store.load(); }

        bool loggedIn() const          { return store.session.isNotEmpty(); }
        juce::String username() const  { return store.username; }

        // Darf das Produkt benutzt werden? Nur mit gueltig signiertem, nicht abgelaufenem Nachweis fuer dieses Geraet.
        bool unlocked (const juce::String& product) const
        {
            auto p = proof();
            return p.valid && p.products.contains (product);
        }

        Proof proof() const
        {
            auto t = juce::Time::currentTimeMillis() / 1000;
            if (store.latestSeen > t + 86400) { Proof r; r.reason = "clock"; return r; }   // Uhr zurueckgestellt
            return checkProof (store.proof, modulus(), deviceId(), t);
        }

        juce::String lastProblem;            // z. B. "offline" nach einer fehlgeschlagenen Pruefung
        bool busy = false;

        // Status beim Server holen (beim Start, alle 6 Stunden, auf Knopfdruck)
        void refresh()
        {
            if (! loggedIn() || busy) return;
            run ([session = store.session] { return request ("/api/license/status", "GET", {}, session); },
                 [this] (const Answer& a)
                 {
                     if (a.status == 401) { forget(); lastProblem = a.error(); sendChangeMessage(); return; }   // abgemeldet (z. B. anderes Geraet)
                     if (a.ok()) adopt (a);
                     else lastProblem = a.error();
                 });
        }

        void signIn (bool create, const juce::String& user, const juce::String& password, std::function<void (juce::String)> done)
        {
            juce::DynamicObject::Ptr o = new juce::DynamicObject();
            o->setProperty ("username", user.trim().toLowerCase());
            o->setProperty ("password", password);
            o->setProperty ("device", deviceId());
            juce::var body (o.get());
            run ([create, body] { return request (create ? "/api/account/register" : "/api/account/login", "POST", body, {}); },
                 [this, done] (const Answer& a)
                 {
                     if (a.error() == "new_device")
                     {
                         pendingTicket = a.json["ticket"].toString();
                         changesLeft = (int) a.json.getProperty ("changesLeft", 0);
                     }
                     if (! a.ok()) { done (a.error()); return; }
                     acceptSession (a);
                     done ({});
                     refresh();
                 });
        }

        // Neuen Rechner zum Hauptgeraet machen (nach "new_device" beim Anmelden), mit Wiederherstellungscode
        void confirmDevice (const juce::String& code, std::function<void (juce::String)> done)
        {
            juce::DynamicObject::Ptr o = new juce::DynamicObject();
            o->setProperty ("ticket", pendingTicket);
            o->setProperty ("code", code.trim());
            juce::var body (o.get());
            run ([body] { return request ("/api/account/device", "POST", body, {}); },
                 [this, done] (const Answer& a)
                 {
                     if (! a.ok()) { done (a.error()); return; }
                     pendingTicket.clear();
                     acceptSession (a);
                     done ({});
                     refresh();
                 });
        }

        juce::String pendingTicket;          // Anfrage "neues Geraet" vom Server (10 Minuten gueltig)
        int changesLeft = 0;

        // Passwort vergessen: mit Benutzername + Wiederherstellungscode (oder Reset-Code von OSTLERTEKKER)
        void resetPassword (const juce::String& user, const juce::String& code, const juce::String& password,
                            std::function<void (juce::String)> done)
        {
            juce::DynamicObject::Ptr o = new juce::DynamicObject();
            o->setProperty ("username", user.trim().toLowerCase());
            o->setProperty ("code", code.trim());
            o->setProperty ("password", password);
            o->setProperty ("device", deviceId());
            juce::var body (o.get());
            run ([body] { return request ("/api/account/reset", "POST", body, {}); },
                 [this, done] (const Answer& a)
                 {
                     if (! a.ok()) { done (a.error()); return; }
                     acceptSession (a);
                     done ({});
                     refresh();
                 });
        }

        // Neuen Wiederherstellungscode holen (der alte wird ungueltig)
        void newRecoveryCode (std::function<void (juce::String code, juce::String error)> done)
        {
            run ([session = store.session] { return request ("/api/account/recovery", "POST", juce::var (new juce::DynamicObject()), session); },
                 [this, done] (const Answer& a)
                 {
                     if (a.status == 401) { forget(); done ({}, "not_logged_in"); return; }
                     if (! a.ok()) { done ({}, a.error()); return; }
                     done (a.json["recoveryCode"].toString(), {});
                 });
        }

        juce::String lastRecoveryCode;       // nach Konto erstellen / Zuruecksetzen einmal anzeigen

        void redeem (const juce::String& key, std::function<void (juce::String)> done)
        {
            juce::DynamicObject::Ptr o = new juce::DynamicObject();
            o->setProperty ("key", key.trim());
            o->setProperty ("device", deviceId());
            juce::var body (o.get());
            run ([body, session = store.session] { return request ("/api/license/redeem", "POST", body, session); },
                 [this, done, product = productOfKey (key)] (const Answer& a)
                 {
                     if (a.status == 401) { forget(); lastProblem = a.error(); done (a.error()); return; }
                     if (! a.ok()) { done (a.error()); return; }
                     adopt (a);
                     done (unlocked (a.json.getProperty ("product", product).toString()) ? juce::String() : juce::String ("signature"));
                 });
        }

        // Supporter-Liste: freiwillig mit Discord-Namen eintragen (visible = true) oder austragen
        bool supporterListed() const { return supporterName.isNotEmpty(); }
        juce::String supporterName;          // leer = nicht in der Liste
        bool supporterHidden = false;        // von OSTLERTEKKER ausgeblendet
        void setSupporter (const juce::String& name, bool visible, std::function<void (juce::String)> done)
        {
            juce::DynamicObject::Ptr o = new juce::DynamicObject();
            o->setProperty ("name", name.trim());
            o->setProperty ("visible", visible);
            juce::var body (o.get());
            run ([body, session = store.session] { return request ("/api/account/supporter", "POST", body, session); },
                 [this, done] (const Answer& a)
                 {
                     if (a.status == 401) { forget(); done ("not_logged_in"); return; }
                     if (! a.ok()) { done (a.error()); return; }
                     takeSupporter (a.json["supporter"]);
                     done ({});
                 });
        }

        void signOut()
        {
            auto session = store.session;
            forget();
            if (session.isNotEmpty())
                juce::Thread::launch ([session] { request ("/api/account/logout", "POST", juce::var (new juce::DynamicObject()), session); });
        }

    private:
        void acceptSession (const Answer& a)
        {
            store.session = a.json["token"].toString();
            store.username = a.json["username"].toString();
            store.save();
            lastRecoveryCode = a.json.getProperty ("recoveryCode", "").toString();
        }

        void adopt (const Answer& a)
        {
            lastProblem.clear();
            auto proofText = a.json["proof"].toString();
            if (proofText.isNotEmpty()) store.proof = proofText;
            store.username = a.json.getProperty ("username", store.username).toString();
            store.latestSeen = seenAfter (store.latestSeen, checkProof (proofText, modulus(), deviceId(), juce::Time::currentTimeMillis() / 1000), juce::Time::currentTimeMillis() / 1000);
            store.save();
            if (a.json.hasProperty ("supporter")) takeSupporter (a.json["supporter"]);
            sendChangeMessage();
        }
        void takeSupporter (const juce::var& s)
        {
            supporterName = s.isObject() ? s["name"].toString() : juce::String();
            supporterHidden = s.isObject() && (bool) s.getProperty ("hidden", false);
        }

        void forget()
        {
            supporterName.clear(); supporterHidden = false;
            store = {};
            store.save();
            sendChangeMessage();
        }

        // Anfrage im Hintergrund, Ergebnis im Haupt-Thread (nur solange der Manager lebt)
        void run (std::function<Answer()> work, std::function<void (const Answer&)> then)
        {
            busy = true;
            sendChangeMessage();
            juce::Thread::launch ([work, then, safe = juce::WeakReference<Manager> (this)]
            {
                auto answer = work();
                juce::MessageManager::callAsync ([answer, then, safe]
                {
                    if (safe == nullptr) return;
                    safe->busy = false;
                    then (answer);
                    safe->sendChangeMessage();
                });
            });
        }

        Store store;
        JUCE_DECLARE_WEAK_REFERENCEABLE (Manager)
    };
}
