#pragma once
#include <JuceHeader.h>
#include "BinaryData.h"
#include <optional>
#include <array>
#include <map>

// KORG CUSTOM LAB - Kern ohne Oberflaeche: Geraeteprofile, Firmware-Datenbank, Import, Analyse,
// Vergleich, Projekte, Sicherungen und Protokoll. Alles hier ist testbar und unabhaengig von der UI.
//
// Grundsatz: Nichts wird erfunden. Jede Angabe in den Profilen hat einen Status
// (VERIFIED_OFFICIAL, VERIFIED_COMMUNITY, EXPERIMENTAL, UNKNOWN, UNSUPPORTED) und eine Quelle.
// Firmware-Dateien von KORG werden nicht mitgeliefert - nur importiert, was der Nutzer selbst besitzt.
namespace Korg
{
    inline juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

    // ------------------------------------------------------------------ Status
    enum class Status { verifiedOfficial, verifiedCommunity, experimental, unknown, unsupported };
    inline Status statusFrom (const juce::String& s)
    {
        if (s == "VERIFIED_OFFICIAL") return Status::verifiedOfficial;
        if (s == "VERIFIED_COMMUNITY") return Status::verifiedCommunity;
        if (s == "EXPERIMENTAL") return Status::experimental;
        if (s == "UNSUPPORTED") return Status::unsupported;
        return Status::unknown;
    }
    inline juce::String statusLabel (Status s)
    {
        switch (s)
        {
            case Status::verifiedOfficial:  return u8 ("Offiziell belegt");
            case Status::verifiedCommunity: return u8 ("Community-Quelle");
            case Status::experimental:      return u8 ("Experimentell");
            case Status::unsupported:       return u8 ("Nicht unterstützt");
            default:                        return u8 ("Unbekannt / nicht geprüft");
        }
    }
    inline juce::Colour statusColour (Status s)
    {
        switch (s)
        {
            case Status::verifiedOfficial:  return juce::Colour (0xff30d158);
            case Status::verifiedCommunity: return juce::Colour (0xff0a84ff);
            case Status::experimental:      return juce::Colour (0xffff9f0a);
            case Status::unsupported:       return juce::Colour (0xffff453a);
            default:                        return juce::Colour (0xff8e8e93);
        }
    }

    // ------------------------------------------------------------------ Geraeteprofile
    struct Fact { juce::String text, source, sourceTitle, verified; Status status = Status::unknown; };
    struct Step { juce::String title, text, source, sourceTitle; Status status = Status::unknown; };
    struct Doc { juce::String title, url, verified, device; Status status = Status::unknown; };
    struct Profile
    {
        juce::String id, manufacturer, name, officialName, modelId, generation, variant, firmwareFolder;
        Fact storage;
        std::vector<Fact> fileFormats, identify, limitations;
        Status updateStatus = Status::unknown, recoveryStatus = Status::unknown;
        juce::String updateSummary, recoverySummary;
        std::vector<Step> updateSteps;
        std::vector<Doc> docs;
        std::map<juce::String, juce::String> functions;     // Funktion -> VERIFIED_AND_TESTED / VERIFIED_FORMAT_ONLY / EXPERIMENTAL / UNKNOWN / UNSUPPORTED
        // In der normalen Oberflaeche nur, was wirklich geht (UNKNOWN und UNSUPPORTED werden ausgeblendet)
        bool offers (const juce::String& fn) const
        {
            auto it = functions.find (fn);
            return it != functions.end() && (it->second == "VERIFIED_AND_TESTED" || it->second == "VERIFIED_FORMAT_ONLY");
        }
        juce::String functionStatus (const juce::String& fn) const { auto it = functions.find (fn); return it == functions.end() ? juce::String ("UNKNOWN") : it->second; }
    };

    inline Fact factFrom (const juce::var& v)
    {
        Fact f; f.text = v["text"].toString(); f.source = v["source"].toString(); f.sourceTitle = v["sourceTitle"].toString();
        f.verified = v["verified"].toString(); f.status = statusFrom (v["status"].toString());
        return f;
    }
    inline std::vector<Fact> factsFrom (const juce::var& a)
    {
        std::vector<Fact> r;
        if (auto* arr = a.getArray()) for (auto& x : *arr) r.push_back (factFrom (x));
        return r;
    }
    // Profil aus JSON lesen; leere id = ungueltig
    inline Profile parseProfile (const juce::String& json)
    {
        Profile p;
        auto v = juce::JSON::parse (json);
        if (! v.isObject()) return p;
        p.id = v["id"].toString(); p.manufacturer = v["manufacturer"].toString(); p.name = v["name"].toString();
        p.officialName = v["officialName"].toString(); p.modelId = v["modelId"].toString(); p.generation = v["generation"].toString();
        p.variant = v["variant"].toString(); p.firmwareFolder = v["firmwareFolder"].toString();
        p.storage = factFrom (v["storage"]);
        p.fileFormats = factsFrom (v["fileFormats"]); p.identify = factsFrom (v["identify"]); p.limitations = factsFrom (v["limitations"]);
        auto up = v["update"];
        p.updateStatus = statusFrom (up["status"].toString()); p.updateSummary = up["summary"].toString();
        if (auto* arr = up["steps"].getArray())
            for (auto& s : *arr)
                p.updateSteps.push_back ({ s["title"].toString(), s["text"].toString(), s["source"].toString(), s["sourceTitle"].toString(), statusFrom (s["status"].toString()) });
        auto rc = v["recovery"];
        p.recoveryStatus = statusFrom (rc["status"].toString()); p.recoverySummary = rc["summary"].toString();
        if (auto* fo = v["functions"].getDynamicObject())
            for (auto& prop : fo->getProperties()) p.functions[prop.name.toString()] = prop.value.toString();
        if (auto* arr = v["docs"].getArray())
            for (auto& d : *arr)
                p.docs.push_back ({ d["title"].toString(), d["url"].toString(), d["verified"].toString(), p.id, statusFrom (d["status"].toString()) });
        // Ordnername darf nur sichere Zeichen enthalten
        if (p.firmwareFolder.containsAnyOf ("/\\:.") || p.firmwareFolder.isEmpty()) p.id = {};
        return p;
    }

    inline juce::String resourceText (const char* name)
    {
        int size = 0;
        if (auto* data = BinaryData::getNamedResource (name, size)) return juce::String::fromUTF8 (data, size);
        return {};
    }

    // DeviceProfileService: die sechs Profile (Reihenfolge fest). Weitere Geraete = weitere JSON-Datei.
    inline const std::vector<Profile>& profiles()
    {
        static const std::vector<Profile> all = []
        {
            std::vector<Profile> r;
            for (auto* n : { "korg_esx1_sm_json", "korg_esx1_sd_json", "korg_emx1_sm_json", "korg_emx1_sd_json", "korg_electribe2_json", "korg_electribe2_sampler_json" })
            {
                auto p = parseProfile (resourceText (n));
                if (p.id.isNotEmpty()) r.push_back (std::move (p));
            }
            return r;
        }();
        return all;
    }
    inline const Profile* profile (const juce::String& id)
    {
        for (auto& p : profiles()) if (p.id == id) return &p;
        return nullptr;
    }

    // ------------------------------------------------------------------ Firmware-Datenbank
    struct FirmwareInfo { juce::String device, version, date, fileName, source, sha256, format, notes; double sizeKB = 0; Status status = Status::unknown; juce::String url, license; };
    inline std::vector<FirmwareInfo> parseFirmwareDb (const juce::String& json)
    {
        std::vector<FirmwareInfo> r;
        auto v = juce::JSON::parse (json);
        if (auto* arr = v["firmware"].getArray())
            for (auto& f : *arr)
                r.push_back ({ f["device"].toString(), f["version"].toString(), f["date"].toString(), f["fileName"].toString(), f["source"].toString(),
                               f["sha256"].toString().toLowerCase(), f["format"].toString(), f["notes"].toString(), (double) f["sizeKB"], statusFrom (f["status"].toString()),
                               f["url"].toString().startsWith ("https://cdn.korg.com/") ? f["url"].toString() : juce::String(), f["license"].toString() });
        return r;
    }
    inline const std::vector<FirmwareInfo>& firmwareDb()
    {
        static const auto db = parseFirmwareDb (resourceText ("korg_firmware_json"));
        return db;
    }
    inline std::vector<FirmwareInfo> firmwareFor (const juce::String& device)
    {
        std::vector<FirmwareInfo> r;
        for (auto& f : firmwareDb()) if (f.device == device) r.push_back (f);
        return r;
    }
    // Versionen numerisch vergleichen ("1.19" < "2.02")
    inline int compareVersions (const juce::String& a, const juce::String& b)
    {
        auto pa = juce::StringArray::fromTokens (a, ".", ""), pb = juce::StringArray::fromTokens (b, ".", "");
        for (int i = 0; i < juce::jmax (pa.size(), pb.size()); ++i)
        {
            int x = pa[i].getIntValue(), y = pb[i].getIntValue();
            if (x != y) return x < y ? -1 : 1;
        }
        return 0;
    }

    // ------------------------------------------------------------------ Ordner
    // CUSTOM_LAB/ liegt im Anwendungsdaten-Ordner (Mac: Application Support), Tests koennen ihn umbiegen.
    inline juce::File& rootOverride() { static juce::File f; return f; }
    inline juce::File root()
    {
        if (rootOverride() != juce::File()) return rootOverride();
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
#if JUCE_MAC
            .getChildFile ("Application Support")
#endif
            .getChildFile ("OstlerTekkers FL Tool").getChildFile ("CUSTOM_LAB");
    }
    inline juce::File dir (const char* name) { auto d = root().getChildFile (name); d.createDirectory(); return d; }

    // ------------------------------------------------------------------ Protokoll (Safety)
    inline void log (const juce::String& what)
    {
        auto f = dir ("Logs").getChildFile ("lab.log");
        if (f.getSize() > 1024 * 1024) f.moveFileTo (f.getSiblingFile ("lab.old.log"));
        f.appendText (juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H:%M:%S  ") + what + "\n", false, false, "\n");
    }

    // Atomar schreiben: erst Temp-Datei, dann ersetzen
    inline bool writeAtomic (const juce::File& f, const juce::String& text)
    {
        f.getParentDirectory().createDirectory();
        juce::TemporaryFile tmp (f);
        if (! tmp.getFile().replaceWithText (text, false, false, "\n")) return false;
        return tmp.overwriteTargetFileWithTemporary();
    }

    // Dateinamen sicher machen (keine Pfade, keine Sonderzeichen)
    inline juce::String safeName (const juce::String& s)
    {
        auto r = s.retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 _-.()").trim();
        while (r.startsWith (".")) r = r.substring (1);
        r = r.substring (0, 80).trim();
        return r.isEmpty() ? juce::String ("Unbenannt") : r;
    }
    // Pfad in einem Archiv: nur relative Pfade ohne ".." (Schutz vor Path Traversal)
    inline bool isSafeArchivePath (const juce::String& p)
    {
        if (p.isEmpty() || p.startsWithChar ('/') || p.startsWithChar ('\\') || p.containsChar (':')) return false;
        for (auto& part : juce::StringArray::fromTokens (p.replaceCharacter ('\\', '/'), "/", ""))
            if (part == "..") return false;
        return true;
    }

    inline juce::String sha256Of (const juce::File& f)
    {
        juce::FileInputStream in (f);
        if (! in.openedOk()) return {};
        return juce::SHA256 (in).toHexString().toLowerCase();
    }

    // ------------------------------------------------------------------ Datei-Erkennung / Analyse
    struct ZipEntry { juce::String name; juce::int64 size = 0; bool safe = true; };
    struct Analysis
    {
        juce::String fileName, sha256, kind, identification, integrity, knownFormat, modification;
        juce::int64 size = 0;
        double entropy = 0;
        Status idStatus = Status::unknown;
        std::vector<ZipEntry> zip;
        juce::StringArray strings;          // lesbare Textstellen (Versionen, Namen)
        const FirmwareInfo* match = nullptr;
        juce::String report() const;
    };

    inline juce::String kindOf (const juce::MemoryBlock& head)
    {
        auto* d = static_cast<const unsigned char*> (head.getData());
        auto n = head.getSize();
        auto starts = [&] (std::initializer_list<int> sig) { size_t i = 0; for (int b : sig) { if (i >= n || d[i] != (unsigned char) b) return false; ++i; } return true; };
        if (starts ({ 'P', 'K', 3, 4 }) || starts ({ 'P', 'K', 5, 6 })) return "ZIP-Archiv";
        if (starts ({ '%', 'P', 'D', 'F' })) return "PDF-Dokument";
        if (starts ({ 'R', 'I', 'F', 'F' })) return "RIFF (z. B. WAV)";
        if (starts ({ 'F', 'O', 'R', 'M' })) return "IFF/AIFF";
        if (starts ({ 0x89, 'P', 'N', 'G' })) return "PNG-Bild";
        if (starts ({ 'G', 'I', 'F', '8' })) return "GIF-Bild";
        if (starts ({ 'B', 'M' })) return "BMP-Bild (vermutlich)";
        return u8 ("Unbekannte Binärdatei");
    }

    inline double entropyOf (const juce::MemoryBlock& m)
    {
        if (m.getSize() == 0) return 0;
        size_t c[256] = {};
        auto* d = static_cast<const unsigned char*> (m.getData());
        for (size_t i = 0; i < m.getSize(); ++i) ++c[d[i]];
        double e = 0, n = (double) m.getSize();
        for (auto x : c) if (x) { double p = x / n; e -= p * std::log2 (p); }
        return e;
    }

    inline juce::StringArray printableStrings (const juce::MemoryBlock& m, int minLen = 6, int maxCount = 60)
    {
        juce::StringArray r;
        auto* d = static_cast<const unsigned char*> (m.getData());
        juce::String cur;
        for (size_t i = 0; i <= m.getSize(); ++i)
        {
            unsigned char ch = i < m.getSize() ? d[i] : 0;
            if (ch >= 32 && ch < 127) { cur += (juce::juce_wchar) ch; continue; }
            if (cur.length() >= minLen) { r.addIfNotAlreadyThere (cur.substring (0, 80)); if (r.size() >= maxCount) break; }
            cur.clear();
        }
        return r;
    }

    // FirmwareAnalysisService
    inline Analysis analyse (const juce::File& f, const juce::String& device)
    {
        Analysis a;
        a.fileName = f.getFileName(); a.size = f.getSize();
        // Datei aus dem Archiv: Originalname (vor dem Pruefsummen-Praefix) zaehlt fuer die Erkennung
        juce::String matchName = a.fileName, origin;
        {
            auto meta = juce::JSON::parse (f.withFileExtension (f.getFileExtension() + ".meta.json").loadFileAsString());
            if (meta["original"].toString().isNotEmpty()) matchName = meta["original"].toString();
            origin = meta["source"].toString();
        }
        juce::MemoryBlock all;
        const juce::int64 maxRead = 64 * 1024 * 1024;
        if (a.size > maxRead || ! f.loadFileAsData (all))
        {
            a.kind = u8 ("nicht lesbar oder größer als 64 MB");
            a.integrity = u8 ("nicht geprüft");
            return a;
        }
        a.sha256 = juce::SHA256 (all).toHexString().toLowerCase();
        a.kind = kindOf (all);
        a.entropy = entropyOf (all);
        a.strings = printableStrings (all);
        if (a.kind == "ZIP-Archiv")
        {
            juce::MemoryInputStream mis (all, false);
            juce::ZipFile zip (mis);
            for (int i = 0; i < zip.getNumEntries() && i < 500; ++i)
                if (auto* e = zip.getEntry (i)) a.zip.push_back ({ e->filename, e->uncompressedSize, isSafeArchivePath (e->filename) });
        }
        // Abgleich mit der Datenbank: Pruefsumme (wenn bekannt) - sonst Dateiname + Groesse
        for (auto& fw : firmwareDb())
        {
            if (fw.sha256.isNotEmpty() && fw.sha256 == a.sha256) { a.match = &fw; a.idStatus = fw.status; a.identification = u8 ("Prüfsumme stimmt mit ") + fw.fileName + " (" + fw.version + ")"; break; }
            const double kb = a.size / 1024.0;
            if (fw.fileName.equalsIgnoreCase (matchName) && std::abs (kb - fw.sizeKB) <= juce::jmax (1.0, fw.sizeKB * 0.01))
            {
                a.match = &fw;
                a.idStatus = Status::unknown;
                a.identification = u8 ("Name und Größe passen zu ") + fw.fileName + " (Version " + fw.version + u8 (") – Prüfsumme ist nicht hinterlegt, daher nicht bestätigt");
            }
        }
        if (a.match == nullptr && origin.isNotEmpty())
            for (auto& fw : firmwareDb()) if (fw.url == origin) { a.match = &fw; a.identification = u8 ("Von der offiziellen KORG-Adresse geladen: ") + fw.fileName + " (Version " + fw.version + ")"; }
        if (a.match != nullptr && origin.isNotEmpty() && origin == a.match->url) a.identification << u8 (" – direkt von KORG geladen");
        if (a.match == nullptr) a.identification = u8 ("Keine Übereinstimmung mit bekannten Dateien");
        else if (device.isNotEmpty() && a.match->device != device)
            a.identification += u8 ("  ⚠ gehört zu einem ANDEREN Gerät (") + (profile (a.match->device) ? profile (a.match->device)->name : a.match->device) + ")";
        bool zipOk = a.kind != "ZIP-Archiv" || ! a.zip.empty();
        bool unsafe = std::any_of (a.zip.begin(), a.zip.end(), [] (auto& z) { return ! z.safe; });
        a.integrity = ! zipOk ? u8 ("ZIP beschädigt oder leer")
                    : unsafe ? u8 ("ZIP enthält unsichere Pfade (../) – nicht entpacken")
                    : a.match && a.match->sha256.isNotEmpty() ? u8 ("Prüfsumme bestätigt")
                    : u8 ("Datei lesbar; Echtheit nicht bestätigt (keine offizielle Prüfsumme)");
        a.knownFormat = a.kind == "ZIP-Archiv" ? u8 ("ZIP-Container (Inhalt siehe Liste). Das Format der Firmware darin ist nicht dokumentiert.")
                                               : u8 ("Unbekannt – keine dokumentierte Struktur");
        a.modification = u8 ("Nicht freigegeben – für keine Electribe ist ein Firmware-Format hier belegt");
        return a;
    }

    inline juce::String Analysis::report() const
    {
        juce::String r;
        r << "KORG CUSTOM LAB - Analysebericht\n"
          << "Datei: " << fileName << "\n"
          << u8 ("Größe: ") << juce::String (size) << " Bytes\n"
          << "SHA-256: " << (sha256.isEmpty() ? juce::String ("-") : sha256) << "\n"
          << "Art: " << kind << "\n"
          << "Entropie: " << juce::String (entropy, 3) << " Bit/Byte" << (entropy > 7.5 ? u8 (" (sehr hoch – komprimiert oder verschlüsselt)") : juce::String()) << "\n"
          << "Erkennung: " << identification << "\n"
          << u8 ("Integrität: ") << integrity << "\n"
          << "Bekanntes Format: " << knownFormat << "\n"
          << u8 ("Änderungen: ") << modification << "\n";
        if (! zip.empty())
        {
            r << "\nZIP-Inhalt:\n";
            for (auto& z : zip) r << "  " << z.name << "  (" << juce::String (z.size) << " Bytes)" << (z.safe ? "" : u8 ("  ⚠ unsicherer Pfad")) << "\n";
        }
        return r;
    }

    // ------------------------------------------------------------------ Vergleich (FirmwareComparisonService)
    struct Compare
    {
        juce::int64 sizeA = 0, sizeB = 0, compared = 0, differing = 0;
        std::vector<juce::int64> firstDiffs;            // erste Abweichungen (Offset)
        std::vector<float> map;                         // Anteil abweichender Bytes je Abschnitt (0..1)
        bool readable = false;                          // false: zu gross oder nicht lesbar, also nicht verglichen
        bool identical() const { return readable && sizeA == sizeB && differing == 0; }
    };
    inline Compare compareFiles (const juce::File& a, const juce::File& b, int sections = 200)
    {
        Compare c;
        juce::MemoryBlock ma, mb;
        c.sizeA = a.getSize(); c.sizeB = b.getSize();
        if (c.sizeA > 64 * 1024 * 1024 || c.sizeB > 64 * 1024 * 1024 || ! a.loadFileAsData (ma) || ! b.loadFileAsData (mb)) return c;
        auto* x = static_cast<const unsigned char*> (ma.getData());
        auto* y = static_cast<const unsigned char*> (mb.getData());
        c.readable = true;
        const juce::int64 n = juce::jmax (c.sizeA, c.sizeB);
        c.compared = n;
        c.map.assign ((size_t) sections, 0.0f);
        std::vector<juce::int64> cnt ((size_t) sections, 0), tot ((size_t) sections, 0);
        for (juce::int64 i = 0; i < n; ++i)
        {
            bool diff = i >= c.sizeA || i >= c.sizeB || x[i] != y[i];
            auto s = (size_t) juce::jmin ((juce::int64) sections - 1, i * sections / juce::jmax ((juce::int64) 1, n));
            ++tot[s];
            if (diff) { ++c.differing; ++cnt[s]; if (c.firstDiffs.size() < 20) c.firstDiffs.push_back (i); }
        }
        for (size_t s = 0; s < (size_t) sections; ++s) c.map[s] = tot[s] ? (float) cnt[s] / (float) tot[s] : 0.0f;
        return c;
    }

    // Hex-Ansicht einer Zeile (16 Bytes)
    inline juce::String hexLine (const juce::MemoryBlock& m, juce::int64 offset)
    {
        juce::String hex, txt;
        auto* d = static_cast<const unsigned char*> (m.getData());
        for (int i = 0; i < 16; ++i)
        {
            auto p = offset + i;
            if (p < (juce::int64) m.getSize()) { hex << juce::String::toHexString ((int) d[p]).paddedLeft ('0', 2) << ' '; txt << (juce::juce_wchar) (d[p] >= 32 && d[p] < 127 ? d[p] : '.'); }
            else hex << "   ";
            if (i == 7) hex << ' ';
        }
        return juce::String::toHexString ((juce::int64) offset).paddedLeft ('0', 8).toUpperCase() + "  " + hex.toUpperCase() + " " + txt;
    }

    // ------------------------------------------------------------------ Firmware-Archiv (FirmwareImportService)
    struct ArchiveItem { juce::File file; juce::String device, original, sha256, version; juce::Time imported; };

    inline juce::File firmwareDir (const Profile& p) { auto d = dir ("Firmware").getChildFile (p.firmwareFolder); d.createDirectory(); return d; }

    // Importiert eine Datei in Firmware/<GERAET>/. Originale werden nie ueberschrieben (Name enthaelt Pruefsummen-Anfang)
    // und schreibgeschuetzt abgelegt. Gibt eine Fehlermeldung zurueck oder leer.
    inline juce::String importFirmware (const juce::File& src, const Profile& p, ArchiveItem* out = nullptr, const FirmwareInfo* known = nullptr)
    {
        if (! src.existsAsFile()) return "Datei nicht gefunden";
        if (src.getSize() == 0) return "Datei ist leer";
        if (src.getSize() > 64 * 1024 * 1024) return u8 ("Datei größer als 64 MB – keine Electribe-Firmware bekannt, die so groß ist");
        auto sha = sha256Of (src);
        if (sha.isEmpty()) return "Datei nicht lesbar";
        auto d = firmwareDir (p);
        auto target = d.getChildFile (sha.substring (0, 12) + "_" + safeName (src.getFileName()));
        if (target.existsAsFile())
        {
            if (sha256Of (target) == sha) return "schon im Archiv";
            return "Namenskonflikt im Archiv";
        }
        if (! src.copyFileTo (target)) return "Kopieren fehlgeschlagen";
        if (sha256Of (target) != sha) { target.deleteFile(); return u8 ("Kopie fehlerhaft (Prüfsumme weicht ab)"); }
        target.setReadOnly (true);
        auto a = analyse (src, p.id);           // Originalname zaehlt fuer die Erkennung
        auto meta = std::make_unique<juce::DynamicObject>();
        meta->setProperty ("device", p.id); meta->setProperty ("original", src.getFileName()); meta->setProperty ("sha256", sha);
        meta->setProperty ("imported", juce::Time::getCurrentTime().toISO8601 (true));
        auto version = known != nullptr ? known->version : a.match ? a.match->version : juce::String();
        meta->setProperty ("version", version);
        if (known != nullptr) meta->setProperty ("source", known->url);
        meta->setProperty ("identification", a.identification);
        writeAtomic (target.withFileExtension (target.getFileExtension() + ".meta.json"), juce::JSON::toString (juce::var (meta.release())));
        log ("Firmware importiert: " + src.getFileName() + " -> " + p.id + " sha256 " + sha);
        if (out) *out = { target, p.id, src.getFileName(), sha, version, juce::Time::getCurrentTime() };
        return {};
    }

    inline std::vector<ArchiveItem> archive (const Profile& p)
    {
        std::vector<ArchiveItem> r;
        for (auto& f : firmwareDir (p).findChildFiles (juce::File::findFiles, false))
        {
            if (f.getFileName().endsWith (".meta.json")) continue;
            auto m = juce::JSON::parse (f.withFileExtension (f.getFileExtension() + ".meta.json").loadFileAsString());
            r.push_back ({ f, p.id, m["original"].toString().isNotEmpty() ? m["original"].toString() : f.getFileName(), m["sha256"].toString(), m["version"].toString(),
                           juce::Time::fromISO8601 (m["imported"].toString()) });
        }
        std::sort (r.begin(), r.end(), [] (auto& a, auto& b) { return a.imported > b.imported; });
        return r;
    }
    // Archiv pruefen: stimmt jede Datei noch mit ihrer gespeicherten Pruefsumme?
    inline int verifyArchive (const Profile& p, juce::StringArray* problems = nullptr)
    {
        int bad = 0;
        for (auto& it : archive (p))
            if (it.sha256.isNotEmpty() && sha256Of (it.file) != it.sha256) { ++bad; if (problems) problems->add (it.original); }
        return bad;
    }
    // Aus dem Archiv entfernen (nur auf Wunsch, landet im Papierkorb)
    inline bool removeFromArchive (const ArchiveItem& it)
    {
        it.file.setReadOnly (false);
        auto meta = it.file.withFileExtension (it.file.getFileExtension() + ".meta.json");
        bool ok = it.file.moveToTrash() || it.file.deleteFile();
        meta.moveToTrash() || meta.deleteFile();
        log ("Aus Archiv entfernt: " + it.original);
        return ok;
    }

    // ------------------------------------------------------------------ Projekte (ProjectService)
    struct Project
    {
        juce::String name, device, firmwareVersion, firmwareSha, firmwareFile, notes;
        juce::StringArray checklist;            // abgehakte Schritte des Installations-Assistenten
        juce::Time created, modified;
        juce::File folder;
        bool valid() const { return folder != juce::File(); }
    };
    inline juce::File projectsDir() { return dir ("Projects"); }
    inline const char* const* projectSubfolders() { static const char* s[] = { "graphics", "animations", "themes", "previews", "exports", nullptr }; return s; }

    inline bool saveProject (Project& p)
    {
        if (! p.valid()) return false;
        p.modified = juce::Time::getCurrentTime();
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty ("format", "KORG CUSTOM LAB Project"); o->setProperty ("version", 1);
        o->setProperty ("name", p.name); o->setProperty ("device", p.device); o->setProperty ("notes", p.notes);
        o->setProperty ("created", p.created.toISO8601 (true)); o->setProperty ("modified", p.modified.toISO8601 (true));
        juce::Array<juce::var> cl; for (auto& s : p.checklist) cl.add (s);
        o->setProperty ("checklist", cl);
        bool ok = writeAtomic (p.folder.getChildFile ("project.json"), juce::JSON::toString (juce::var (o.release())));
        if (auto* pr = profile (p.device))
        {
            auto d = std::make_unique<juce::DynamicObject>();
            d->setProperty ("id", pr->id); d->setProperty ("name", pr->name); d->setProperty ("variant", pr->variant);
            ok = writeAtomic (p.folder.getChildFile ("device.json"), juce::JSON::toString (juce::var (d.release()))) && ok;
        }
        auto f = std::make_unique<juce::DynamicObject>();
        f->setProperty ("version", p.firmwareVersion);
        f->setProperty ("sha256", p.firmwareSha);
        f->setProperty ("archiveFile", p.firmwareFile);
        f->setProperty ("note", u8 ("Nur Verweis auf eine Version - Firmware-Dateien liegen getrennt im Archiv, nie im Projekt."));
        ok = writeAtomic (p.folder.getChildFile ("firmware_reference.json"), juce::JSON::toString (juce::var (f.release()))) && ok;
        return ok;
    }
    inline Project loadProject (const juce::File& folder)
    {
        Project p;
        auto v = juce::JSON::parse (folder.getChildFile ("project.json").loadFileAsString());
        if (! v.isObject() || v["format"].toString() != "KORG CUSTOM LAB Project") return p;
        p.folder = folder; p.name = v["name"].toString(); p.device = v["device"].toString(); p.notes = v["notes"].toString();
        p.created = juce::Time::fromISO8601 (v["created"].toString()); p.modified = juce::Time::fromISO8601 (v["modified"].toString());
        if (auto* a = v["checklist"].getArray()) for (auto& s : *a) p.checklist.add (s.toString());
        auto fr = juce::JSON::parse (folder.getChildFile ("firmware_reference.json").loadFileAsString());
        p.firmwareVersion = fr["version"].toString(); p.firmwareSha = fr["sha256"].toString(); p.firmwareFile = fr["archiveFile"].toString();
        if (profile (p.device) == nullptr) p.device = "esx1_sm";
        return p;
    }
    inline juce::File uniqueProjectFolder (const juce::String& name)
    {
        auto base = safeName (name);
        auto f = projectsDir().getChildFile (base);
        for (int i = 2; f.exists(); ++i) f = projectsDir().getChildFile (base + " " + juce::String (i));
        return f;
    }
    inline Project createProject (const juce::String& name, const juce::String& device)
    {
        Project p;
        p.folder = uniqueProjectFolder (name);
        if (! p.folder.createDirectory()) return {};
        for (auto* s = projectSubfolders(); *s; ++s) p.folder.getChildFile (*s).createDirectory();
        p.name = p.folder.getFileName(); p.device = profile (device) ? device : juce::String ("esx1_sm");
        p.created = juce::Time::getCurrentTime();
        saveProject (p);
        log ("Projekt angelegt: " + p.name);
        return p;
    }
    inline std::vector<Project> listProjects()
    {
        std::vector<Project> r;
        for (auto& d : projectsDir().findChildFiles (juce::File::findDirectories, false))
            if (auto p = loadProject (d); p.valid()) r.push_back (p);
        std::sort (r.begin(), r.end(), [] (auto& a, auto& b) { return a.modified > b.modified; });
        return r;
    }
    inline Project duplicateProject (const Project& p)
    {
        Project c;
        auto f = uniqueProjectFolder (p.name + " Kopie");
        if (! p.folder.copyDirectoryTo (f)) return c;
        c = loadProject (f);
        c.name = f.getFileName(); c.created = juce::Time::getCurrentTime();
        saveProject (c);
        log ("Projekt dupliziert: " + p.name + " -> " + c.name);
        return c;
    }
    inline bool renameProject (Project& p, const juce::String& newName)
    {
        auto f = uniqueProjectFolder (newName);
        if (! p.folder.moveFileTo (f)) return false;
        log ("Projekt umbenannt: " + p.name + " -> " + f.getFileName());
        p.folder = f; p.name = f.getFileName();
        return saveProject (p);
    }
    inline bool deleteProject (const Project& p)
    {
        log ("Projekt in den Papierkorb: " + p.name);
        return p.folder.moveToTrash() || p.folder.deleteRecursively();
    }
    // Export als .korglab (ZIP)
    inline bool exportProject (const Project& p, const juce::File& target)
    {
        juce::ZipFile::Builder b;
        for (auto& f : p.folder.findChildFiles (juce::File::findFiles, true))
            b.addFile (f, 9, p.name + "/" + f.getRelativePathFrom (p.folder).replaceCharacter ('\\', '/'));
        target.deleteFile();
        juce::FileOutputStream out (target);
        if (! out.openedOk()) return false;
        bool ok = b.writeToStream (out, nullptr);
        log ("Projekt exportiert: " + p.name + " -> " + target.getFullPathName());
        return ok;
    }
    // Import aus .korglab: jeder Pfad wird geprueft (kein ../, keine absoluten Pfade), max. 200 MB
    inline juce::String importProject (const juce::File& zipFile, Project* out = nullptr)
    {
        juce::ZipFile zip (zipFile);
        if (zip.getNumEntries() == 0) return "Keine Projektdatei (ZIP leer oder defekt)";
        if (zip.getNumEntries() > 5000) return u8 ("Archiv zu groß");
        juce::int64 total = 0;
        juce::String top;
        for (int i = 0; i < zip.getNumEntries(); ++i)
        {
            auto* e = zip.getEntry (i);
            if (! isSafeArchivePath (e->filename)) return u8 ("Unsicherer Pfad im Archiv – abgebrochen: ") + e->filename;
            total += e->uncompressedSize;
            auto first = e->filename.upToFirstOccurrenceOf ("/", false, false);
            if (top.isEmpty()) top = first; else if (first != top) return u8 ("Archiv enthält mehr als ein Projekt");
        }
        if (total > 200LL * 1024 * 1024) return u8 ("Archiv zu groß");
        auto tmp = juce::File::createTempFile ("korglab");
        tmp.createDirectory();
        for (int i = 0; i < zip.getNumEntries(); ++i)
        {
            auto* e = zip.getEntry (i);
            auto dest = tmp.getChildFile (e->filename);
            if (! dest.isAChildOf (tmp)) { tmp.deleteRecursively(); return "Unsicherer Pfad"; }
            if (e->filename.endsWith ("/")) { dest.createDirectory(); continue; }
            dest.getParentDirectory().createDirectory();
            std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (i));
            juce::FileOutputStream fo (dest);
            if (in == nullptr || ! fo.openedOk()) { tmp.deleteRecursively(); return "Entpacken fehlgeschlagen"; }
            fo.writeFromInputStream (*in, e->uncompressedSize);          // nie mehr als angegeben (oben auf 200 MB begrenzt)
        }
        auto src = tmp.getChildFile (top);
        auto p = loadProject (src);
        if (! p.valid()) { tmp.deleteRecursively(); return u8 ("Kein gültiges KORG-CUSTOM-LAB-Projekt"); }
        auto dest = uniqueProjectFolder (p.name);
        bool ok = src.moveFileTo (dest) || (src.copyDirectoryTo (dest));
        tmp.deleteRecursively();
        if (! ok) return "Speichern fehlgeschlagen";
        p = loadProject (dest); p.name = dest.getFileName(); saveProject (p);
        log ("Projekt importiert: " + p.name);
        if (out) *out = p;
        return {};
    }

    // ------------------------------------------------------------------ Sicherungen (BackupService)
    struct Backup { juce::File zip; juce::String label; juce::Time time; int files = 0; };
    // Ordner (z. B. Inhalt deiner Speicherkarte) als ZIP mit Pruefsummen-Liste sichern
    inline juce::String backupFolder (const juce::File& folder, const juce::String& label, Backup* out = nullptr, juce::int64 maxBytes = 4LL * 1024 * 1024 * 1024)
    {
        if (! folder.isDirectory()) return "Ordner nicht gefunden";
        auto files = folder.findChildFiles (juce::File::findFiles, true);
        juce::int64 total = 0; for (auto& f : files) total += f.getSize();
        if (files.isEmpty()) return "Ordner ist leer";
        if (total > maxBytes) return u8 ("Zu groß für eine Sicherung (über 4 GB)");
        auto name = juce::Time::getCurrentTime().formatted ("%Y-%m-%d_%H-%M-%S_") + safeName (label);
        auto zipF = dir ("Backups").getChildFile (name + ".zip");
        juce::ZipFile::Builder b;
        juce::String sums;
        for (auto& f : files)
        {
            auto rel = f.getRelativePathFrom (folder).replaceCharacter ('\\', '/');
            b.addFile (f, 6, rel);
            sums << sha256Of (f) << "  " << rel << "\n";
        }
        auto sumFile = juce::File::createTempFile ("sha");
        sumFile.replaceWithText (sums);
        b.addFile (sumFile, 6, "_SHA256SUMS.txt");
        juce::FileOutputStream out2 (zipF);
        if (! out2.openedOk()) { sumFile.deleteFile(); return "Sicherung nicht schreibbar"; }
        bool ok = b.writeToStream (out2, nullptr);
        out2.flush();
        sumFile.deleteFile();
        if (! ok) return "Sicherung fehlgeschlagen";
        log ("Sicherung: " + folder.getFullPathName() + " -> " + zipF.getFileName() + " (" + juce::String (files.size()) + " Dateien)");
        if (out) *out = { zipF, label, juce::Time::getCurrentTime(), files.size() };
        return {};
    }
    inline std::vector<Backup> listBackups()
    {
        std::vector<Backup> r;
        for (auto& f : dir ("Backups").findChildFiles (juce::File::findFiles, false, "*.zip"))
        {
            juce::ZipFile z (f);
            r.push_back ({ f, f.getFileNameWithoutExtension().substring (20).replaceCharacter ('_', ' '), f.getLastModificationTime(), juce::jmax (0, z.getNumEntries() - 1) });
        }
        std::sort (r.begin(), r.end(), [] (auto& a, auto& b) { return a.time > b.time; });
        return r;
    }
    // Sicherung pruefen: jede Datei gegen die mitgesicherte SHA-256-Liste
    inline juce::String verifyBackup (const juce::File& zipF, int* okCount = nullptr)
    {
        juce::ZipFile z (zipF);
        auto idx = z.getIndexOfFileName ("_SHA256SUMS.txt");
        if (idx < 0) return u8 ("Keine Prüfsummen-Liste in der Sicherung");
        std::unique_ptr<juce::InputStream> s (z.createStreamForEntry (idx));
        auto lines = juce::StringArray::fromLines (s ? s->readEntireStreamAsString() : juce::String());
        int good = 0, bad = 0;
        for (auto& l : lines)
        {
            if (l.trim().isEmpty()) continue;
            auto sum = l.upToFirstOccurrenceOf ("  ", false, false), rel = l.fromFirstOccurrenceOf ("  ", false, false);
            auto i = z.getIndexOfFileName (rel);
            if (i < 0) { ++bad; continue; }
            std::unique_ptr<juce::InputStream> in (z.createStreamForEntry (i));
            juce::MemoryBlock m; if (in) in->readIntoMemoryBlock (m);
            if (juce::SHA256 (m).toHexString().toLowerCase() == sum) ++good; else ++bad;
        }
        if (okCount) *okCount = good;
        return bad == 0 ? juce::String() : juce::String (bad) + u8 (" Datei(en) fehlen oder sind beschädigt");
    }

    // ------------------------------------------------------------------ Archiv: Datei zu einer Version suchen
    inline std::optional<ArchiveItem> archived (const Profile& p, const FirmwareInfo& fw)
    {
        for (auto& it : archive (p))
            if (it.version == fw.version && it.original.equalsIgnoreCase (fw.fileName)) return it;
        return std::nullopt;
    }

    // ------------------------------------------------------------------ ZIP-Inhalt ansehen (ohne Entpacken)
    struct ZipView { juce::String name; juce::int64 size = 0; bool safe = true; bool text = false; };
    inline std::vector<ZipView> zipEntries (const juce::File& f)
    {
        std::vector<ZipView> r;
        juce::ZipFile z (f);
        for (int i = 0; i < z.getNumEntries() && i < 500; ++i)
            if (auto* e = z.getEntry (i))
            {
                auto n = e->filename.toLowerCase();
                r.push_back ({ e->filename, e->uncompressedSize, isSafeArchivePath (e->filename),
                               n.endsWith (".txt") || n.endsWith (".md") || n.endsWith (".htm") || n.endsWith (".html") || n.endsWith (".xml") || n.endsWith (".ini") });
            }
        return r;
    }
    // Inhalt eines Eintrags als Text (Textdateien) oder Hex (sonst), hoechstens maxBytes
    inline juce::String zipEntryPreview (const juce::File& f, int index, int maxBytes = 16384)
    {
        juce::ZipFile z (f);
        auto* e = z.getEntry (index);
        if (e == nullptr) return {};
        std::unique_ptr<juce::InputStream> in (z.createStreamForEntry (index));
        if (in == nullptr) return u8 ("Eintrag nicht lesbar");
        juce::MemoryBlock m; in->readIntoMemoryBlock (m, maxBytes);
        auto n = e->filename.toLowerCase();
        bool text = n.endsWith (".txt") || n.endsWith (".md") || n.endsWith (".htm") || n.endsWith (".html") || n.endsWith (".xml") || n.endsWith (".ini");
        if (text) return juce::String::createStringFromData (m.getData(), (int) m.getSize());
        juce::String s;
        s << "Art: " << kindOf (m) << "  -  " << juce::String (e->uncompressedSize) << " Bytes (Anzeige: erste " << juce::String ((int) m.getSize()) << ")\n\n";
        for (juce::int64 o = 0; o < (juce::int64) m.getSize() && o < 4096; o += 16) s << hexLine (m, o) << "\n";
        return s;
    }
    // Arbeitskopie eines Eintrags anlegen (z. B. PDF-Anleitung zum Oeffnen). Original bleibt unveraendert.
    inline juce::File extractWorkCopy (const juce::File& f, int index, const juce::String& sha)
    {
        juce::ZipFile z (f);
        auto* e = z.getEntry (index);
        if (e == nullptr || ! isSafeArchivePath (e->filename) || e->uncompressedSize > 64 * 1024 * 1024) return {};
        auto base = dir ("Work").getChildFile (safeName (sha.substring (0, 12)));
        auto dest = base.getChildFile (e->filename);
        if (! dest.isAChildOf (base)) return {};
        dest.getParentDirectory().createDirectory();
        std::unique_ptr<juce::InputStream> in (z.createStreamForEntry (index));
        if (in == nullptr) return {};
        dest.deleteFile();
        { juce::FileOutputStream o (dest); if (! o.openedOk()) return {}; o.writeFromInputStream (*in, -1); }
        log ("Arbeitskopie: " + e->filename);
        return dest;
    }

    // ------------------------------------------------------------------ Direkt-Download (offizielle KORG-Adresse)
    class Download : private juce::Thread
    {
    public:
        enum class State { idle, running, done, failed, cancelled };
        Download (const FirmwareInfo& f, const Profile& p, juce::String urlOverride = {})
            : juce::Thread ("KORG Download"), fw (f), prof (p), url (urlOverride.isNotEmpty() ? urlOverride : f.url) {}
        ~Download() override { stopThread (8000); }
        void begin() { state = State::running; progress = 0; startThread(); }
        void cancel() { signalThreadShouldExit(); }
        bool waitDone (int ms) { return waitForThreadToExit (ms); }
        State getState() const { return state.load(); }
        double& progressRef() { return progressValue; }
        juce::String message() const { const juce::ScopedLock sl (lock); return msg; }
        ArchiveItem result() const { const juce::ScopedLock sl (lock); return item; }
        const FirmwareInfo& firmware() const { return fw; }
        juce::int64 bytesLoaded() const { return loaded.load(); }
        bool reported = false;                  // UI hat das Ergebnis schon gemeldet
    private:
        void fail (const juce::String& m, State s = State::failed) { { const juce::ScopedLock sl (lock); msg = m; } log ("Download " + fw.fileName + ": " + m); state = s; }
        void run() override
        {
            if (url.isEmpty()) { fail (u8 ("Keine offizielle Download-Adresse bekannt")); return; }
            auto tmpDir = dir ("Firmware").getChildFile (".downloads").getChildFile (juce::Uuid().toDashedString());
            tmpDir.createDirectory();
            auto tmp = tmpDir.getChildFile (safeName (fw.fileName));
            auto cleanup = [&] { tmpDir.deleteRecursively(); };
            int status = 0;
            juce::StringPairArray headers;
            auto opts = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                            .withConnectionTimeoutMs (20000).withNumRedirectsToFollow (5)
                            .withStatusCode (&status).withResponseHeaders (&headers);
            std::unique_ptr<juce::InputStream> in (juce::URL (url).createInputStream (opts));
            if (threadShouldExit()) { cleanup(); fail ("Abgebrochen", State::cancelled); return; }
            if (in == nullptr) { cleanup(); fail (u8 ("Keine Verbindung zum KORG-Server (Internet prüfen)")); return; }
            if (status != 0 && (status < 200 || status >= 300)) { cleanup(); fail ("Server antwortet mit HTTP " + juce::String (status)); return; }
            const juce::int64 total = in->getTotalLength(), limit = 64 * 1024 * 1024;
            if (total > limit) { cleanup(); fail (u8 ("Datei größer als 64 MB – abgebrochen")); return; }
            {
                juce::FileOutputStream out (tmp);
                if (! out.openedOk()) { cleanup(); fail (u8 ("Speichern nicht möglich")); return; }
                juce::HeapBlock<char> buf (65536);
                juce::int64 got = 0;
                for (;;)
                {
                    if (threadShouldExit()) { out.flush(); break; }
                    auto n = in->read (buf.getData(), 65536);
                    if (n <= 0) break;
                    out.write (buf.getData(), (size_t) n);
                    got += n; loaded = got;
                    if (got > limit) break;
                    progressValue = total > 0 ? (double) got / (double) total : -1.0;
                }
                out.flush();
                if (threadShouldExit()) { cleanup(); fail ("Abgebrochen", State::cancelled); return; }
                if (got > limit) { cleanup(); fail (u8 ("Datei größer als 64 MB – abgebrochen")); return; }
                if (got == 0) { cleanup(); fail (u8 ("Leere Antwort vom Server")); return; }
                if (total > 0 && got != total) { cleanup(); fail ("Verbindung abgebrochen (" + juce::String (got) + " von " + juce::String (total) + " Bytes)"); return; }
            }
            // Pruefen: ZIP? Groesse wie auf der KORG-Seite?
            juce::MemoryBlock head; { juce::FileInputStream fi (tmp); fi.readIntoMemoryBlock (head, 8); }
            if (kindOf (head) != "ZIP-Archiv") { cleanup(); fail (u8 ("Keine ZIP-Datei erhalten – KORG hat vermutlich eine Webseite statt der Datei geliefert")); return; }
            if (zipEntries (tmp).empty()) { cleanup(); fail (u8 ("ZIP-Datei ist beschädigt oder leer")); return; }
            const double kb = tmp.getSize() / 1024.0;
            if (fw.sizeKB > 0 && std::abs (kb - fw.sizeKB) > juce::jmax (2.0, fw.sizeKB * 0.02))
            { cleanup(); fail (u8 ("Größe passt nicht zur KORG-Angabe (") + juce::String (kb, 1) + " statt " + juce::String (fw.sizeKB, 1) + " KB)"); return; }
            ArchiveItem it;
            auto err = importFirmware (tmp, prof, &it, &fw);     // Version ist bekannt: offizielle Adresse dieser Version
            if (err == "schon im Archiv") { cleanup(); { const juce::ScopedLock sl (lock); msg = u8 ("Schon im Archiv – identische Datei"); if (auto a = archived (prof, fw)) item = *a; } state = State::done; return; }
            cleanup();
            if (err.isNotEmpty()) { fail (err); return; }
            { const juce::ScopedLock sl (lock); item = it; msg = u8 ("Download abgeschlossen – SHA-256 ") + it.sha256.substring (0, 16) + u8 ("…"); }
            log ("Download fertig: " + fw.fileName + " von " + url);
            progressValue = 1.0;
            state = State::done;
        }
        FirmwareInfo fw;
        Profile prof;
        juce::String url;
        std::atomic<State> state { State::idle };
        double progressValue = 0;
        double& progress = progressValue;
        std::atomic<juce::int64> loaded { 0 };
        juce::CriticalSection lock;
        juce::String msg;
        ArchiveItem item;
    };

    // ------------------------------------------------------------------ Pixelschrift 5 x 8
    // freie Schrift aus Adafruit GFX (glcdfont.c, BSD-Lizenz), Zeichen 0x20..0x7D, je 8 Zeilen zu 5 Bit (Bit 4 = links)
    namespace PixelFont
    {
        inline const juce::uint8* glyph (juce::juce_wchar c)
        {
            static const juce::uint8 font[][8] = {
            {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
            {0x04,0x04,0x04,0x04,0x04,0x00,0x04,0x00},
            {0x0a,0x0a,0x0a,0x00,0x00,0x00,0x00,0x00},
            {0x0a,0x0a,0x1f,0x0a,0x1f,0x0a,0x0a,0x00},
            {0x04,0x0f,0x14,0x0e,0x05,0x1e,0x04,0x00},
            {0x18,0x19,0x02,0x04,0x08,0x13,0x03,0x00},
            {0x08,0x14,0x14,0x08,0x15,0x12,0x0d,0x00},
            {0x06,0x06,0x04,0x08,0x00,0x00,0x00,0x00},
            {0x02,0x04,0x08,0x08,0x08,0x04,0x02,0x00},
            {0x08,0x04,0x02,0x02,0x02,0x04,0x08,0x00},
            {0x04,0x15,0x0e,0x1f,0x0e,0x15,0x04,0x00},
            {0x00,0x04,0x04,0x1f,0x04,0x04,0x00,0x00},
            {0x00,0x00,0x00,0x00,0x06,0x06,0x04,0x08},
            {0x00,0x00,0x00,0x1f,0x00,0x00,0x00,0x00},
            {0x00,0x00,0x00,0x00,0x00,0x06,0x06,0x00},
            {0x00,0x01,0x02,0x04,0x08,0x10,0x00,0x00},
            {0x0e,0x11,0x13,0x15,0x19,0x11,0x0e,0x00},
            {0x04,0x0c,0x04,0x04,0x04,0x04,0x0e,0x00},
            {0x0e,0x11,0x01,0x0e,0x10,0x10,0x1f,0x00},
            {0x1f,0x01,0x02,0x06,0x01,0x11,0x0e,0x00},
            {0x02,0x06,0x0a,0x12,0x1f,0x02,0x02,0x00},
            {0x1f,0x10,0x1e,0x01,0x01,0x11,0x0e,0x00},
            {0x07,0x08,0x10,0x1e,0x11,0x11,0x0e,0x00},
            {0x1f,0x01,0x01,0x02,0x04,0x08,0x10,0x00},
            {0x0e,0x11,0x11,0x0e,0x11,0x11,0x0e,0x00},
            {0x0e,0x11,0x11,0x0f,0x01,0x02,0x1c,0x00},
            {0x00,0x00,0x04,0x00,0x04,0x00,0x00,0x00},
            {0x00,0x00,0x04,0x00,0x04,0x04,0x08,0x00},
            {0x01,0x02,0x04,0x08,0x04,0x02,0x01,0x00},
            {0x00,0x00,0x1f,0x00,0x1f,0x00,0x00,0x00},
            {0x08,0x04,0x02,0x01,0x02,0x04,0x08,0x00},
            {0x0e,0x11,0x01,0x06,0x04,0x00,0x04,0x00},
            {0x0e,0x11,0x15,0x17,0x16,0x10,0x0f,0x00},
            {0x04,0x0a,0x11,0x11,0x1f,0x11,0x11,0x00},
            {0x1e,0x11,0x11,0x1e,0x11,0x11,0x1e,0x00},
            {0x0e,0x11,0x10,0x10,0x10,0x11,0x0e,0x00},
            {0x1e,0x11,0x11,0x11,0x11,0x11,0x1e,0x00},
            {0x1f,0x10,0x10,0x1e,0x10,0x10,0x1f,0x00},
            {0x1f,0x10,0x10,0x1e,0x10,0x10,0x10,0x00},
            {0x0f,0x11,0x10,0x10,0x13,0x11,0x0f,0x00},
            {0x11,0x11,0x11,0x1f,0x11,0x11,0x11,0x00},
            {0x0e,0x04,0x04,0x04,0x04,0x04,0x0e,0x00},
            {0x07,0x02,0x02,0x02,0x02,0x12,0x0c,0x00},
            {0x11,0x12,0x14,0x18,0x14,0x12,0x11,0x00},
            {0x10,0x10,0x10,0x10,0x10,0x10,0x1f,0x00},
            {0x11,0x1b,0x15,0x15,0x15,0x11,0x11,0x00},
            {0x11,0x11,0x19,0x15,0x13,0x11,0x11,0x00},
            {0x0e,0x11,0x11,0x11,0x11,0x11,0x0e,0x00},
            {0x1e,0x11,0x11,0x1e,0x10,0x10,0x10,0x00},
            {0x0e,0x11,0x11,0x11,0x15,0x12,0x0d,0x00},
            {0x1e,0x11,0x11,0x1e,0x14,0x12,0x11,0x00},
            {0x0e,0x11,0x10,0x0e,0x01,0x11,0x0e,0x00},
            {0x1f,0x15,0x04,0x04,0x04,0x04,0x04,0x00},
            {0x11,0x11,0x11,0x11,0x11,0x11,0x0e,0x00},
            {0x11,0x11,0x11,0x11,0x11,0x0a,0x04,0x00},
            {0x11,0x11,0x11,0x15,0x15,0x15,0x0a,0x00},
            {0x11,0x11,0x0a,0x04,0x0a,0x11,0x11,0x00},
            {0x11,0x11,0x0a,0x04,0x04,0x04,0x04,0x00},
            {0x1f,0x01,0x02,0x0e,0x08,0x10,0x1f,0x00},
            {0x0f,0x08,0x08,0x08,0x08,0x08,0x0f,0x00},
            {0x00,0x10,0x08,0x04,0x02,0x01,0x00,0x00},
            {0x0f,0x01,0x01,0x01,0x01,0x01,0x0f,0x00},
            {0x04,0x0a,0x11,0x00,0x00,0x00,0x00,0x00},
            {0x00,0x00,0x00,0x00,0x00,0x00,0x1f,0x00},
            {0x0c,0x0c,0x04,0x02,0x00,0x00,0x00,0x00},
            {0x00,0x00,0x0c,0x02,0x0e,0x12,0x0f,0x00},
            {0x10,0x10,0x16,0x19,0x11,0x19,0x16,0x00},
            {0x00,0x00,0x0e,0x11,0x10,0x11,0x0e,0x00},
            {0x01,0x01,0x0d,0x13,0x11,0x13,0x0d,0x00},
            {0x00,0x00,0x0e,0x11,0x1f,0x10,0x0e,0x00},
            {0x02,0x05,0x04,0x0e,0x04,0x04,0x04,0x00},
            {0x00,0x00,0x0e,0x13,0x13,0x0d,0x01,0x0e},
            {0x10,0x10,0x16,0x19,0x11,0x11,0x11,0x00},
            {0x04,0x00,0x0c,0x04,0x04,0x04,0x0e,0x00},
            {0x02,0x00,0x02,0x02,0x02,0x12,0x0c,0x00},
            {0x10,0x10,0x12,0x14,0x18,0x14,0x12,0x00},
            {0x0c,0x04,0x04,0x04,0x04,0x04,0x0e,0x00},
            {0x00,0x00,0x1a,0x15,0x15,0x15,0x15,0x00},
            {0x00,0x00,0x16,0x19,0x11,0x11,0x11,0x00},
            {0x00,0x00,0x0e,0x11,0x11,0x11,0x0e,0x00},
            {0x00,0x00,0x16,0x19,0x19,0x16,0x10,0x10},
            {0x00,0x00,0x0d,0x13,0x13,0x0d,0x01,0x01},
            {0x00,0x00,0x16,0x19,0x10,0x10,0x10,0x00},
            {0x00,0x00,0x0f,0x10,0x0e,0x01,0x1e,0x00},
            {0x04,0x04,0x1f,0x04,0x04,0x05,0x02,0x00},
            {0x00,0x00,0x11,0x11,0x11,0x13,0x0d,0x00},
            {0x00,0x00,0x11,0x11,0x11,0x0a,0x04,0x00},
            {0x00,0x00,0x11,0x11,0x15,0x15,0x0a,0x00},
            {0x00,0x00,0x11,0x0a,0x04,0x0a,0x11,0x00},
            {0x00,0x00,0x11,0x11,0x0f,0x01,0x11,0x0e},
            {0x00,0x00,0x1f,0x02,0x04,0x08,0x1f,0x00},
            {0x02,0x04,0x04,0x08,0x04,0x04,0x02,0x00},
            {0x04,0x04,0x04,0x00,0x04,0x04,0x04,0x00},
            {0x08,0x04,0x04,0x02,0x04,0x04,0x08,0x00}
            };
            if (c < 0x20 || c > 0x7d) c = ' ';
            return font[c - 0x20];
        }
        // Text in ein Bild zeichnen (Pixel = ink), Abstand 1 Pixel zwischen Zeichen; gibt die Breite zurueck
        inline int width (const juce::String& t) { return t.isEmpty() ? 0 : t.length() * 6 - 1; }
        inline void draw (juce::Image& img, const juce::String& t, int x, int y, juce::Colour ink)
        {
            for (int i = 0; i < t.length(); ++i)
            {
                auto* g = glyph (t[i]);
                for (int yy = 0; yy < 7; ++yy)
                    for (int xx = 0; xx < 5; ++xx)
                        if ((g[yy] >> (4 - xx)) & 1)
                        {
                            int px = x + i * 6 + xx, py = y + yy;
                            if (px >= 0 && py >= 0 && px < img.getWidth() && py < img.getHeight()) img.setPixelAt (px, py, ink);
                        }
            }
        }
    }

    // ------------------------------------------------------------------ Boot-Name (ESX-1)
    // Beim Einschalten laeuft auf der ESX-1 der Text "ELECTRIBE SX" als Lauflicht durch. Die Firmware (.BSS) speichert ihn
    // als 17 fertige Bilder zu je 6 Zeichen (jedes 8 Bytes, mit Nullen aufgefuellt). Hier werden nur diese Textbytes ersetzt,
    // kein Programmcode. Danach wird die Pruefsumme so gesetzt, wie es das Update im Geraet verlangt:
    // Summe aller 32-Bit-Woerter (Big Endian) der ganzen Datei = 0; ausgeglichen wird im letzten Wort (Fuellbereich).
    // Aufbau gemessen an KORG 1.02 (SmartMedia) und 01.03.01 (SD), Quelle: Newtribe-SX (tools/sh3/bsspack.py, firmware/sm/README.md).
    namespace BootName
    {
        constexpr int fileSize = 0x200000, frames = 17, frameBytes = 8, width = 6, maxLen = 12;

        struct Known { const char* sha256; const char* label; const char* device; const char* fileName; };
        inline const Known* known (const juce::String& sha)
        {
            static const Known k[] = {
                { "68fab1b99c27bfdcf10edca3c3d6511032ab9025bd209ab4b34d1e56424b5326", "KORG ESX-1 Firmware 1.02 (SmartMedia), Original", "esx1_sm", "ESX0102N.BSS" },
                { "729d6cdfdfb28c8f958ddd0f1a4f3c55bc24df4d0f9a5d1e1cced4562ec97a88", "KORG ESX-1 Firmware 01.03.01 (SD), Original", "esx1_sd", "ESX0103N.BSS" } };
            for (auto& x : k) if (sha == x.sha256) return &x;
            return nullptr;
        }

        inline juce::uint32 be32 (const juce::uint8* p) { return ((juce::uint32) p[0] << 24) | ((juce::uint32) p[1] << 16) | ((juce::uint32) p[2] << 8) | p[3]; }
        inline juce::uint32 wordSum (const juce::MemoryBlock& m)
        {
            auto* p = static_cast<const juce::uint8*> (m.getData());
            juce::uint32 s = 0;
            for (size_t i = 0; i + 4 <= m.getSize(); i += 4) s += be32 (p + i);
            return s;
        }
        inline void fixChecksum (juce::MemoryBlock& m)
        {
            auto* p = static_cast<juce::uint8*> (m.getData());
            auto last = m.getSize() - 4;
            for (int i = 0; i < 4; ++i) p[last + (size_t) i] = 0;
            juce::uint32 v = (juce::uint32) (0u - wordSum (m));
            p[last] = (juce::uint8) (v >> 24); p[last + 1] = (juce::uint8) (v >> 16); p[last + 2] = (juce::uint8) (v >> 8); p[last + 3] = (juce::uint8) v;
        }

        // Die 17 Bilder aus einem 14-Zeichen-Kreis (Name auf 12 aufgefuellt + 2 Leerzeichen), mit 5 Leerzeichen Vorlauf
        inline juce::StringArray framesFor (const juce::String& text12)
        {
            auto c = text12.paddedRight (' ', maxLen).substring (0, maxLen) + "  ";
            auto l = juce::String ("     ") + c + c.substring (0, 3);
            juce::StringArray r;
            for (int k = 0; k < frames; ++k) r.add (l.substring (k, k + width));
            return r;
        }

        // Nur Zeichen, die das Display der ESX-1 sicher wie am Computer zeigt (HD44780, ohne \ und ~)
        inline bool allowedChar (juce::juce_wchar c)
        {
            return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || juce::String (" -_.!?#&+*/:=()'").containsChar (c);
        }
        // leer = in Ordnung, sonst Grund
        inline juce::String checkName (const juce::String& name)
        {
            if (name.trim().isEmpty()) return u8 ("Bitte einen Namen eingeben");
            if (name.length() > maxLen) return u8 ("Höchstens 12 Zeichen – das Display ist klein");
            for (auto c : name) if (! allowedChar (c)) return u8 ("Das Zeichen „") + juce::String::charToString (c) + u8 ("“ kann das Display nicht zeigen. Erlaubt: A–Z, a–z, 0–9, Leerzeichen und - _ . ! ? # & + * / : = ( ) '");
            return {};
        }

        // Was die ESX-1 beim Einschalten zeigt:
        //  - Zeile 1: vier eigene Zeichen (je 5 x 8 Punkte), in der Original-Firmware die fetten Buchstaben K O R G.
        //    Die Firmware laedt sie einmal beim Start in den Zeichenspeicher des Displays (Plaetze 2..5, Codes 0x0A..0x0D).
        //  - Zeile 2: 17 Bilder zu je 6 Zeichen, alle 300 ms eins weiter: leer, Bild 0..16, danach endlos 5..16, 3, 4.
        //    Die Bilder duerfen auch die vier eigenen Zeichen (Codes 0x0A..0x0D) enthalten - so sind Animationen moeglich.
        // Gefunden ueber die festen Nachbar-Bytes ("Fx1 Fx2 Fx3" davor, "Wait.." danach), gleich bei SmartMedia und SD.
        struct Screen
        {
            std::array<juce::uint8, 32> glyphs {};                         // 4 Zeichen x 8 Zeilen, je 5 Bit (Bit 4 = links)
            std::array<std::array<juce::uint8, 6>, frames> frame {};       // Zeile 2
            static Screen marquee (const juce::String& text12, const std::array<juce::uint8, 32>& g)
            {
                Screen s; s.glyphs = g;
                auto fr = framesFor (text12);
                for (int k = 0; k < frames; ++k) for (int i = 0; i < width; ++i) s.frame[(size_t) k][(size_t) i] = (juce::uint8) fr[k][i];
                return s;
            }
            // Animation aus einer Schleife von 14 Bildern (+ 3 Bilder Vorlauf): so spielt die Firmware ab
            static Screen animation (const std::array<juce::uint8, 32>& g, const std::vector<std::array<juce::uint8, 6>>& lead3, const std::vector<std::array<juce::uint8, 6>>& loop14)
            {
                Screen s; s.glyphs = g;
                for (int k = 0; k < 3; ++k) s.frame[(size_t) k] = lead3[(size_t) k];
                for (int k = 0; k < 12; ++k) s.frame[(size_t) (5 + k)] = loop14[(size_t) k];
                s.frame[3] = loop14[12]; s.frame[4] = loop14[13];
                return s;
            }
            juce::String frameText (int k) const   // Bild als Text (eigene Zeichen als \x0A..\x0D)
            {
                juce::String t; for (auto c : frame[(size_t) k]) t += juce::String::charToString ((juce::juce_wchar) c); return t;
            }
            bool operator== (const Screen& o) const { return glyphs == o.glyphs && frame == o.frame; }
        };
        inline const std::array<juce::uint8, 32>& korgGlyphs()
        {
            static const std::array<juce::uint8, 32> g { 0x1b,0x1b,0x1f,0x1c,0x1f,0x1b,0x1b,0x00, 0x0e,0x1f,0x1b,0x1b,0x1b,0x1f,0x0e,0x00,
                                                         0x1e,0x1b,0x1b,0x1f,0x1e,0x1b,0x1b,0x00, 0x0f,0x1b,0x18,0x1f,0x1b,0x1f,0x0f,0x00 };
            return g;
        }
        inline bool frameByteOk (juce::uint8 c) { return (c >= 0x0a && c <= 0x0d) || (c >= 0x20 && c <= 0x7d && c != '\\'); }

        struct Info
        {
            juce::String error;            // leer = Datei passt
            juce::String current;          // aktueller Lauftext, z. B. "ELECTRIBE SX" (leer bei Animation)
            juce::String label;            // z. B. Original 1.02 oder geaenderte Firmware
            juce::String device;           // esx1_sm / esx1_sd (leer wenn unbekannt)
            juce::String fileName;         // Name, den das Geraet erwartet
            juce::String sha256;
            size_t offset = 0;             // Beginn des ersten Bildes
            size_t glyphOffset = 0;        // Beginn der vier eigenen Zeichen
            Screen screen;                 // was die Datei jetzt zeigt
            bool original = false;
            bool ok() const { return error.isEmpty(); }
        };

        constexpr size_t glyphDistance = 0x5ec;                 // Abstand Zeichen -> Lauftext (SM 1.02 und SD 01.03.01 gleich)
        inline bool matchBytes (const juce::uint8* p, const char* hex) { juce::MemoryBlock m; m.loadFromHexString (hex); return std::memcmp (p, m.getData(), m.getSize()) == 0; }

        inline Info inspect (const juce::MemoryBlock& m, const juce::String& nameHint = {})
        {
            Info info;
            auto* p = static_cast<const juce::uint8*> (m.getData());
            if (m.getSize() != (size_t) fileSize) { info.error = u8 ("Das ist keine ESX-1-Systemdatei (.BSS, genau 2 MB)."); return info; }
            if (std::memcmp (p, "KORG", 4) != 0 || std::memcmp (p + 8, "BSS ", 4) != 0) { info.error = u8 ("Das ist keine ESX-1-Systemdatei (Kennung KORG/BSS fehlt)."); return info; }
            if (nameHint.startsWithIgnoreCase ("EMX")) { info.error = u8 ("Für die EMX-1 ist der Boot-Name noch nicht geprüft."); return info; }
            if (wordSum (m) != 0) { info.error = u8 ("Die Prüfsumme der Datei stimmt nicht – die Datei ist beschädigt. Bitte die Original-Datei von KORG verwenden."); return info; }
            {
                juce::SHA256 h (m.getData(), m.getSize());
                info.sha256 = h.toHexString().toLowerCase();
            }
            const char* before = "467831004678320046783300";                  // "Fx1\0Fx2\0Fx3\0"
            const char* after = "576169742e2e0000576169742020000000";          // "Wait..\0\0Wait  \0\0"
            const char* glyphAfter = "00000a1b0a00000004040404041c1c00";       // Pfeil-Zeichen hinter den vier Zeichen
            const size_t span = (size_t) (frames * frameBytes);
            int found = 0;
            for (size_t off = 0x20 + 12; off + span + 16 <= m.getSize(); off += 4)
            {
                if (p[off - 12] != 'F' || ! matchBytes (p + off - 12, before) || ! matchBytes (p + off + span, "576169742e2e0000576169742020")) continue;
                bool good = off >= glyphDistance + 0x20 && matchBytes (p + off - glyphDistance + 32, glyphAfter);
                for (int k = 0; k < frames && good; ++k)
                {
                    auto* f = p + off + (size_t) (k * frameBytes);
                    for (int i = 0; i < width; ++i) if (! frameByteOk (f[i])) good = false;
                    if (f[6] != 0 || f[7] != 0) good = false;
                }
                if (! good) continue;
                ++found;
                info.offset = off;
                info.glyphOffset = off - glyphDistance;
            }
            juce::ignoreUnused (after);
            if (found != 1)
            {
                info.error = found == 0 ? u8 ("Den Startbildschirm finde ich in dieser Datei nicht. Unterstützt: ESX-1 Firmware 1.02 (SmartMedia) und 01.03.01 (SD).")
                                        : u8 ("Der Startbildschirm kommt mehrfach vor – die Datei wird zur Sicherheit nicht verändert.");
                return info;
            }
            for (int i = 0; i < 32; ++i) info.screen.glyphs[(size_t) i] = p[info.glyphOffset + (size_t) i];
            for (int k = 0; k < frames; ++k) for (int i = 0; i < width; ++i) info.screen.frame[(size_t) k][(size_t) i] = p[info.offset + (size_t) (k * frameBytes + i)];
            // Lauftext? (sonst Animation)
            {
                juce::StringArray fr; bool printable = true;
                for (int k = 0; k < frames; ++k) { auto t = info.screen.frameText (k); fr.add (t); for (auto c : t) if (c < 0x20) printable = false; }
                if (printable)
                {
                    auto c = fr[5] + fr[11] + fr[13].substring (4);
                    if (c.length() == 14 && c.endsWith ("  ") && framesFor (c.substring (0, maxLen)) == fr) info.current = c.substring (0, maxLen).trimEnd();
                }
            }
            if (auto* k = known (info.sha256)) { info.original = true; info.label = u8 (k->label); info.device = k->device; info.fileName = k->fileName; }
            else
            {
                info.label = u8 ("Geänderte ESX-1-Firmware (z. B. schon mit eigenem Startbildschirm)");
                auto ver = juce::String (reinterpret_cast<const char*> (p + 12), 4);
                info.fileName = "ESX" + ver + "N.BSS";
                info.device = (be32 (p + 4) == 0xF1) ? "esx1_sd" : "esx1_sm";
            }
            return info;
        }

        // Neue Datei mit eigenem Startbildschirm (Zeichen oben + Bilder unten). Leer zurueck + Grund, wenn etwas nicht passt.
        inline juce::MemoryBlock applyScreen (const juce::MemoryBlock& original, const Screen& screen, juce::String& error, const juce::String& nameHint = {})
        {
            error.clear();
            for (auto& f : screen.frame) for (auto c : f) if (! frameByteOk (c)) { error = u8 ("Ungültiges Zeichen in der Animation"); return {}; }
            auto info = inspect (original, nameHint);
            if (! info.ok()) { error = info.error; return {}; }
            juce::MemoryBlock out (original);
            auto* p = static_cast<juce::uint8*> (out.getData());
            for (int i = 0; i < 32; ++i) p[info.glyphOffset + (size_t) i] = (juce::uint8) (screen.glyphs[(size_t) i] & 0x1f);
            for (int k = 0; k < frames; ++k)
            {
                auto* f = p + info.offset + (size_t) (k * frameBytes);
                for (int i = 0; i < width; ++i) f[i] = screen.frame[(size_t) k][(size_t) i];
                f[6] = f[7] = 0;
            }
            fixChecksum (out);
            // Gegenprobe: liest sich wieder, zeigt genau das Gewuenschte, und sonst hat sich nichts geaendert
            auto check = inspect (out, nameHint);
            const auto* a = static_cast<const juce::uint8*> (original.getData());
            size_t textEnd = info.offset + (size_t) (frames * frameBytes), lastWord = out.getSize() - 4;
            bool onlyAllowed = true;
            for (size_t i = 0; i < out.getSize() && onlyAllowed; ++i)
                if (a[i] != p[i] && ! (i >= info.offset && i < textEnd) && ! (i >= info.glyphOffset && i < info.glyphOffset + 32) && i < lastWord) onlyAllowed = false;
            Screen want = screen; for (auto& g : want.glyphs) g &= 0x1f;
            if (! check.ok() || ! (check.screen == want) || wordSum (out) != 0 || ! onlyAllowed)
            { error = u8 ("Gegenprobe fehlgeschlagen – es wurde nichts gespeichert."); return {}; }
            return out;
        }

        // Nur den Lauftext aendern (Zeichen oben bleiben, wie sie sind)
        inline juce::MemoryBlock apply (const juce::MemoryBlock& original, const juce::String& name, juce::String& error, const juce::String& nameHint = {})
        {
            error = checkName (name);
            if (error.isNotEmpty()) return {};
            auto info = inspect (original, nameHint);
            if (! info.ok()) { error = info.error; return {}; }
            return applyScreen (original, Screen::marquee (name.trim(), info.screen.glyphs), error, nameHint);
        }

        // ------------------------------------------------ Vorlagen (eigene Pixel-Motive)
        // Zeichen aus 8 Textzeilen ("#" = Punkt an), 5 breit; Figuren ueber zwei Zeichen sind 10 breit
        inline void putArt (std::array<juce::uint8, 32>& g, int slot, std::initializer_list<const char*> rows)
        {
            int y = 0;
            for (auto* r : rows) { juce::uint8 v = 0; for (int x = 0; x < 5; ++x) if (r[x] == '#') v |= (juce::uint8) (1 << (4 - x)); g[(size_t) (slot * 8 + y++)] = v; }
        }
        inline void putWide (std::array<juce::uint8, 32>& g, int slotLeft, std::initializer_list<const char*> rows)
        {
            int y = 0;
            for (auto* r : rows)
            {
                juce::uint8 l = 0, rr = 0;
                for (int x = 0; x < 5; ++x) { if (r[x] == '#') l |= (juce::uint8) (1 << (4 - x)); if (r[x + 5] == '#') rr |= (juce::uint8) (1 << (4 - x)); }
                g[(size_t) (slotLeft * 8 + y)] = l; g[(size_t) ((slotLeft + 1) * 8 + y)] = rr; ++y;
            }
        }
        // vier Zeichen aus Text (Pixelschrift, wahlweise fett)
        inline std::array<juce::uint8, 32> glyphsFromText (const juce::String& t, bool bold)
        {
            std::array<juce::uint8, 32> g {};
            for (int i = 0; i < 4; ++i)
            {
                auto* f = PixelFont::glyph (i < t.length() ? t[i] : (juce::juce_wchar) ' ');
                for (int y = 0; y < 7; ++y) { juce::uint8 v = f[y]; if (bold) v = (juce::uint8) ((v | (v >> 1)) & 0x1f); g[(size_t) (i * 8 + y)] = v; }
            }
            return g;
        }
        namespace Art
        {
            inline void skull (std::array<juce::uint8, 32>& g, int s) { putArt (g, s, { ".###.", "#####", "#.#.#", "#####", ".###.", ".#.#.", ".###.", "....." }); }
            inline void heart (std::array<juce::uint8, 32>& g, int s) { putArt (g, s, { ".....", ".#.#.", "#####", "#####", "#####", ".###.", "..#..", "....." }); }
            inline void heartSmall (std::array<juce::uint8, 32>& g, int s) { putArt (g, s, { ".....", ".....", ".#.#.", ".###.", ".###.", "..#..", ".....", "....." }); }
            inline void bolt (std::array<juce::uint8, 32>& g, int s)  { putArt (g, s, { "...##", "..##.", ".##..", "#####", "..##.", ".##..", "##...", "#...." }); }
            inline void note (std::array<juce::uint8, 32>& g, int s)  { putArt (g, s, { "..###", "..#.#", "..#..", "..#..", "###..", "###..", ".....", "....." }); }
            inline void six (std::array<juce::uint8, 32>& g, int s)   { putArt (g, s, { ".###.", "##...", "##...", "####.", "##.##", "##.##", ".###.", "....." }); }
            inline void bigB (std::array<juce::uint8, 32>& g, int s)  { putArt (g, s, { "####.", "##.##", "##.##", "####.", "##.##", "##.##", "####.", "....." }); }
            inline void bigW (std::array<juce::uint8, 32>& g, int s)  { putArt (g, s, { "#...#", "#...#", "#.#.#", "#.#.#", "#####", "##.##", "#...#", "....." }); }
            inline void bigK (std::array<juce::uint8, 32>& g, int s)  { putArt (g, s, { "##.##", "##.##", "####.", "###..", "####.", "##.##", "##.##", "....." }); }
            inline void monsterA (std::array<juce::uint8, 32>& g, int s) { putWide (g, s, { "..######..", ".########.", "##..##..##", "##########", ".########.", ".#.#..#.#.", "#.#....#.#", ".........." }); }
            inline void monsterB (std::array<juce::uint8, 32>& g, int s) { putWide (g, s, { "..######..", ".########.", "##..##..##", "##########", ".########.", "..#.##.#..", ".#......#.", ".........." }); }
            inline void bar (std::array<juce::uint8, 32>& g, int s, int level)
            {
                for (int y = 0; y < 8; ++y) g[(size_t) (s * 8 + y)] = (juce::uint8) (y >= 8 - level * 2 ? 0x0e : 0);
            }
            inline void rocket (std::array<juce::uint8, 32>& g, int s) { putArt (g, s, { ".....", "###..", "####.", "##.##", "#####", "####.", "###..", "....." }); }
            inline void flameA (std::array<juce::uint8, 32>& g, int s) { putArt (g, s, { ".....", ".....", "...##", "#####", "..###", "...##", ".....", "....." }); }
            inline void flameB (std::array<juce::uint8, 32>& g, int s) { putArt (g, s, { ".....", "....#", ".####", "..###", ".####", "....#", ".....", "....." }); }
        }

        struct Preset { juce::String name; std::array<juce::uint8, 32> glyphs {}; bool animated = false; std::vector<std::array<juce::uint8, 6>> lead, loop; };
        using Row6 = std::array<juce::uint8, 6>;
        inline Row6 row6 (const juce::String& t) { Row6 r; for (int i = 0; i < 6; ++i) r[(size_t) i] = (juce::uint8) (i < t.length() ? t[i] : ' '); return r; }

        // Vorlagen fuer Zeile 1 (nur die vier Zeichen)
        inline std::vector<Preset> topPresets()
        {
            std::vector<Preset> r;
            { Preset p { u8 ("Original: KORG") }; p.glyphs = korgGlyphs(); r.push_back (p); }
            { Preset p { u8 ("BWK + Totenkopf") }; Art::bigB (p.glyphs, 0); Art::bigW (p.glyphs, 1); Art::bigK (p.glyphs, 2); Art::skull (p.glyphs, 3); r.push_back (p); }
            { Preset p { u8 ("Tekk-Symbole") }; Art::skull (p.glyphs, 0); Art::bolt (p.glyphs, 1); Art::heart (p.glyphs, 2); Art::note (p.glyphs, 3); r.push_back (p); }
            { Preset p { u8 ("666 + Blitz") }; Art::six (p.glyphs, 0); Art::six (p.glyphs, 1); Art::six (p.glyphs, 2); Art::bolt (p.glyphs, 3); r.push_back (p); }
            { Preset p { u8 ("Pixel-Monster") }; Art::monsterA (p.glyphs, 0); Art::monsterB (p.glyphs, 2); r.push_back (p); }
            { Preset p { u8 ("Equalizer") }; for (int i = 0; i < 4; ++i) Art::bar (p.glyphs, i, i + 1); r.push_back (p); }
            return r;
        }
        // Animationen fuer Zeile 2 (bringen ihre eigenen vier Zeichen mit)
        inline std::vector<Preset> animPresets()
        {
            std::vector<Preset> r;
            const juce::uint8 A = 0x0a, B = 0x0b, C = 0x0c, D = 0x0d;
            {   // Monster laeuft von links nach rechts, die Beine wechseln
                Preset p { u8 ("Pixel-Monster läuft"), {}, true };
                Art::monsterA (p.glyphs, 0); Art::monsterB (p.glyphs, 2);
                for (int k = 0; k < 14; ++k)
                {
                    int x = (k % 7) - 1; bool pose = (k % 2) == 0;
                    Row6 f = row6 ("");
                    if (x >= 0 && x < 6) f[(size_t) x] = pose ? A : C;
                    if (x + 1 >= 0 && x + 1 < 6) f[(size_t) (x + 1)] = pose ? B : D;
                    p.loop.push_back (f);
                }
                for (int k = 0; k < 3; ++k) p.lead.push_back (row6 (""));
                r.push_back (p);
            }
            {   // Equalizer: sechs Balken springen
                Preset p { u8 ("Equalizer"), {}, true };
                for (int i = 0; i < 4; ++i) Art::bar (p.glyphs, i, i + 1);
                static const int lv[14][6] = { {1,2,3,2,1,0},{2,3,4,3,2,1},{3,4,3,4,3,2},{4,3,2,3,4,3},{3,2,1,2,3,4},{2,1,0,1,2,3},{1,2,1,2,1,2},
                                               {2,4,2,4,2,4},{3,3,3,3,3,3},{4,2,4,2,4,2},{3,1,3,1,3,1},{2,2,4,4,2,2},{1,3,4,4,3,1},{0,2,3,3,2,0} };
                for (auto& l : lv) { Row6 f; for (int i = 0; i < 6; ++i) f[(size_t) i] = l[i] == 0 ? (juce::uint8) ' ' : (juce::uint8) (0x09 + l[i]); p.loop.push_back (f); }
                for (int k = 0; k < 3; ++k) p.lead.push_back (row6 (""));
                r.push_back (p);
            }
            {   // Rakete fliegt mit flackerndem Feuer durch die Sterne
                Preset p { u8 ("Rakete"), {}, true };
                Art::rocket (p.glyphs, 0); Art::flameA (p.glyphs, 1); Art::flameB (p.glyphs, 2); putArt (p.glyphs, 3, { ".....", "..#..", ".###.", "..#..", ".....", ".....", ".....", "....." });
                for (int k = 0; k < 14; ++k)
                {
                    int x = (k % 7) - 1;
                    Row6 f = row6 ("");
                    if (k % 3 == 0) f[5] = D;                                      // Sterne funkeln (drei unabhaengige Regeln)
                    if (k % 4 == 1) f[2] = '.';
                    if (k % 5 == 2) f[4] = '.';
                    if (x >= 0 && x < 6) f[(size_t) x] = (k % 2) ? C : B;              // Feuer
                    if (x + 1 >= 0 && x + 1 < 6) f[(size_t) (x + 1)] = A;               // Rakete
                    p.loop.push_back (f);
                }
                for (int k = 0; k < 3; ++k) p.lead.push_back (row6 (""));
                r.push_back (p);
            }
            {   // Herzschlag: Herzen pumpen um TEKK
                Preset p { u8 ("Herzschlag"), {}, true };
                Art::heart (p.glyphs, 0); Art::heartSmall (p.glyphs, 1); Art::skull (p.glyphs, 2); Art::bolt (p.glyphs, 3);
                for (int k = 0; k < 14; ++k)
                {
                    bool big = (k % 4) < 2;
                    Row6 f = row6 (" TEKK ");
                    f[0] = f[5] = big ? A : B;
                    p.loop.push_back (f);
                }
                p.lead = { row6 (""), row6 ("  TE  "), row6 (" TEKK ") };
                r.push_back (p);
            }
            return r;
        }

        // Datei lesen: .BSS direkt oder aus der KORG-ZIP (z. B. ESX_V102.zip) die ESX....N.BSS herausholen
        inline juce::MemoryBlock load (const juce::File& f, juce::String& error, juce::String* innerName = nullptr)
        {
            error.clear();
            if (f.getSize() > 64 * 1024 * 1024) { error = u8 ("Datei ist zu groß"); return {}; }
            juce::MemoryBlock m;
            if (! f.loadFileAsData (m)) { error = u8 ("Datei kann nicht gelesen werden"); return {}; }
            if (innerName) *innerName = f.getFileName();
            if (m.getSize() >= 4 && std::memcmp (m.getData(), "PK\x03\x04", 4) == 0)
            {
                juce::ZipFile zip (f);
                for (int i = 0; i < zip.getNumEntries(); ++i)
                {
                    auto* e = zip.getEntry (i);
                    auto n = e->filename.fromLastOccurrenceOf ("/", false, false);
                    if (n.startsWithIgnoreCase ("ESX") && n.endsWithIgnoreCase ("N.BSS") && e->uncompressedSize == fileSize)
                    {
                        std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (i));
                        juce::MemoryBlock inner;
                        if (in == nullptr || in->readIntoMemoryBlock (inner, fileSize) != (size_t) fileSize) { error = u8 ("Datei im ZIP kann nicht gelesen werden"); return {}; }
                        if (innerName) *innerName = n;
                        return inner;
                    }
                }
                error = u8 ("In diesem ZIP ist keine ESX-1-Systemdatei (ESX....N.BSS).");
                return {};
            }
            return m;
        }
    }

    // ------------------------------------------------------------------ Startbild electribe / electribe sampler
    // Die Update-Datei SYSTEM.VSB (2 MB + 256 Byte Kopf) enthaelt das Startbild als 128 x 64 Punkte, 1 Bit je Punkt:
    // 8 Streifen zu je 128 Bytes, im Byte Bit 7 = oberster Punkt, Bit 0 = Schrift (dunkel), Bit 1 = Hintergrund.
    // Gefunden und nachgeprueft an den KORG-Dateien 2.02 (Lage beim sampler wie im Community-Projekt Hacktribe).
    // Die Datei hat keine Pruefsumme; Hacktribe-Firmware wird auf demselben Weg eingespielt.
    namespace Splash
    {
        constexpr int fileSize = 0x200100, W = 128, H = 64, bytes = 1024;

        struct Model { const char* device; const char* label; const char* sha256; juce::uint8 id12, id2e; size_t offset; const char* before; const char* after; const char* folder; };
        inline const std::vector<Model>& models()
        {
            static const std::vector<Model> m = {
                { "electribe2", "electribe 2.02", "41fc5f1c33209ef381d1c9fef21a72380bcd8d3431c9c1350a964f5c619ab8b8", 0x00, 0x23, 0xdf6fe,
                  "a28afe82aaaafe82babafefe82ba82fe82aed2fe82fe82baa2fefefefefe7e3e", "fe82fafafe08183f7f7f3f18080000000000e0e0e0e00000000000c000000000", "electribe" },
                { "electribe2_sampler", "electribe sampler 2.02", "1d0f0689d5a12c8a8bde9f821f2a59adc5f6cd6012ddb201ebb192b72468a646", 0x53, 0x24, 0xf9954,
                  "fe82aed2fe82fe82baa2fefefefefe7e3efe8aa2fe82fafe82fe82bafe82aafe", "fe8aa2febe82befefe82fafafe08183f7f7f3f18080000000000e0e0e0e00000", "electribe sampler" } };
            return m;
        }

        struct Info
        {
            juce::String error, device, label, folder;   // folder: Ordner unter KORG/ auf der Karte
            size_t offset = 0;
            bool original = false;
            juce::Image image;                            // aktuelles Startbild
            bool ok() const { return error.isEmpty(); }
        };

        inline juce::Image decode (const juce::uint8* d)
        {
            juce::Image img (juce::Image::ARGB, W, H, true);
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x)
                    img.setPixelAt (x, y, ((d[(y >> 3) * W + x] >> (7 - (y & 7))) & 1) ? juce::Colours::white : juce::Colours::black);
            return img;
        }
        // dunkle Punkte (Helligkeit < 50 %) werden Schrift
        inline void encode (const juce::Image& img, juce::uint8* d)
        {
            for (int i = 0; i < bytes; ++i) d[i] = 0xff;
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x)
                    if (img.getPixelAt (x, y).getPerceivedBrightness() < 0.5f && img.getPixelAt (x, y).getAlpha() > 127)
                        d[(y >> 3) * W + x] &= (juce::uint8) ~(1 << (7 - (y & 7)));
        }

        inline bool matchHex (const juce::uint8* p, const char* hex)
        {
            juce::MemoryBlock m; m.loadFromHexString (hex);
            return std::memcmp (p, m.getData(), m.getSize()) == 0;
        }

        inline Info inspect (const juce::MemoryBlock& m)
        {
            Info info;
            auto* p = static_cast<const juce::uint8*> (m.getData());
            if (m.getSize() != (size_t) fileSize || std::memcmp (p, "KORG SYSTEM FILE", 16) != 0)
            { info.error = u8 ("Das ist keine electribe-Systemdatei (SYSTEM.VSB)."); return info; }
            if (! (p[0x29] == 1 && p[0x2a] == 2 && p[0x2b] == 2))
            { info.error = u8 ("Nur Version 2.02 wird unterstützt. Bitte die aktuelle Firmware von KORG verwenden."); return info; }
            juce::SHA256 h (m.getData(), m.getSize());
            auto sha = h.toHexString().toLowerCase();
            for (auto& mo : models())
            {
                if (mo.offset + bytes + 32 > m.getSize()) continue;
                if (! matchHex (p + mo.offset - 32, mo.before) || ! matchHex (p + mo.offset + bytes, mo.after)) continue;
                info.offset = mo.offset;
                info.original = sha == mo.sha256;
                // Geraet nach Kennung im Kopf (Hacktribe kann sampler-Firmware fuer die Synth-Hardware umstellen)
                const Model* dev = nullptr;
                for (auto& x : models()) if (p[0x12] == x.id12 && p[0x2e] == x.id2e) dev = &x;
                if (dev == nullptr) { info.error = u8 ("Unbekannte Gerätekennung in der Datei."); return info; }
                info.device = dev->device; info.folder = dev->folder;
                info.label = info.original ? u8 ("KORG ") + u8 (mo.label) + u8 (", Original") : u8 ("Geänderte Firmware (z. B. schon mit eigenem Startbild)");
                info.image = decode (p + mo.offset);
                return info;
            }
            info.error = u8 ("Das Startbild finde ich in dieser Datei nicht. Unterstützt: electribe 2.02 und electribe sampler 2.02.");
            return info;
        }

        // Startbild aus Name + kleiner Zeile darunter (Pixelschrift)
        inline juce::Image render (const juce::String& name, const juce::String& subtitle)
        {
            juce::Image img (juce::Image::ARGB, W, H, true);
            {
                juce::Graphics g (img);
                g.fillAll (juce::Colours::white);
                auto face = juce::Typeface::createSystemTypefaceFor (BinaryData::InterBold_ttf, (size_t) BinaryData::InterBold_ttfSize);
                juce::Font f (juce::FontOptions (face).withHeight (40.0f));
                const bool sub = subtitle.trim().isNotEmpty();
                const float maxH = sub ? 40.0f : 52.0f, maxW = 122.0f;
                // groesste Schrift, bei der der Name passt
                float size = maxH;
                for (; size > 8.0f; size -= 0.5f)
                {
                    f.setHeight (size);
                    if (juce::GlyphArrangement::getStringWidth (f, name.trim()) <= maxW) break;
                }
                g.setColour (juce::Colours::black);
                g.setFont (f);
                auto area = juce::Rectangle<int> (0, 0, W, sub ? 50 : H);
                g.drawText (name.trim(), area, juce::Justification::centred, false);
            }
            // Kantenglaettung entfernen: harte Punkte wie auf dem Display
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x)
                    img.setPixelAt (x, y, img.getPixelAt (x, y).getPerceivedBrightness() < 0.55f ? juce::Colours::black : juce::Colours::white);
            if (subtitle.trim().isNotEmpty())
            {
                auto t = subtitle.trim().toUpperCase().substring (0, 21);
                PixelFont::draw (img, t, (W - PixelFont::width (t)) / 2, 54, juce::Colours::black);
            }
            return img;
        }

        // eigenes Bild: einpassen (Seitenverhaeltnis bleibt), auf Schwarz/Weiss bringen
        inline juce::Image fromPicture (const juce::Image& pic, bool invert)
        {
            juce::Image img (juce::Image::ARGB, W, H, true);
            {
                juce::Graphics g (img);
                g.fillAll (juce::Colours::white);
                g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                g.drawImageWithin (pic, 0, 0, W, H, juce::RectanglePlacement::centred);
            }
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x)
                {
                    bool dark = img.getPixelAt (x, y).getPerceivedBrightness() < 0.5f;
                    img.setPixelAt (x, y, (dark != invert) ? juce::Colours::black : juce::Colours::white);
                }
            return img;
        }

        inline juce::MemoryBlock apply (const juce::MemoryBlock& original, const juce::Image& picture, juce::String& error)
        {
            error.clear();
            auto info = inspect (original);
            if (! info.ok()) { error = info.error; return {}; }
            if (! picture.isValid() || picture.getWidth() != W || picture.getHeight() != H) { error = u8 ("Bild muss 128 x 64 Punkte haben"); return {}; }
            juce::MemoryBlock out (original);
            auto* p = static_cast<juce::uint8*> (out.getData());
            encode (picture, p + info.offset);
            // Gegenprobe: liest sich wieder, nur der Bildbereich ist anders
            auto check = inspect (out);
            auto* a = static_cast<const juce::uint8*> (original.getData());
            bool onlyImage = true;
            for (size_t i = 0; i < out.getSize() && onlyImage; ++i)
                if (a[i] != p[i] && (i < info.offset || i >= info.offset + (size_t) bytes)) onlyImage = false;
            if (! check.ok() || check.device != info.device || ! onlyImage) { error = u8 ("Gegenprobe fehlgeschlagen – es wurde nichts gespeichert."); return {}; }
            return out;
        }

        // SYSTEM.VSB direkt oder aus der KORG-ZIP lesen
        inline juce::MemoryBlock load (const juce::File& f, juce::String& error)
        {
            error.clear();
            if (f.getSize() > 64 * 1024 * 1024) { error = u8 ("Datei ist zu groß"); return {}; }
            juce::MemoryBlock m;
            if (! f.loadFileAsData (m)) { error = u8 ("Datei kann nicht gelesen werden"); return {}; }
            if (m.getSize() >= 4 && std::memcmp (m.getData(), "PK\x03\x04", 4) == 0)
            {
                juce::ZipFile zip (f);
                for (int i = 0; i < zip.getNumEntries(); ++i)
                {
                    auto* e = zip.getEntry (i);
                    if (e->filename.fromLastOccurrenceOf ("/", false, false).equalsIgnoreCase ("SYSTEM.VSB") && e->uncompressedSize == fileSize)
                    {
                        std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (i));
                        juce::MemoryBlock inner;
                        if (in == nullptr || in->readIntoMemoryBlock (inner, fileSize) != (size_t) fileSize) { error = u8 ("Datei im ZIP kann nicht gelesen werden"); return {}; }
                        return inner;
                    }
                }
                error = u8 ("In diesem ZIP ist keine SYSTEM.VSB.");
                return {};
            }
            return m;
        }
    }
}
