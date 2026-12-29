#pragma once
#include <JuceHeader.h>
#include <array>
#include <map>
#include "NanoStudio.h"
#include "NanoFx.h"
#include "NanoSequencer.h"
#include "NanoAudio.h"
#include "FLMidiSetup.h"
#include "NanoSamples.h"

// Einstellungen der OstlerTekkers NanoKonfig. Die Datei OstlerTekkers_NanoKonfig.cfg
// wird mit derselben Pruefsumme geschrieben, die das FL-Skript prueft.
namespace Nano
{
    static const char* salt = "OSTLERTEKKER-666-BWK";
    static const char* cfgName = "OstlerTekkers_NanoKonfig.cfg";
    static const char* scriptName = "device_OstlerTekkers_NanoKonfig.py";

    struct ModeInfo { const char* code; const char* label; bool hasDivision; };
    static const ModeInfo modes[] = {
        { "S", "Sample",    true  }, { "A", "Toggle",    false },
        { "B", "Blink",     true  }, { "C", "Dauer",     false },
        { "D", "Pulse",     true  }, { "E", "Aus",       false },
        { "F", "Fade",      false }, { "W", "Welle",     false },
        { "L", "Schleife",  false }, { "T", "Transport", false },
    };
    [[maybe_unused]] static const char* divisions[] = { "1/1", "1/2", "1/4", "1/8", "1/16", "2x1/4" };

    inline juce::String signature (const juce::StringArray& lines)
    {
        juce::uint32 value = 0x811C9DC5u;
        juce::String all = juce::String (salt) + "\n" + lines.joinIntoString ("\n");
        for (auto* p = all.toRawUTF8(); *p != 0; ++p)
            value = (value ^ (juce::uint8) *p) * 0x01000193u;
        return juce::String::toHexString ((juce::int64) value).paddedLeft ('0', 8);
    }

    // Nur Zeichen, die das Skript zeichnen kann
    inline juce::String cleanText (const juce::String& in)
    {
        juce::String out;
        for (auto c : in.toUpperCase())
            if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '.'
                || c == '-' || c == '!' || c == '?' || c == 0xC4 || c == 0xD6 || c == 0xDC || c == 0xDF)
                out += juce::String::charToString (c);
        return out.substring (0, 40).trim();   // das Skript schneidet Leerzeichen am Rand ab
    }

    // Helligkeit einer LED in der Lichtshow (dieselbe Rechnung wie LightShow im FL-Skript).
    // x = 0..1 Fortschritt, opening = beim Start (sonst beim Beenden)
    inline float showLevel (const juce::String& mode, bool opening, int row, int col, float x)
    {
        // Wie LightShow im Skript: jede LED ruhig an oder aus, nacheinander (ohne Flackern)
        struct Cell { int row, col; };
        static const std::vector<Cell> cells = []
        {
            std::vector<Cell> v;
            for (int r = 0; r < 3; ++r) for (int c = 0; c < 13; ++c) v.push_back ({ r, c });
            return v;
        }();
        auto dist = [] (const Cell& c) { return std::sqrt (std::pow ((c.col - 6.0) / 6.0, 2.0) + std::pow ((c.row - 1) * 0.3, 2.0)); };
        auto hash = [] (const Cell& c) { return (((c.row * 73856093) ^ (c.col * 19349663)) & 0xFFFF) % 997; };
        std::vector<Cell> ranked = cells;
        if (mode == "DIMMEN") std::stable_sort (ranked.begin(), ranked.end(), [] (const Cell& a, const Cell& b) { return a.col != b.col ? a.col < b.col : a.row < b.row; });
        else if (mode == "FUNKELN") std::stable_sort (ranked.begin(), ranked.end(), [&] (const Cell& a, const Cell& b) { return hash (a) < hash (b); });
        else std::stable_sort (ranked.begin(), ranked.end(), [&] (const Cell& a, const Cell& b)
                               { auto da = dist (a), db = dist (b); if (std::abs (da - db) > 1e-9) return da > db; return a.col != b.col ? a.col < b.col : a.row < b.row; });
        float u = 1.0f;
        for (size_t k = 0; k < ranked.size(); ++k)
            if (ranked[k].row == row && ranked[k].col == col) { u = ((float) k + 0.5f) / (float) ranked.size(); break; }
        if (opening) { if (mode == "MITTE") u = 1.0f - u; return x >= u ? 1.0f : 0.0f; }
        return x < u ? 1.0f : 0.0f;
    }

    struct Settings
    {
        juce::StringArray solo, mute, rec;          // je 8, z.B. "S" oder "B:1/8"
        juce::String cycle = "S", rew = "S", ff = "S", stop = "S", play = "T", record = "T";
        bool stoppedLit = true, intro = true, outro = true;
        bool sampleShow = true;          // Lichtshow laeuft immer (Play, Pause, Stop), klingende Samples leuchten darueber
        bool chaseWhenStopped = true, chaseWhenPlaying = false, smooth = true, autoSetup = true;
        int ledEarlyMs = 15, fadeBeats = 16, gamingBeats = 16, eyeSeconds = 10;
        double chaseBeats = 0.5;
        juce::String kickName;                      // Abriss: Kanal mit der Kick, leer = selbst suchen
        double fxSpeed = 1.0;                       // Tempo der grossen Effekte (NanoFx.h)
        bool fxSwap = false;                        // mehrere nanos stehen andersherum nebeneinander
        juce::String chase = "GAMING", text = "BWK", introText = "BWK";
        // Lichtshow beim Start / Beenden von FL (wie im Skript): MITTE, DIMMEN, FUNKELN, TEXT (nur Start), TV (nur Ende)
        juce::String introMode = "TEXT", outroMode = "MITTE";
        double introSeconds = 4.0, outroSeconds = 6.0;
        bool autoChannels = true;                   // Taste ohne Verknuepfung folgt Kanal mit gleicher Nummer
        juce::String preview;                       // "INTRO:<n>" / "OUTRO:<n>" / "STUDIO:<n>": laufendes FL zeigt das Licht einmal
        Studio::Scene studio;                       // Lichtstudio (CHASE = "STUDIO")
        Seq::Pattern seq;                           // LED-Sequencer (CHASE = "SEQ")
        juce::String audioMode = "KICK";            // Audio-reaktiv (CHASE = "AUDIO")
        int audioTrack = 0;                         // 0 = Master
        double audioGain = 1.0;
        juce::String audioInput;                    // Eingang ohne FL (nur das Tool nutzt das)

        // Funktion jeder Taste: "LINK" = wie bisher ueber "Link to controller" in FL
        juce::StringArray fnSolo, fnMute, fnRec;
        juce::StringArray fnFader, fnKnob;          // Fader/Drehregler: LINK, MXVOL:n, MXPAN:n, CHVOL:n, CHPAN:n
        juce::String fnOther[11];                   // CYCLE REW FF STOP PLAY RECORD TRACK< TRACK> SET MARKER< MARKER>
        bool patternMode = false;                   // TRACK < > = Pattern - / +

        static const char* const* otherKeys()
        {
            static const char* k[] = { "FN_CYCLE", "FN_REW", "FN_FF", "FN_STOP", "FN_PLAY", "FN_RECORD",
                                       "FN_TRACK_L", "FN_TRACK_R", "FN_SET", "FN_MARKER_L", "FN_MARKER_R" };
            return k;
        }

        // Taste 0-7 S, 8-15 M, 16-23 R, 24-29 CYCLE..REC, 30-34 TRACK< TRACK> SET MARKER< MARKER>
        juce::String* function (int i)
        {
            if (i < 8) return &fnSolo.getReference (i);
            if (i < 16) return &fnMute.getReference (i - 8);
            if (i < 24) return &fnRec.getReference (i - 16);
            return &fnOther[juce::jlimit (0, 10, i - 24)];
        }

        // Funktion eines Faders/Drehreglers pruefen (wie valid_cc_fn im Skript)
        static bool validCcFunction (const juce::String& v)
        {
            auto code = v.upToFirstOccurrenceOf (":", false, false), num = v.fromFirstOccurrenceOf (":", false, false);
            if (! v.containsChar (':')) return v == "LINK";
            if (num.isEmpty() || ! num.containsOnly ("0123456789")) return false;
            int n = num.getIntValue();
            if (code == "CHVOL" || code == "CHPAN") return n >= 1 && n <= 999;
            if (code == "MXVOL" || code == "MXPAN") return n >= 0 && n <= 125;
            return false;
        }

        Settings()
        {
            for (int i = 0; i < 8; ++i) { solo.add ("S"); mute.add ("S"); rec.add ("S"); fnSolo.add ("LINK"); fnMute.add ("LINK"); fnRec.add ("LINK"); fnFader.add ("LINK"); fnKnob.add ("LINK"); }
            for (auto& f : fnOther) f = "LINK";
            rec.set (7, "L");
        }

        static juce::StringArray introModes() { return { "MITTE", "DIMMEN", "FUNKELN", "TEXT" }; }
        static juce::StringArray outroModes() { return { "MITTE", "DIMMEN", "FUNKELN", "TV" }; }

        juce::String* transport (int i)
        {
            juce::String* t[] = { &cycle, &rew, &ff, &stop, &play, &record };
            return t[i];
        }

        juce::StringArray lines() const
        {
            juce::StringArray l;
            auto b = [] (bool v) { return juce::String (v ? "true" : "false"); };
            l.add ("SOLO=" + solo.joinIntoString (","));
            l.add ("MUTE=" + mute.joinIntoString (","));
            l.add ("REC=" + rec.joinIntoString (","));
            l.add ("CYCLE=" + cycle);   l.add ("REW=" + rew);   l.add ("FF=" + ff);
            l.add ("STOP=" + stop);     l.add ("PLAY=" + play); l.add ("RECORD=" + record);
            l.add ("STOPPED_LIT=" + b (stoppedLit));
            l.add ("LED_EARLY_MS=" + juce::String (ledEarlyMs));
            l.add ("FADE_BEATS=" + juce::String (fadeBeats));
            l.add ("INTRO=" + b (intro));
            l.add ("OUTRO=" + b (outro));
            l.add ("CHASE=" + chase);
            l.add ("TEXT=" + cleanText (text));
            l.add ("INTRO_TEXT=" + cleanText (introText));
            l.add ("GAMING_BEATS=" + juce::String (gamingBeats));
            l.add ("EYE_SECONDS=" + juce::String (eyeSeconds));
            l.add ("SAMPLE_SHOW=" + b (sampleShow));
            l.add ("CHASE_WHEN_STOPPED=" + b (chaseWhenStopped));
            l.add ("CHASE_WHEN_PLAYING=" + b (chaseWhenPlaying));
            l.add ("CHASE_BEATS=" + juce::String (chaseBeats, 2));
            l.add ("KICK_NAME=" + Samples::hex (kickName));
            l.add ("FX_SPEED=" + juce::String (fxSpeed, 2));
            l.add ("FX_SWAP=" + b (fxSwap));
            l.add ("SMOOTH=" + b (smooth));
            l.add ("AUTO_SETUP=" + b (autoSetup));
            l.add ("FN_SOLO=" + fnSolo.joinIntoString (","));
            l.add ("FN_FADER=" + fnFader.joinIntoString (","));
            l.add ("FN_KNOB=" + fnKnob.joinIntoString (","));
            l.add ("FN_MUTE=" + fnMute.joinIntoString (","));
            l.add ("FN_REC=" + fnRec.joinIntoString (","));
            for (int i = 0; i < 11; ++i) l.add (juce::String (otherKeys()[i]) + "=" + fnOther[i]);
            l.add ("PATTERN_MODE=" + b (patternMode));
            l.add ("INTRO_MODE=" + introMode);
            l.add ("OUTRO_MODE=" + outroMode);
            l.add ("INTRO_SECONDS=" + juce::String (introSeconds, 1));
            l.add ("OUTRO_SECONDS=" + juce::String (outroSeconds, 1));
            l.add ("AUTO_CHANNELS=" + b (autoChannels));
            l.add ("STUDIO_FX=" + studio.fx);
            l.add ("STUDIO_LEDS=" + Studio::maskToString (studio.leds));
            l.add ("STUDIO_RATE=" + juce::String (studio.rate, 4));
            l.add ("STUDIO_DIR=" + studio.dir);
            l.add ("STUDIO_FRAMES=" + studio.framesText());
            l.add ("SEQ_STEPS=" + seq.stepsText());
            l.add ("SEQ_RATE=" + juce::String (seq.rate, 4));
            l.add ("SEQ_LEN=" + juce::String (seq.length));
            l.add ("SEQ_LOOP=" + b (seq.loop));
            l.add ("AUDIO_MODE=" + audioMode);
            l.add ("AUDIO_TRACK=" + juce::String (audioTrack));
            l.add ("AUDIO_GAIN=" + juce::String (audioGain, 2));
            l.add ("AUDIO_INPUT=" + audioInput.retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ()-_.,:&+/").substring (0, 80));
            if (preview.isNotEmpty()) l.add ("PREVIEW=" + preview);
            return l;
        }

        juce::String cfgText (const FLMidiSetup::Nanos& n) const { return cfgText (n.ports, n.devices.size() > 1, n.twins); }
        juce::String cfgText (const std::vector<int>& ports = {}) const { return cfgText (ports, ports.size() > 1, {}); }
        juce::String cfgText (const std::vector<int>& ports, bool several, const std::map<int, std::vector<int>>& twins) const
        {
            auto l = lines();
            if (! twins.empty())                        // eine nano, je FL-Version ein anderer Port
            {
                juce::StringArray t;
                for (auto& [own, others] : twins) { juce::StringArray o; for (int x : others) o.add (juce::String (x)); t.add (juce::String (own) + ":" + o.joinIntoString (",")); }
                l.add ("TWINS=" + t.joinIntoString (";"));
            }
            if (several)                                // mehrere nanos: gemeinsame Lichtshow
            {
                juce::StringArray p; for (int x : ports) p.add (juce::String (x));
                l.add ("PORTS=" + p.joinIntoString (","));
            }
            l.addArray (Samples::lines (Samples::store()));     // eigene Zuweisungen und Lichtshow je nano
            return "# Geschrieben von OstlerTekkers FL Tool. Nicht von Hand aendern.\n"
                   + l.joinIntoString ("\n") + "\nSIGNATUR=" + signature (l) + "\n";
        }

        void save (juce::PropertiesFile& p) const
        {
            p.setValue ("nano.cfg", lines().joinIntoString ("\n"));
        }

        void load (juce::PropertiesFile& p) { loadLines (juce::StringArray::fromLines (p.getValue ("nano.cfg"))); }

        // Zeilen "SCHLUESSEL=Wert" uebernehmen (gespeicherte Einstellungen oder ein Preset). Unbekanntes wird ignoriert.
        void loadLines (const juce::StringArray& stored)
        {
            for (auto& line : stored)
            {
                auto key = line.upToFirstOccurrenceOf ("=", false, false).trim();
                auto v = line.fromFirstOccurrenceOf ("=", false, false).trim();
                auto list = [&] (juce::StringArray& a)
                {
                    auto parts = juce::StringArray::fromTokens (v, ",", "");
                    if (parts.size() == 8) a = parts;
                };
                auto flag = [&] { return v == "true"; };
                if (key == "SOLO") list (solo);          else if (key == "MUTE") list (mute);
                else if (key == "REC") list (rec);       else if (key == "CYCLE") cycle = v;
                else if (key == "REW") rew = v;          else if (key == "FF") ff = v;
                else if (key == "STOP") stop = v;        else if (key == "PLAY") play = v;
                else if (key == "RECORD") record = v;    else if (key == "STOPPED_LIT") stoppedLit = flag();
                else if (key == "LED_EARLY_MS") ledEarlyMs = v.getIntValue();
                else if (key == "FADE_BEATS") fadeBeats = v.getIntValue();
                else if (key == "INTRO") intro = flag(); else if (key == "OUTRO") outro = flag();
                else if (key == "CHASE") chase = v;      else if (key == "TEXT") text = v;
                else if (key == "INTRO_TEXT") introText = v;
                else if (key == "GAMING_BEATS") gamingBeats = v.getIntValue();
                else if (key == "EYE_SECONDS") eyeSeconds = v.getIntValue();
                else if (key == "SAMPLE_SHOW") sampleShow = flag();
                else if (key == "CHASE_WHEN_STOPPED") chaseWhenStopped = flag();
                else if (key == "CHASE_WHEN_PLAYING") chaseWhenPlaying = flag();
                else if (key == "CHASE_BEATS") chaseBeats = v.getDoubleValue();
                else if (key == "KICK_NAME") kickName = Samples::unhex (v);
                else if (key == "FX_SPEED") fxSpeed = v.getDoubleValue();
                else if (key == "FX_SWAP") fxSwap = flag();
                else if (key == "SMOOTH") smooth = flag();
                else if (key == "AUTO_SETUP") autoSetup = flag();
                else if (key == "FN_SOLO") list (fnSolo);
                else if (key == "FN_FADER") list (fnFader);
                else if (key == "FN_KNOB") list (fnKnob);
                else if (key == "FN_MUTE") list (fnMute);
                else if (key == "FN_REC") list (fnRec);
                else if (key == "PATTERN_MODE") patternMode = flag();
                else if (key == "INTRO_MODE") introMode = v.toUpperCase();
                else if (key == "OUTRO_MODE") outroMode = v.toUpperCase();
                else if (key == "INTRO_SECONDS") introSeconds = v.getDoubleValue();
                else if (key == "OUTRO_SECONDS") outroSeconds = v.getDoubleValue();
                else if (key == "AUTO_CHANNELS") autoChannels = flag();
                else if (key == "STUDIO_FX") studio.fx = v.toUpperCase();
                else if (key == "STUDIO_LEDS") { Studio::Mask m; if (Studio::maskFromString (v, m)) studio.leds = m; }
                else if (key == "STUDIO_RATE") studio.rate = v.getDoubleValue();
                else if (key == "STUDIO_DIR") studio.dir = v.toUpperCase();
                else if (key == "STUDIO_FRAMES") studio.setFramesText (v);
                else if (key == "SEQ_STEPS") seq.setStepsText (v);
                else if (key == "SEQ_RATE") seq.rate = v.getDoubleValue();
                else if (key == "SEQ_LEN") seq.length = v.getIntValue();
                else if (key == "SEQ_LOOP") seq.loop = flag();
                else if (key == "AUDIO_MODE") audioMode = v.toUpperCase();
                else if (key == "AUDIO_TRACK") audioTrack = v.getIntValue();
                else if (key == "AUDIO_GAIN") audioGain = v.getDoubleValue();
                else if (key == "AUDIO_INPUT") audioInput = v.substring (0, 80);
                else
                    for (int i = 0; i < 11; ++i)
                        if (key == otherKeys()[i]) fnOther[i] = v;
            }
            // Bereiche wie im Skript (z. B. bei einem geteilten Setup von jemand anderem)
            ledEarlyMs  = juce::jlimit (0, 200, ledEarlyMs);
            fadeBeats   = juce::jlimit (1, 64, fadeBeats);
            gamingBeats = juce::jlimit (1, 64, gamingBeats);
            eyeSeconds  = juce::jlimit (2, 60, eyeSeconds);
            chaseBeats  = juce::jlimit (0.1, 4.0, chaseBeats);
            if (! introModes().contains (introMode)) introMode = "TEXT";
            if (! outroModes().contains (outroMode)) outroMode = "MITTE";
            introSeconds = juce::jlimit (1.0, 30.0, introSeconds);
            outroSeconds = juce::jlimit (1.0, 30.0, outroSeconds);
            text = text.substring (0, 40);
            introText = introText.substring (0, 40);
            studio.clamp();
            seq.clamp();
            for (auto* a : { &fnFader, &fnKnob }) for (auto& f : *a) { f = f.trim().toUpperCase(); if (! validCcFunction (f)) f = "LINK"; }
            if (! Audio::modes().contains (audioMode)) audioMode = "KICK";
            audioTrack = juce::jlimit (0, 125, audioTrack);
            audioGain = juce::jlimit (0.25, 4.0, audioGain);
            fxSpeed = juce::jlimit (0.25, 4.0, fxSpeed);
            kickName = kickName.substring (0, 80);
            if (! juce::StringArray { "GAMING", "TEXT", "BWK", "LICHT", "STUDIO", "SEQ", "AUDIO", "" }.contains (chase.toUpperCase()) && ! Fx::isCode (chase)) chase = "GAMING";
        }
    };

    // Ordner, in dem FL Studio die Controller-Skripte sucht: <FL-Benutzerdaten-Ordner>/FL Studio/Settings/Hardware.
    // Der Benutzerdaten-Ordner kommt aus FLs eigenen Einstellungen (siehe FLMidiSetup::flUserDataFolder),
    // nur wenn dort nichts steht, aus Dokumente/Image-Line (FLs Standard).
    inline juce::File scriptFolderIn (const juce::File& userData)
    {
        return userData.getChildFile ("FL Studio/Settings/Hardware/OstlerTekkers NanoKonfig");
    }
    inline juce::File scriptFolder() { return scriptFolderIn (FLMidiSetup::flUserDataFolder()); }

    // Alle Orte, an die das Skript gehoert: FLs Ordner, und zusaetzlich Dokumente/Image-Line, falls verschieden
    // und dort schon ein FL-Ordner liegt (z. B. zweite FL-Version oder vorher genutzter Ordner).
    inline juce::Array<juce::File> scriptFolders()
    {
        juce::Array<juce::File> r { scriptFolder() };
        auto docs = FLMidiSetup::documentsUserDataFolder();
        auto alt = scriptFolderIn (docs);
        if (alt != r[0] && docs.getChildFile ("FL Studio").isDirectory() && FLMidiSetup::userDataOverrideForTests() == juce::File())
            r.add (alt);
        return r;
    }

    enum class InstallState { missing, outdated, current };

    inline InstallState installStateIn (const juce::File& dir)
    {
        auto f = dir.getChildFile (scriptName);
        if (! f.existsAsFile()) return InstallState::missing;
        juce::MemoryBlock existing;
        f.loadFileAsData (existing);
        juce::MemoryBlock embedded (BinaryData::device_OstlerTekkers_NanoKonfig_py,
                                    (size_t) BinaryData::device_OstlerTekkers_NanoKonfig_pySize);
        return existing == embedded ? InstallState::current : InstallState::outdated;   // auch beschaedigt = "veraltet"
    }
    // Zustand dort, wo FL sucht; ist ein weiterer Ort veraltet, gilt das Ganze als veraltet (wird mit erneuert)
    inline InstallState installState()
    {
        auto st = installStateIn (scriptFolder());
        if (st == InstallState::current)
            for (auto& d : scriptFolders())
                if (installStateIn (d) == InstallState::outdated) return InstallState::outdated;
        return st;
    }

    inline bool installIn (const juce::File& dir)
    {
        if (! dir.createDirectory()) return false;
        return dir.getChildFile (scriptName).replaceWithData (BinaryData::device_OstlerTekkers_NanoKonfig_py,
                                                              (size_t) BinaryData::device_OstlerTekkers_NanoKonfig_pySize)
            && dir.getChildFile ("LIZENZ.txt").replaceWithData (BinaryData::LIZENZ_txt, (size_t) BinaryData::LIZENZ_txtSize)
            && dir.getChildFile ("ANLEITUNG.txt").replaceWithData (BinaryData::ANLEITUNG_txt, (size_t) BinaryData::ANLEITUNG_txtSize);
    }
    // Erfolg = dort, wo FL sucht, liegt die aktuelle Version (weitere Orte: so gut es geht)
    inline bool install()
    {
        bool ok = false;
        auto dirs = scriptFolders();
        for (int i = 0; i < dirs.size(); ++i)
        {
            bool done = installIn (dirs[i]);
            if (i == 0) ok = done;
        }
        return ok;
    }

    inline bool writeCfg (const Settings& s)
    {
        bool ok = false;
        auto dirs = scriptFolders();
        const auto text = s.cfgText (FLMidiSetup::nanosNow (scriptFolder().getFileName()));
        for (int i = 0; i < dirs.size(); ++i)
        {
            bool done = dirs[i].isDirectory() && dirs[i].getChildFile (cfgName).replaceWithText (text, false, false, "\n");
            if (i == 0) ok = done;
        }
        return ok;
    }

    // Passt die Datei beim Skript zu den Einstellungen? Eine gerade laufende Vorschau (PREVIEW) zaehlt nicht als Abweichung
    inline bool sameCfg (const juce::String& onDisk, const juce::String& wanted)
    {
        auto lines = [] (const juce::String& t)
        {
            auto l = juce::StringArray::fromLines (t); juce::StringArray out;
            for (auto& x : l) if (x.isNotEmpty() && ! x.startsWith ("PREVIEW=") && ! x.startsWith ("SIGNATUR=")) out.add (x);
            return out;
        };
        return lines (onDisk) == lines (wanted) && onDisk.contains ("SIGNATUR=");
    }
    inline bool cfgCurrent (const Settings& s)
    {
        auto f = scriptFolder().getChildFile (cfgName);
        return f.existsAsFile() && sameCfg (f.loadFileAsString(), s.cfgText (FLMidiSetup::nanosNow (scriptFolder().getFileName())));
    }

    // Lebenszeichen des Skripts in FL, eine Datei je nano (schreibt das Skript, siehe class Team dort)
    struct ScriptState { bool running = false, output = false, answered = false; juce::String setup; };
    inline ScriptState parseScriptState (const juce::String& text, double nowSeconds)
    {
        ScriptState r;
        auto l = juce::StringArray::fromLines (text);
        if (l.size() < 10 || l[0] != "NANO1" || l[9] != "END") return r;
        r.running = std::abs (nowSeconds - l[2].getDoubleValue()) < 12.0;
        r.output = l[5] == "1"; r.setup = l[6]; r.answered = l[7] == "1";
        return r;
    }
    inline ScriptState scriptState (int port)
    {
        auto f = scriptFolder().getChildFile ("OstlerTekkers_NanoKonfig." + juce::String (port) + ".state");
        return parseScriptState (f.loadFileAsString(), (double) juce::Time::currentTimeMillis() / 1000.0);
    }

    // ---------- Seite "Samples": Austausch mit dem Skript ueber kleine Dateien im Skript-Ordner
    inline juce::File bridgeFile (int port, const juce::String& kind) { return scriptFolder().getChildFile ("OstlerTekkers_NanoKonfig." + juce::String (port) + "." + kind); }
    // Ports der eingetragenen nanos; ohne FL-Eintrag die, von denen es eine Meldung des Skripts gibt
    // Laeuft in FL noch das Skript von vor dem letzten Update? FL laedt ein Skript nur beim Start.
    // file = Statusdatei einer nano ("NANO1", Bedienung, Lebenszeichen, Start, ...)
    inline bool startedBefore (const juce::File& state, juce::Time scriptWritten, juce::Time now = juce::Time::getCurrentTime())
    {
        auto l = juce::StringArray::fromLines (state.loadFileAsString()); if (l.size() < 10 || l[0] != "NANO1") return false;
        if (std::abs ((double) now.toMilliseconds() / 1000.0 - l[2].getDoubleValue()) > 12.0) return false;       // laeuft gerade nicht
        return l[3].getDoubleValue() < (double) scriptWritten.toMilliseconds() / 1000.0;
    }
    inline bool oldScriptRunning()
    {
        const auto script = scriptFolder().getChildFile ("device_OstlerTekkers_NanoKonfig.py").getLastModificationTime();
        for (auto& f : scriptFolder().findChildFiles (juce::File::findFiles, false, "OstlerTekkers_NanoKonfig.*.state")) if (startedBefore (f, script)) return true;
        return false;
    }
    // Eigene Effekte einzelner nanos, die die normale Auswahl unsichtbar machen wuerden: bei hoechstens einem angesteckten
    // Geraet alle, sonst nur, wenn wirklich jede nano ihren eigenen hat
    inline bool dropHidingShows (std::map<int, juce::String>& shows, const std::vector<int>& ports, int connected)
    {
        if (shows.empty()) return false;
        bool all = true; for (int p : ports) all = all && shows.count (p) > 0;
        if (connected > 1 && ! all) return false;
        shows.clear(); return true;
    }

    // Von mehreren Ports derselben nano (je FL-Version einer): der, auf dem das Skript gerade laeuft, sonst der zuletzt benutzte
    inline int livePort (const std::vector<int>& same)
    {
        int best = same.empty() ? 1 : same.front(); juce::Time newest;
        for (int p : same)
        {
            if (scriptState (p).running) return p;
            const auto t = bridgeFile (p, "state").getLastModificationTime();
            if (t > newest) { newest = t; best = p; }
        }
        return best;
    }
    inline std::vector<int> samplePorts()
    {
        std::vector<int> ports;
        for (auto& same : FLMidiSetup::nanosNow (scriptFolder().getFileName()).devices) ports.push_back (livePort (same));
        if (ports.empty())
            for (auto& f : scriptFolder().findChildFiles (juce::File::findFiles, false, "OstlerTekkers_NanoKonfig.*.links"))
                ports.push_back (f.getFileName().fromFirstOccurrenceOf (".", false, false).getIntValue());
        std::sort (ports.begin(), ports.end());
        ports.erase (std::unique (ports.begin(), ports.end()), ports.end());
        if (ports.size() > 3) ports.resize (3);
        return ports;
    }
    // Lebenszeichen + Zaehler fuer "Neu erkennen" und "Geraet zeigen"
    inline void writeBridge (int rescan, int identPort, int identCount)
    {
        if (scriptFolder().isDirectory())
            scriptFolder().getChildFile ("OstlerTekkers_NanoKonfig.live").replaceWithText ("LIVE1\n" + juce::String ((double) juce::Time::currentTimeMillis() / 1000.0, 3) + "\n"
                + juce::String (rescan) + "\n" + juce::String (identPort) + "\n" + juce::String (identCount) + "\nEND", false, false, "\n");
    }

    // Dieselbe Schrift wie im Skript (3 Zeilen hoch)
    inline juce::StringArray textRows (const juce::String& raw)
    {
        static const std::map<juce::juce_wchar, std::array<const char*, 3>> letters = {
            {'A',{".#.","###","#.#"}}, {'B',{"##.","###","###"}}, {'C',{"###","#..","###"}},
            {'D',{"##.","#.#","##."}}, {'E',{"###","##.","###"}}, {'F',{"###","##.","#.."}},
            {'G',{"####","#...","#.##"}}, {'H',{"#.#","###","#.#"}}, {'I',{"###",".#.","###"}},
            {'J',{"..#","..#","##."}}, {'K',{"#.#","##.","#.#"}}, {'L',{"#..","#..","###"}},
            {'M',{"##.##","#.#.#","#...#"}}, {'N',{"##.","#.#","#.#"}}, {'O',{"###","#.#","###"}},
            {'P',{"###","###","#.."}}, {'Q',{"###.","#.#.","####"}}, {'R',{"##.","##.","#.#"}},
            {'S',{".##",".#.","##."}}, {'T',{"###",".#.",".#."}}, {'U',{"#.#","#.#","###"}},
            {'V',{"#.#","#.#",".#."}}, {'W',{"#...#","#.#.#",".#.#."}}, {'X',{"#.#",".#.","#.#"}},
            {'Y',{"#.#",".#.",".#."}}, {'Z',{"##.",".#.",".##"}},
            {'0',{"###","#.#","###"}}, {'1',{"##.",".#.","###"}}, {'2',{"##.",".#.","###"}},
            {'3',{"###",".##","###"}}, {'4',{"#.#","###","..#"}}, {'5',{".##",".#.","##."}},
            {'6',{"#..","###","###"}}, {'7',{"###","..#","..#"}}, {'8',{"###","###","###"}},
            {'9',{"###","###","..#"}},
            {' ',{"..","..",".."}}, {'.',{".",".","#"}}, {'-',{"...","###","..."}},
            {'!',{"#","#","."}}, {'?',{"##",".#","#."}},
        };
        juce::String text;
        for (auto c : raw.toUpperCase())
        {
            if (c == 0xC4) text += "A"; else if (c == 0xD6) text += "O";
            else if (c == 0xDC) text += "U"; else if (c == 0xDF) text += "SS";
            else text += juce::String::charToString (c);
        }
        if (text.isEmpty()) text = " ";
        juce::StringArray rows { "", "", "" };
        bool first = true;
        for (auto c : text)
        {
            auto it = letters.find (c);
            const auto& g = it != letters.end() ? it->second : letters.at (' ');
            for (int y = 0; y < 3; ++y)
                rows.set (y, rows[y] + (first ? "" : ".") + g[(size_t) y]);
            first = false;
        }
        return rows;
    }
}
