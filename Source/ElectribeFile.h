#pragma once
#include <JuceHeader.h>
#include <deque>
#include <functional>
#include <memory>
#include <vector>
#include "Text.h"

// Dateien der KORG Electribes lesen, bearbeiten und wieder schreiben (Electribe Manager im KORG Custom Lab).
//   ESX-1:            .ESX  ("Save All": 256 Patterns, 64 Songs, 256 Mono- + 128 Stereo-Samples)
//   electribe / sampler: .e2pat/.e2spat (ein Pattern), .e2allpat/.e2sallpat (250 Patterns), e2sSample.all (Samplebank)
// Grundsatz: Es werden nur die Bytes geaendert, die der Nutzer aendert. Unbekannte Bereiche bleiben, wie sie sind.
// Aufbau ESX: KORG "ESX-1 MIDI Implementation" (Tabellen 4-23) und die offene Beschreibung im npm-Paket "electribe" (MIT),
// an echten Dateien nachgeprueft (Luecken zwischen den Samples, Endmarke, Zaehler). Aufbau electribe: KORG MIDI Implementation
// (Tabellen 1-6) und Beschreibungen der Samplebank, ebenfalls an echten Dateien nachgeprueft. Eigener Code.
namespace Tribe
{
    using Bytes = std::vector<juce::uint8>;
    inline juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

    // Ein Wert in einem Pattern, Part oder Step
    struct Field
    {
        enum Kind { number, centred, choice, flag, signedByte, inverted };
        const char* label; int at; Kind kind = number; int lo = 0, hi = 127; int shift = 0, bits = 8; int add = 0;
        std::vector<const char*> names {}; std::vector<int> values {};           // choice: values leer = 0,1,2 ...
        int get (const juce::uint8* p) const
        {
            const int raw = (p[at] >> shift) & ((1 << bits) - 1);
            return kind == signedByte ? (int) (juce::int8) p[at] : kind == inverted ? 127 - raw : raw;
        }
        void set (juce::uint8* p, int v) const
        {
            v = kind == choice && ! values.empty() ? v : juce::jlimit (lo, hi, v);
            if (kind == inverted) v = 127 - v;
            const int mask = ((1 << bits) - 1) << shift; p[at] = (juce::uint8) ((p[at] & ~mask) | ((int) ((unsigned) v << shift) & mask));
        }
        juce::String text (int v) const
        {
            if (kind == flag) return v ? de ("An") : de ("Aus");
            if (kind == choice)
            {
                if (values.empty()) { if (juce::isPositiveAndBelow (v, (int) names.size())) return Lang::tr (u8 (names[(size_t) v])); }
                else for (size_t i = 0; i < values.size(); ++i) if (values[i] == v) return Lang::tr (u8 (names[i]));
                return "Nr. " + juce::String (v);
            }
            if (kind == centred) { v -= 64; return v > 0 ? "+" + juce::String (v) : juce::String (v); }
            if (kind == signedByte) return v > 0 ? "+" + juce::String (v) : juce::String (v);
            return juce::String (v + add);
        }
    };

    enum class PartKind { drum, keys, audio, accent };
    struct SampleInfo { bool used = false; juce::String name; int channels = 1, frames = 0; double rate = 44100; };
    struct Problem { bool error = false; juce::String text; };
    struct SongInfo { juce::String name; double tempo = 120; int length = 1; };

    inline juce::uint32 be32 (const juce::uint8* p) { return ((juce::uint32) p[0] << 24) | ((juce::uint32) p[1] << 16) | ((juce::uint32) p[2] << 8) | p[3]; }
    inline juce::uint32 le32 (const juce::uint8* p) { return ((juce::uint32) p[3] << 24) | ((juce::uint32) p[2] << 16) | ((juce::uint32) p[1] << 8) | p[0]; }
    inline int be16 (const juce::uint8* p) { return (p[0] << 8) | p[1]; }
    inline int le16 (const juce::uint8* p) { return (p[1] << 8) | p[0]; }
    inline void putBe32 (juce::uint8* p, juce::uint32 v) { p[0] = (juce::uint8) (v >> 24); p[1] = (juce::uint8) (v >> 16); p[2] = (juce::uint8) (v >> 8); p[3] = (juce::uint8) v; }
    inline void putLe32 (juce::uint8* p, juce::uint32 v) { p[3] = (juce::uint8) (v >> 24); p[2] = (juce::uint8) (v >> 16); p[1] = (juce::uint8) (v >> 8); p[0] = (juce::uint8) v; }
    inline void putBe16 (juce::uint8* p, int v) { p[0] = (juce::uint8) (v >> 8); p[1] = (juce::uint8) v; }
    inline void putLe16 (juce::uint8* p, int v) { p[1] = (juce::uint8) (v >> 8); p[0] = (juce::uint8) v; }
    inline juce::String readName (const juce::uint8* p, int n) { juce::String s; for (int i = 0; i < n && p[i] != 0; ++i) s += (juce::juce_wchar) (p[i] < 32 || p[i] > 126 ? '?' : p[i]); return s.trimEnd(); }
    // Die Geraete koennen nur einfaches ASCII anzeigen
    inline juce::String plainName (juce::String s, int n)
    {
        for (auto [a, b] : { std::pair<const char*, const char*> { "ä", "ae" }, { "ö", "oe" }, { "ü", "ue" }, { "Ä", "Ae" }, { "Ö", "Oe" }, { "Ü", "Ue" }, { "ß", "ss" } }) s = s.replace (u8 (a), b);
        juce::String r; for (auto c : s) if (c >= 32 && c < 127) r += c;
        return r.substring (0, n);
    }
    inline void writeName (juce::uint8* p, int n, const juce::String& s, char pad) { auto t = plainName (s, n); for (int i = 0; i < n; ++i) p[i] = (juce::uint8) (i < t.length() ? (char) t[i] : pad); }
    inline juce::String noteName (int n) { static const char* k[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; return juce::String (k[n % 12]) + juce::String (n / 12 - 1); }

    // WAV/AIFF/FLAC/MP3 laden, auf hoechstens maxRate bringen (vorher tiefpassfiltern, damit nichts spiegelt)
    inline bool loadAudio (const juce::File& f, juce::AudioBuffer<float>& out, double& rate, double maxRate, juce::String& error)
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
        if (r == nullptr || r->lengthInSamples < 2 || r->numChannels < 1 || r->sampleRate < 1000 || r->sampleRate > 768000) { error = de ("Kein lesbares Audio: ") + f.getFileName(); return false; }
        if (r->lengthInSamples > (juce::int64) (r->sampleRate * 600)) { error = de ("Zu lang (über 10 Minuten): ") + f.getFileName(); return false; }
        const int ch = juce::jmin (2, (int) r->numChannels), n = (int) r->lengthInSamples; out.setSize (ch, n); r->read (&out, 0, n, 0, true, true); rate = r->sampleRate;
        if (rate > maxRate + 0.5)
        {
            const double ratio = rate / maxRate; const int m = (int) ((double) n / ratio); juce::AudioBuffer<float> b (ch, m);
            for (int c = 0; c < ch; ++c)
            {
                for (double q : { 0.5098, 0.6013, 0.9, 2.5629 }) { juce::IIRFilter lp; lp.setCoefficients (juce::IIRCoefficients::makeLowPass (rate, maxRate * 0.45, q)); lp.processSamples (out.getWritePointer (c), n); }
                juce::Interpolators::WindowedSinc s; std::vector<float> in ((size_t) n + 400, 0.0f); std::copy (out.getReadPointer (c), out.getReadPointer (c) + n, in.begin());
                const int skip = (int) (juce::Interpolators::WindowedSinc::getBaseLatency() / ratio + 0.5); std::vector<float> o ((size_t) (m + skip), 0.0f);      // Einschwingzeit des Filters abziehen
                s.process (ratio, in.data(), o.data(), m + skip, (int) in.size(), 0); std::copy (o.begin() + skip, o.end(), b.getWritePointer (c));
            }
            out = std::move (b); rate = maxRate;
        }
        return true;
    }
    inline bool sameChannels (const juce::AudioBuffer<float>& b) { if (b.getNumChannels() < 2) return true; for (int i = 0; i < b.getNumSamples(); ++i) if (std::abs (b.getSample (0, i) - b.getSample (1, i)) > 1.0e-4f) return false; return true; }
    inline juce::AudioBuffer<float> toMono (const juce::AudioBuffer<float>& b) { juce::AudioBuffer<float> m (1, b.getNumSamples()); m.copyFrom (0, 0, b, 0, 0, b.getNumSamples()); if (b.getNumChannels() > 1) { m.applyGain (0.5f); m.addFrom (0, 0, b, 1, 0, b.getNumSamples(), 0.5f); } return m; }
    inline int exact16 (float v) { return juce::jlimit (-32768, 32767, juce::roundToInt (v * 32768.0f)); }        // Gegenstueck zum Lesen: bitgenau
    inline juce::uint64 hashBytes (const juce::uint8* p, size_t n, juce::uint64 h = 14695981039346656037ull) { for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 1099511628211ull; return h; }
    inline int pcm16 (float v) { return juce::jlimit (-32768, 32767, juce::roundToInt (v * 32767.0f)); }

    // ================================================================ gemeinsame Oberflaeche beider Geraete
    class Document
    {
    public:
        virtual ~Document() = default;
        virtual bool isEsx() const = 0;
        virtual juce::String deviceId() const = 0;                       // Profil im KORG Custom Lab
        // Patterns
        virtual int numPatterns() const = 0;
        virtual int patternSize() const = 0;
        virtual juce::uint8* pattern (int p) = 0;
        virtual juce::String patternLabel (int p) const = 0;             // "A01" bzw. "001"
        virtual int nameLength() const = 0;
        virtual juce::String patternName (int p) = 0;
        virtual void setPatternName (int p, const juce::String& s) = 0;
        virtual double tempo (int p) = 0;
        virtual void setTempo (int p, double bpm) = 0;
        virtual const std::vector<Field>& patternFields() const = 0;
        virtual int numSteps (int p) = 0;
        virtual int numParts() const { return 16; }
        virtual juce::String partName (int part) const = 0;
        virtual PartKind partKind (int part) const = 0;
        virtual int partOffset (int part) const = 0;
        virtual const std::vector<Field>& partFields (int part) const = 0;
        virtual const std::vector<Field>& stepFields (int part) const = 0;      // Note, Laenge, Anschlag ... (leer = nur an/aus)
        virtual juce::uint8* stepBase (int p, int part, int step) = 0;          // Bezug fuer stepFields
        virtual bool step (int p, int part, int s) = 0;
        virtual void setStep (int p, int part, int s, bool on) = 0;
        virtual juce::String stepText (int p, int part, int s) = 0;             // Note, wenn der Part Noten hat
        // Klang eines Parts: Nummer im Sample-Verzeichnis, -1 = keiner
        virtual bool hasSound (int part) const = 0;
        virtual int sound (int p, int part) = 0;
        virtual void setSound (int p, int part, int index) = 0;
        virtual juce::String soundName (int index) const = 0;
        virtual int firstSample() const { return 0; }                           // davor: feste Klaenge des Geraets
        // Samples
        virtual bool hasSamples() const = 0;
        virtual int numSampleSlots() const = 0;
        virtual SampleInfo sampleInfo (int i) const = 0;
        virtual int sampleNameLength() const = 0;
        virtual void setSampleName (int i, const juce::String& s) = 0;
        virtual bool readSample (int i, juce::AudioBuffer<float>& b) const = 0;
        virtual juce::String writeSample (int i, const juce::AudioBuffer<float>& b, double rate, const juce::String& name) = 0;     // leer = gut, sonst Fehlertext
        virtual void clearSample (int i) = 0;
        virtual bool slotIsStereo (int) const { return false; }                 // ESX: eigene Plaetze fuer Stereo
        virtual double maxRate() const = 0;
        virtual juce::int64 memoryUsed() const = 0;
        virtual juce::int64 memoryTotal() const = 0;
        virtual const std::vector<Field>& sampleFields() const = 0;
        virtual juce::uint8* sampleHead (int i) = 0;
        virtual Bytes sampleState (int i) const = 0;
        virtual void setSampleState (int i, const Bytes& b) = 0;
        // Fuer Memory X: Audio austauschen, alles andere am Sample behalten. cut = vorn weggeschnittene Frames, b hat schon die neue Rate
        virtual void replaceAudio (int i, const juce::AudioBuffer<float>& b, double newRate, int cut) = 0;
        virtual juce::uint64 contentKey (int i) const = 0;                      // gleich, wenn Klang und Einstellungen gleich sind (Name egal)
        virtual bool lengthMatters (int i) const = 0;                           // Schleife, Slices oder Stretch: nicht kuerzen
        virtual bool canResample (int) const { return true; }
        virtual int playedFrames (int i) const { return sampleInfo (i).frames; } // danach kommt nichts Hoerbares mehr
        virtual juce::int64 bytesFor (int channels, int frames) const = 0;
        // Songs (nur ESX)
        virtual int numSongs() const { return 0; }
        virtual juce::uint8* song (int) { return nullptr; }
        virtual juce::String songName (int) { return {}; }
        virtual std::vector<Problem> check() = 0;

        // ---- Bearbeiten mit Rueckgaengig. Vor jeder Aenderung den betroffenen Teil merken.
        enum What { aPattern, aSample, aSong };
        struct Part { What what; int index; Bytes data; };
        using Snapshot = std::vector<Part>;
        void remember (std::vector<std::pair<What, int>> parts)
        {
            Snapshot s; for (auto& [w, i] : parts) s.push_back ({ w, i, grab (w, i) });
            undoStack.push_back (std::move (s)); redoStack.clear(); changed = true;
            size_t bytes = 0; for (auto& e : undoStack) for (auto& q : e) bytes += q.data.size();
            while (undoStack.size() > 1 && (undoStack.size() > 300 || bytes > 256u * 1024u * 1024u)) { for (auto& q : undoStack.front()) bytes -= q.data.size(); undoStack.pop_front(); }
        }
        void remember (What w, int i) { remember ({ { w, i } }); }
        bool canUndo() const { return ! undoStack.empty(); }
        bool canRedo() const { return ! redoStack.empty(); }
        bool undo() { return swapState (undoStack, redoStack); }
        bool redo() { return swapState (redoStack, undoStack); }
        bool isChanged() const { return changed; }
        void markSaved() { changed = false; }
        void markChanged() { changed = true; }

        // Zusammengesetzte Schritte
        void copyPattern (int from, int to) { if (from == to) return; Bytes b (pattern (from), pattern (from) + patternSize()); remember (aPattern, to); std::copy (b.begin(), b.end(), pattern (to)); }
        void swapPatterns (int a, int b) { if (a == b) return; remember ({ { aPattern, a }, { aPattern, b } }); std::swap_ranges (pattern (a), pattern (a) + patternSize(), pattern (b)); }
        void clearSteps (int p) { remember (aPattern, p); for (int k = 0; k < numParts(); ++k) if (partKind (k) != PartKind::accent) for (int s = 0; s < maxSteps(); ++s) if (step (p, k, s)) setStep (p, k, s, false); }
        void clearPart (int p, int part) { remember (aPattern, p); for (int s = 0; s < maxSteps(); ++s) if (step (p, part, s)) setStep (p, part, s, false); }
        virtual int maxSteps() const = 0;
        std::vector<int> patternsUsing (int sample) { std::vector<int> r; for (int p = 0; p < numPatterns(); ++p) for (int k = 0; k < numParts(); ++k) if (hasSound (k) && sound (p, k) == sample) { r.push_back (p); break; } return r; }
        // Sample auf einen anderen Platz (tauscht, wenn dort eins liegt); alle Patterns zeigen danach auf den richtigen Platz
        juce::String moveSample (int from, int to)
        {
            if (from == to) return {};
            if (slotIsStereo (from) != slotIsStereo (to)) return de ("Mono- und Stereo-Samples haben eigene Plätze. Tauschen geht nur innerhalb einer Art.");
            std::vector<std::pair<What, int>> parts { { aSample, from }, { aSample, to } };
            for (int p = 0; p < numPatterns(); ++p) for (int k = 0; k < numParts(); ++k) if (hasSound (k)) { const int s = sound (p, k); if (s == from || s == to) { parts.push_back ({ aPattern, p }); break; } }
            remember (parts); auto a = sampleState (from), b = sampleState (to); setSampleState (from, b); setSampleState (to, a);
            for (auto& [w, p] : parts) if (w == aPattern) for (int k = 0; k < numParts(); ++k) if (hasSound (k)) { const int s = sound (p, k); if (s == from) setSound (p, k, to); else if (s == to) setSound (p, k, from); }
            return {};
        }
    protected:
        Bytes grab (What w, int i)
        {
            if (w == aSample) return sampleState (i);
            auto* p = w == aPattern ? pattern (i) : song (i); return Bytes (p, p + (w == aPattern ? patternSize() : 528));
        }
        void put (What w, int i, const Bytes& b) { if (w == aSample) setSampleState (i, b); else std::copy (b.begin(), b.end(), w == aPattern ? pattern (i) : song (i)); }
        bool swapState (std::deque<Snapshot>& from, std::deque<Snapshot>& to)
        {
            if (from.empty()) return false;
            auto s = std::move (from.back()); from.pop_back(); Snapshot now; for (auto& q : s) now.push_back ({ q.what, q.index, grab (q.what, q.index) });
            for (auto& q : s) put (q.what, q.index, q.data); to.push_back (std::move (now)); changed = true; return true;
        }
        std::deque<Snapshot> undoStack, redoStack; bool changed = false;
    };

    // ================================================================ ESX-1
    class Esx final : public Document
    {
    public:
        static constexpr int patAt = 0x200, patSize = 4280, songAt = 0x130000, songSize = 528, countAt = 0x1B0020, monoAt = 0x1B0100, stereoAt = 0x1B2900, sliceAt = 0x1B4200, pcmAt = 0x250000;
        static constexpr juce::int64 maxPcm = 0xC00000LL * 2;

        static bool looksRight (const juce::uint8* d, size_t n) { return n >= 12 && std::memcmp (d, "KORG", 4) == 0 && std::memcmp (d + 8, "ESX", 3) == 0; }
        static std::unique_ptr<Esx> read (const juce::MemoryBlock& m, juce::String& error)
        {
            const auto* d = (const juce::uint8*) m.getData(); const size_t n = m.getSize();
            if (! looksRight (d, n)) { error = de ("Das ist keine ESX-1-Datei (.ESX)."); return {}; }
            if (n < (size_t) pcmAt + 16) { error = de ("Die ESX-Datei ist zu kurz, sie wurde wohl nicht vollständig kopiert."); return {}; }
            auto e = std::make_unique<Esx>(); e->head.assign (d, d + pcmAt); e->tail.assign (d + pcmAt, d + n);
            for (int i = 0; i < 384; ++i)
            {
                auto& s = e->slots[(size_t) i]; const bool st = i >= 256; const int hs = st ? 44 : 40; const auto* h = d + (st ? stereoAt + (i - 256) * 44 : monoAt + i * 40);
                s.head.assign (h, h + hs); if (! st) s.slices.assign (d + sliceAt + i * 2048, d + sliceAt + (i + 1) * 2048);
                for (int c = 0; c < (st ? 2 : 1); ++c)
                {
                    const auto a = be32 (h + 8 + c * 8), b = be32 (h + 12 + c * 8); if (a == 0xFFFFFFFFu) continue;
                    if ((juce::uint64) b < (juce::uint64) a + 16 || (size_t) pcmAt + b > n) { error = de ("Die ESX-Datei ist beschädigt: Sample ") + e->sampleLabel (i) + de (" zeigt ins Leere."); return {}; }
                    s.pcm[c].assign (d + pcmAt + a, d + pcmAt + b); if (c == 0) s.order = a;
                }
                if (st && s.pcm[0].size() != s.pcm[1].size()) { error = de ("Die ESX-Datei ist beschädigt: Sample ") + e->sampleLabel (i) + de (" hat zwei verschieden lange Seiten."); return {}; }
            }
            return e;
        }
        // Ohne Aenderung an den Samples bleibt der Sample-Teil Byte fuer Byte gleich
        juce::MemoryBlock write()
        {
            juce::MemoryBlock out;
            if (! samplesTouched) { out.append (head.data(), head.size()); out.append (tail.data(), tail.size()); return out; }
            Bytes h = head, data; std::vector<int> order; for (int i = 0; i < 384; ++i) if (! slots[(size_t) i].pcm[0].empty()) order.push_back (i);
            std::sort (order.begin(), order.end(), [this] (int a, int b) { return slots[(size_t) a].order < slots[(size_t) b].order; });
            int count[2] { 0, 0 };
            for (int i : order)
            {
                auto s = slots[(size_t) i]; const bool st = i >= 256; ++count[st];
                for (int c = 0; c < (st ? 2 : 1); ++c)
                {
                    auto pcm = s.pcm[c]; const auto a = (juce::uint32) data.size(), b = a + (juce::uint32) pcm.size();
                    putBe32 (&pcm[4], a); putBe32 (&pcm[8], b); pcm[12] = (juce::uint8) (st ? i - 256 : i); pcm[13] = (juce::uint8) (st ? c + 1 : 0);
                    putBe32 (&s.head[(size_t) (8 + c * 8)], a); putBe32 (&s.head[(size_t) (12 + c * 8)], b);
                    data.insert (data.end(), pcm.begin(), pcm.end()); data.resize ((size_t) ((b + 4u) & ~3u), 0);       // wie das Geraet: mindestens 1 Byte Luft, auf 4 gerundet
                }
                std::copy (s.head.begin(), s.head.end(), h.begin() + (st ? stereoAt + (i - 256) * 44 : monoAt + i * 40));
            }
            for (int i = 0; i < 384; ++i)
            {
                auto& s = slots[(size_t) i]; if (s.pcm[0].empty()) std::copy (s.head.begin(), s.head.end(), h.begin() + (i >= 256 ? stereoAt + (i - 256) * 44 : monoAt + i * 40));
                if (i < 256) std::copy (s.slices.begin(), s.slices.end(), h.begin() + sliceAt + i * 2048);
            }
            const auto end = (juce::uint32) data.size(); putBe32 (&h[countAt], (juce::uint32) count[0]); putBe32 (&h[countAt + 4], (juce::uint32) count[1]); putBe32 (&h[countAt + 8], end);
            juce::uint8 mark[16] { 0x80, 0, 0x7f, 0xff, 0, 0, 0, 0, 0x01, 0x7f, 0xff, 0xfe, 0, 0xff, 0xff, 0xff }; putBe32 (mark + 4, end);      // Endmarke: der freie Rest
            out.append (h.data(), h.size()); out.append (data.data(), data.size()); out.append (mark, 16); return out;
        }

        bool isEsx() const override { return true; }
        juce::String deviceId() const override { return "esx1_sm"; }
        int numPatterns() const override { return 256; }
        int patternSize() const override { return patSize; }
        juce::uint8* pattern (int p) override { return head.data() + patAt + p * patSize; }
        juce::String patternLabel (int p) const override { return juce::String::charToString ((juce::juce_wchar) ('A' + p / 64)) + juce::String (p % 64 + 1).paddedLeft ('0', 2); }
        int nameLength() const override { return 8; }
        juce::String patternName (int p) override { return readName (pattern (p), 8); }
        void setPatternName (int p, const juce::String& s) override { writeName (pattern (p), 8, s, ' '); }
        static double tempoAt (const juce::uint8* t) { const int v = be16 (t); return (v >> 7) + juce::jmin (9, v & 15) * 0.1; }
        static void putTempo (juce::uint8* t, double bpm) { const int x = juce::roundToInt (juce::jlimit (20.0, 300.0, bpm) * 10.0); putBe16 (t, ((x / 10) << 7) | (be16 (t) & 0x70) | (x % 10)); }
        double tempo (int p) override { return tempoAt (pattern (p) + 8); }
        void setTempo (int p, double bpm) override { putTempo (pattern (p) + 8, bpm); }
        const std::vector<Field>& patternFields() const override
        {
            static const std::vector<Field> f {
                { "Länge (Takte)", 11, Field::number, 0, 7, 0, 3, 1 }, { "Letzter Step", 13, Field::number, 0, 15, 0, 8, 1 }, { "Swing %", 10, Field::number, 0, 25, 0, 8, 50 },
                { "Raster", 11, Field::choice, 0, 3, 4, 2, 0, { "1/16", "1/32", "Triole", "Triole 2" } }, { "Roll", 11, Field::choice, 0, 2, 6, 2, 0, { "2-fach", "3-fach", "4-fach" } },
                { "FX-Kette", 12, Field::choice, 0, 3, 0, 8, 0, { "getrennt", "1 → 2", "2 → 3", "1 → 2 → 3" } }, 
                { "FX 1", 1148, Field::choice, 0, 15, 0, 8, 0, fxNames() }, { "FX 1 Edit 1", 1149 }, { "FX 1 Edit 2", 1150 }, { "FX 2", 1152, Field::choice, 0, 15, 0, 8, 0, fxNames() }, { "FX 2 Edit 1", 1153 }, { "FX 2 Edit 2", 1154 },
                { "FX 3", 1156, Field::choice, 0, 15, 0, 8, 0, fxNames() }, { "FX 3 Edit 1", 1157 }, { "FX 3 Edit 2", 1158 } };
            return f;
        }
        int numSteps (int p) override { return ((pattern (p)[11] & 7) + 1) * 16; }
        int maxSteps() const override { return 128; }
        juce::String partName (int k) const override { static const char* n[] = { "Drum 1", "Drum 2", "Drum 3", "Drum 4", "Drum 5", "Drum 6A", "Drum 6B", "Drum 7A", "Drum 7B", "Keyboard 1", "Keyboard 2", "Stretch 1", "Stretch 2", "Slice", "Audio In", "Accent" }; return n[k]; }
        PartKind partKind (int k) const override { return k == 9 || k == 10 ? PartKind::keys : k == 14 ? PartKind::audio : k == 15 ? PartKind::accent : PartKind::drum; }
        int partOffset (int k) const override { return k < 9 ? 24 + k * 34 : k < 11 ? 330 + (k - 9) * 274 : k < 14 ? 878 + (k - 11) * 32 : k == 14 ? 974 : 1130; }
        const std::vector<Field>& partFields (int k) const override
        {
            static const auto common = [] (int cut, int level, int start, int flags, int pitch, int glide)
            {
                std::vector<Field> f; f.push_back ({ "Lautstärke", level }); if (pitch >= 0) f.push_back ({ "Tonhöhe", pitch, Field::centred }); f.push_back ({ "Panorama", level + 1, Field::centred });
                if (glide >= 0) f.push_back ({ "Glide", glide });
                f.push_back ({ "EG-Zeit", level + 2 }); if (start >= 0) f.push_back ({ "Startpunkt", start });
                f.push_back ({ "Filter", cut - 1, Field::choice, 0, 3, 0, 8, 0, { "LPF", "HPF", "BPF", "BPF+" } }); f.push_back ({ "Cutoff", cut }); f.push_back ({ "Resonanz", cut + 1 }); f.push_back ({ "EG-Stärke", cut + 2, Field::centred });
                f.push_back ({ "Amp EG", flags, Field::flag, 0, 1, 4, 1 }); f.push_back ({ "Roll", flags, Field::flag, 0, 1, 3, 1 }); if (start >= 0) f.push_back ({ "Rückwärts", flags, Field::flag, 0, 1, 5, 1 });
                f.push_back ({ "FX senden", flags, Field::flag, 0, 1, 2, 1 }); f.push_back ({ "FX-Weg", flags, Field::choice, 0, 2, 0, 2, 0, { "FX 1", "FX 2", "FX 3" } });
                f.push_back ({ "Mod-Form", flags + 1, Field::choice, 0, 4, 4, 3, 0, { "Sägezahn", "Rechteck", "Dreieck", "S&H", "EG" } }); f.push_back ({ "Mod-Ziel", flags + 1, Field::choice, 0, 3, 0, 3, 0, { "Pitch", "Cutoff", "Amp", "Pan" } });
                f.push_back ({ "Mod-Tempo", flags + 2 }); f.push_back ({ "Mod-Stärke", flags + 3, Field::centred }); f.push_back ({ "BPM Sync", flags + 1, Field::flag, 0, 1, 7, 1 });
                f.push_back ({ "Motion", flags + 4, Field::choice, 0, 2, 0, 8, 0, { "Aus", "Smooth", "Trig Hold" } }); return f;
            };
            static const auto drum = common (5, 9, 12, 13, 8, -1), keys = common (6, 9, 12, 13, -1, 4), stretch = common (3, 7, 10, 11, 6, -1), audio = common (1, 4, -1, 7, -1, -1);
            static const std::vector<Field> accent { { "Stärke", 0 }, { "Motion", 1, Field::choice, 0, 2, 0, 8, 0, { "Aus", "Smooth", "Trig Hold" } } };
            return k < 9 ? drum : k < 11 ? keys : k < 14 ? stretch : k == 14 ? audio : accent;
        }
        const std::vector<Field>& stepFields (int k) const override
        {
            static const std::vector<Field> none, keys { { "Note", 0, Field::number, 0, 127, 0, 7 }, { "Länge", 128, Field::number, 0, 255 } }, audio { { "Länge", 0, Field::number, 0, 255 } };
            return k == 9 || k == 10 ? keys : k == 14 ? audio : none;
        }
        static double gateSteps (int v) { return v < 128 ? (v + 1) * 0.25 : v < 192 ? 32.0 + (v - 127) * 0.5 : 64.0 + (v - 191); }          // KORG-Tabelle T7-1
        juce::uint8* stepBase (int p, int k, int s) override { auto* q = pattern (p) + partOffset (k); return partKind (k) == PartKind::keys ? q + 18 + s : q + 28 + s; }
        static int seqAt (int k) { return k < 9 ? 18 : k < 14 ? 16 : k == 14 ? 12 : 2; }
        bool step (int p, int k, int s) override { auto* q = pattern (p) + partOffset (k); return partKind (k) == PartKind::keys ? (q[18 + s] & 0x80) == 0 : (q[seqAt (k) + s / 8] >> (s % 8)) & 1; }
        void setStep (int p, int k, int s, bool on) override
        {
            auto* q = pattern (p) + partOffset (k);
            if (partKind (k) == PartKind::keys) { q[18 + s] = (juce::uint8) (on ? q[18 + s] & 0x7f : q[18 + s] | 0x80); return; }
            auto& b = q[seqAt (k) + s / 8]; b = (juce::uint8) (on ? b | (1 << (s % 8)) : b & ~(1 << (s % 8)));
        }
        juce::String stepText (int p, int k, int s) override { return partKind (k) == PartKind::keys && step (p, k, s) ? noteName (stepBase (p, k, s)[0] & 0x7f) : juce::String(); }
        bool hasSound (int k) const override { return k < 14; }
        int sound (int p, int k) override { const int v = be16 (pattern (p) + partOffset (k)); return v >= 0x8000 || v >= 384 ? -1 : v; }
        void setSound (int p, int k, int i) override { putBe16 (pattern (p) + partOffset (k), i < 0 ? 0x8000 : i); }
        juce::String sampleLabel (int i) const { return i < 256 ? juce::String (i).paddedLeft ('0', 3) : "S" + juce::String (i - 256).paddedLeft ('0', 3); }
        juce::String soundName (int i) const override { if (i < 0) return de ("Aus"); auto s = sampleInfo (i); return sampleLabel (i) + "  " + (s.used ? s.name : de ("(leer)")); }

        bool hasSamples() const override { return true; }
        int numSampleSlots() const override { return 384; }
        bool slotIsStereo (int i) const override { return i >= 256; }
        int sampleNameLength() const override { return 8; }
        double maxRate() const override { return 44100.0; }
        SampleInfo sampleInfo (int i) const override
        {
            auto& s = slots[(size_t) i]; SampleInfo r; r.channels = i >= 256 ? 2 : 1; r.used = ! s.pcm[0].empty(); if (! r.used) return r;
            r.name = readName (s.head.data(), 8); r.frames = (int) (s.pcm[0].size() - 16) / 2; r.rate = be32 (s.head.data() + (i >= 256 ? 32 : 28)); if (r.rate < 1000 || r.rate > 192000) r.rate = 44100; return r;
        }
        void setSampleName (int i, const juce::String& s) override { writeName (slots[(size_t) i].head.data(), 8, s, ' '); samplesTouched = true; }
        bool readSample (int i, juce::AudioBuffer<float>& b) const override
        {
            auto in = sampleInfo (i); if (! in.used) return false; b.setSize (in.channels, in.frames);
            for (int c = 0; c < in.channels; ++c) { const auto* q = slots[(size_t) i].pcm[c].data() + 16; auto* w = b.getWritePointer (c); for (int n = 0; n < in.frames; ++n) w[n] = (float) (juce::int16) be16 (q + n * 2) / 32768.0f; }
            return true;
        }
        // Das Geraet spielt immer mit 44,1 kHz. Samples mit anderer Rate brauchen dazu die passende Stimmung: Vorzeichen + Halbtoene, Cent
        // (an echten Dateien nachgeprueft: 22050 Hz = -12.00, 32000 Hz = -5.55, 48000 Hz = +1.47)
        static double tuneAt (const juce::uint8* t) { return ((t[0] & 0x80) ? -1.0 : 1.0) * ((t[0] & 0x7f) + juce::jmin (99, (int) t[1]) / 100.0); }
        static void putTune (juce::uint8* t, double semis) { const int c = juce::jmin (12799, juce::roundToInt (std::abs (semis) * 100.0)); t[0] = (juce::uint8) ((c / 100) | (semis < 0 && c > 0 ? 0x80 : 0)); t[1] = (juce::uint8) (c % 100); }
        juce::String writeSample (int i, const juce::AudioBuffer<float>& src, double rate, const juce::String& name) override
        {
            const bool st = i >= 256; auto b = st ? src : toMono (src); const int n = b.getNumSamples(), ch = st ? 2 : 1;
            juce::int64 old = 0; for (auto& p : slots[(size_t) i].pcm) old += (juce::int64) p.size();
            if (memoryUsed() - old + (juce::int64) ch * (n * 2 + 20) > maxPcm) return de ("Kein Platz mehr im Sample-Speicher der ESX-1 (24 MB).");
            Slot s; s.order = ++lastOrder; s.head.assign (st ? 44 : 40, 0); writeName (s.head.data(), 8, name, ' ');
            auto* h = s.head.data() + (st ? 24 : 16); putBe32 (h, 0); putBe32 (h + 4, (juce::uint32) (n - 1)); if (! st) putBe32 (h + 8, (juce::uint32) (n - 1));      // Start, Ende, Schleife (nur mono) = Ende: keine Schleife
            putBe32 (s.head.data() + (st ? 32 : 28), (juce::uint32) juce::roundToInt (rate)); putTune (s.head.data() + (st ? 36 : 32), 12.0 * std::log2 (rate / 44100.0)); s.head[st ? 40u : 36u] = 0x80;      // Stimmung zur Abtastrate, kein Stretch-Raster
            if (! st) s.slices.assign (2048, 0xff);
            for (int c = 0; c < ch; ++c)
            {
                auto& o = s.pcm[c]; o.assign ((size_t) (16 + n * 2), 0); o[0] = 0x80; o[2] = 0x7f; o[3] = o[14] = o[15] = 0xff; const auto* r = b.getReadPointer (juce::jmin (c, b.getNumChannels() - 1));
                for (int k = 0; k < n; ++k) putBe16 (&o[(size_t) (16 + k * 2)], pcm16 (r[k]));
            }
            slots[(size_t) i] = std::move (s); samplesTouched = true; return {};
        }
        void clearSample (int i) override
        {
            const bool st = i >= 256; Slot s; s.head.assign (st ? 44 : 40, 0); writeName (s.head.data(), 8, {}, ' '); putBe32 (&s.head[8], 0xFFFFFFFFu); if (st) putBe32 (&s.head[16], 0xFFFFFFFFu);
            putBe32 (&s.head[st ? 32u : 28u], 44100); s.head[st ? 40u : 36u] = 0x80; if (! st) s.slices.assign (2048, 0xff); slots[(size_t) i] = std::move (s); samplesTouched = true;
        }
        juce::int64 memoryUsed() const override { juce::int64 n = 0; for (auto& s : slots) for (auto& p : s.pcm) if (! p.empty()) n += (juce::int64) ((p.size() + 4) & ~(size_t) 3); return n; }
        juce::int64 memoryTotal() const override { return maxPcm; }
        const std::vector<Field>& sampleFields() const override { static const std::vector<Field> f { { "+12 dB", 34, Field::choice, 0, 1, 0, 8, 0, { "Aus", "An", "Aus" }, { 0, 1, 255 } } }; return f; }
        juce::uint8* sampleHead (int i) override { samplesTouched = true; return slots[(size_t) i].head.data() + (i >= 256 ? 4 : 0); }       // Stereo-Kopf ist 4 Byte laenger
        Bytes sampleState (int i) const override
        {
            auto& s = slots[(size_t) i]; Bytes b (28); putBe32 (&b[0], (juce::uint32) s.head.size()); putBe32 (&b[4], (juce::uint32) s.slices.size()); putBe32 (&b[8], (juce::uint32) s.pcm[0].size()); putBe32 (&b[12], (juce::uint32) s.pcm[1].size());
            putBe32 (&b[16], (juce::uint32) (s.order >> 32)); putBe32 (&b[20], (juce::uint32) s.order); for (auto* v : { &s.head, &s.slices, &s.pcm[0], &s.pcm[1] }) b.insert (b.end(), v->begin(), v->end()); return b;
        }
        void setSampleState (int i, const Bytes& b) override
        {
            Slot s; s.order = ((juce::uint64) be32 (&b[16]) << 32) | be32 (&b[20]); size_t at = 28; int k = 0;
            for (auto* v : { &s.head, &s.slices, &s.pcm[0], &s.pcm[1] }) { const size_t n = be32 (&b[(size_t) k++ * 4]); v->assign (b.begin() + (long) at, b.begin() + (long) (at + n)); at += n; }
            slots[(size_t) i] = std::move (s); samplesTouched = true;
        }
        juce::uint64 contentKey (int i) const override
        {
            auto& s = slots[(size_t) i]; const size_t from = i >= 256 ? 24 : 16; auto h = hashBytes (s.head.data() + from, s.head.size() - from); h = hashBytes (s.slices.data(), numSlices (i) > 0 ? s.slices.size() : 0, h);
            for (auto& p : s.pcm) if (p.size() > 16) h = hashBytes (p.data() + 16, p.size() - 16, h); return h ^ (i >= 256 ? 1u : 0u);
        }
        int numSlices (int i) const { return i < 256 ? slots[(size_t) i].head[37] : 0; }
        bool lengthMatters (int i) const override
        {
            const auto* h = slots[(size_t) i].head.data(); const int step = h[i >= 256 ? 40 : 36];
            return numSlices (i) > 0 || (step != 0 && step < 0x80) || (i < 256 && be32 (h + 24) < be32 (h + 20));
        }
        int playedFrames (int i) const override { const int n = sampleInfo (i).frames, end = (int) juce::jmin (0x7ffffff0u, be32 (slots[(size_t) i].head.data() + (i >= 256 ? 28 : 20))); return end > 0 && end < n ? end + 1 : n; }
        juce::int64 bytesFor (int channels, int frames) const override { return (juce::int64) channels * (((juce::int64) 16 + frames * 2 + 4) & ~(juce::int64) 3); }
        void replaceAudio (int i, const juce::AudioBuffer<float>& b, double newRate, int cut) override
        {
            auto& s = slots[(size_t) i]; const bool st = i >= 256; const double old = sampleInfo (i).rate, f = newRate / old; const int n = b.getNumSamples(); auto* h = s.head.data();
            auto move = [&] (juce::uint8* p) { const auto v = be32 (p); if (v != 0xFFFFFFFFu) putBe32 (p, (juce::uint32) juce::jlimit (0, n - 1, juce::roundToInt (((double) v - cut) * f))); };
            for (int k = st ? 24 : 16; k < (st ? 32 : 28); k += 4) move (h + k);
            for (int k = 0; k < juce::jmin (128, numSlices (i)); ++k) { auto* q = &s.slices[(size_t) k * 16]; move (q); for (int w : { 4, 8 }) putBe32 (q + w, (juce::uint32) juce::roundToInt (be32 (q + w) * f)); }
            if (std::abs (newRate - old) > 0.5) { putTune (h + (st ? 36 : 32), tuneAt (h + (st ? 36 : 32)) + 12.0 * std::log2 (f)); putBe32 (h + (st ? 32 : 28), (juce::uint32) juce::roundToInt (newRate)); }
            for (int c = 0; c < (st ? 2 : 1); ++c) { auto& o = s.pcm[c]; o.resize ((size_t) (16 + n * 2)); const auto* r = b.getReadPointer (juce::jmin (c, b.getNumChannels() - 1)); for (int k = 0; k < n; ++k) putBe16 (&o[(size_t) (16 + k * 2)], exact16 (r[k])); }
            samplesTouched = true;
        }
        // Slice-Tabelle fuer eine Sample-Bank: je Slice Anfang, Mitte, Laenge, Pegel (Aufbau wie in echten Dateien)
        void setSlices (int i, const std::vector<std::pair<int, int>>& parts, int steps)
        {
            auto& s = slots[(size_t) i]; s.slices.assign (2048, 0); for (size_t k = 0; k < parts.size() && k < 128; ++k) { auto* q = &s.slices[k * 16]; putBe32 (q, (juce::uint32) parts[k].first); putBe32 (q + 4, (juce::uint32) parts[k].second / 2); putBe32 (q + 8, (juce::uint32) parts[k].second); putBe32 (q + 12, 32767); }
            s.head[36] = 0xff; s.head[37] = (juce::uint8) parts.size(); s.head[38] = 0; s.head[39] = (juce::uint8) steps; samplesTouched = true;
        }
        int numSongs() const override { return 64; }
        juce::uint8* song (int i) override { return head.data() + songAt + i * songSize; }
        juce::String songName (int i) override { return readName (song (i), 8); }
        static const std::vector<Field>& songFields()
        {
            static const std::vector<Field> f { { "Länge", 11, Field::number, 0, 255, 0, 8, 1 }, { "Tempo fest", 10, Field::flag, 0, 1, 0, 8 }, { "Mute halten", 12, Field::flag, 0, 1, 0, 8 }, { "Nächster Song", 13, Field::number, 0, 64, 0, 8 } }; return f;
        }
        std::vector<Problem> check() override
        {
            std::vector<Problem> r; int empty = 0; juce::StringArray where;
            if (memoryUsed() > maxPcm) r.push_back ({ true, de ("Die Samples passen nicht in den Speicher der ESX-1.") });
            for (int p = 0; p < 256; ++p)
            {
                auto t = be16 (pattern (p) + 8) >> 7; if (t < 20 || t > 300) r.push_back ({ true, de ("Pattern ") + patternLabel (p) + de (": Tempo außerhalb von 20 bis 300.") });
                bool hit = false; for (int k = 0; k < 14; ++k) { const int i = sound (p, k); if (i < 0 || sampleInfo (i).used) continue; bool plays = false; for (int s = 0; s < numSteps (p); ++s) plays |= step (p, k, s); if (plays) { hit = true; break; } }
                if (hit) { ++empty; if (where.size() < 8) where.add (patternLabel (p)); }
            }
            if (empty > 0) r.push_back ({ false, juce::String (empty) + de (" Pattern(s) spielen einen leeren Sample-Platz: ") + where.joinIntoString (", ") + (empty > where.size() ? u8 (" …") : juce::String()) });
            juce::StringArray high; for (int i = 0; i < 384; ++i) if (auto in = sampleInfo (i); in.used && std::abs (in.rate - 44100.0) > 1.0 && be16 (slots[(size_t) i].head.data() + (i >= 256 ? 36 : 32)) == 0) high.add (sampleLabel (i));
            if (! high.isEmpty()) r.push_back ({ false, de ("Diese Samples spielt die ESX-1 in falscher Tonhöhe. Bitte die WAV-Datei neu laden: ") + high.joinIntoString (", ") });
            for (int s = 0; s < 64; ++s) if (const int n = song (s)[13]; n > 64) r.push_back ({ true, "Song " + juce::String (s + 1) + de (": ungültiger Folgesong.") });
            return r;
        }
    private:
        static std::vector<const char*> fxNames() { return { "Reverb", "BPM Sync Delay", "Short Delay", "Mod Delay", "Grain Shifter", "Cho/Flg", "Phaser", "Ring Mod", "Talking Mod", "Pitch Shifter", "Compressor", "Distortion", "Decimator", "EQ", "LPF", "HPF" }; }
        struct Slot { Bytes head, slices, pcm[2]; juce::uint64 order = 0; };
        Bytes head, tail; std::array<Slot, 384> slots; juce::uint64 lastOrder = 1ull << 40; bool samplesTouched = false;
    };

    // ================================================================ electribe / electribe sampler
    class E2 final : public Document
    {
    public:
        static constexpr int patSize = 0x4000, allAt = 0x10100, slotCount = 999, firstUser = 500, headSize = 0x1000;
        static constexpr juce::int64 maxPcm = 26214396;

        static bool looksLikePatterns (const juce::uint8* d, size_t n) { return (n == 0x100 + patSize && std::memcmp (d, "KORG", 4) == 0 && std::memcmp (d + 0x100, "PTST", 4) == 0) || (n >= (size_t) allAt + patSize && std::memcmp (d, "KORG", 4) == 0 && std::memcmp (d + allAt, "PTST", 4) == 0); }
        static bool looksLikeSamples (const juce::uint8* d, size_t n) { return n >= headSize && std::memcmp (d, "e2s sample all", 14) == 0; }

        // Eine Datei dazuladen (Patterns ODER Samplebank). leer = gut
        juce::String load (const juce::MemoryBlock& m)
        {
            const auto* d = (const juce::uint8*) m.getData(); const size_t n = m.getSize();
            if (looksLikeSamples (d, n)) return loadSamples (d, n);
            if (n < 16 || std::memcmp (d, "KORG", 4) != 0) return de ("Das ist keine electribe-Datei.");
            if (! looksLikePatterns (d, n)) return de ("Diese KORG-Datei enthält keine electribe-Patterns oder sie ist unvollständig.");
            const int at = n == 0x100 + patSize ? 0x100 : allAt; const int count = (int) ((n - (size_t) at) / patSize);
            for (int p = 0; p < count; ++p) if (std::memcmp (d + at + p * patSize, "PTST", 4) != 0) return de ("Die Pattern-Datei ist beschädigt (Pattern ") + juce::String (p + 1) + ").";
            pre.assign (d, d + at); pats.assign (d + at, d + at + (size_t) count * patSize); post.assign (d + at + (size_t) count * patSize, d + n); undoStack.clear(); redoStack.clear(); return {};
        }
        bool hasPatterns() const { return ! pats.empty(); }
        bool isSampler() const { return pre.empty() ? hasBank : readName (pre.data() + 16, 16).containsIgnoreCase ("sampler"); }
        juce::MemoryBlock writePatterns() const { juce::MemoryBlock m; m.append (pre.data(), pre.size()); m.append (pats.data(), pats.size()); m.append (post.data(), post.size()); return m; }
        juce::MemoryBlock writePattern (int p) { juce::MemoryBlock m; m.append (pre.data(), 0x100); m.append (pattern (p), patSize); return m; }
        juce::String importPattern (const juce::MemoryBlock& m, int to)
        {
            const auto* d = (const juce::uint8*) m.getData(); if (m.getSize() != 0x100 + patSize || ! looksLikePatterns (d, m.getSize())) return de ("Das ist kein einzelnes electribe-Pattern (.e2pat / .e2spat).");
            remember (aPattern, to); std::copy (d + 0x100, d + 0x100 + patSize, pattern (to)); return {};
        }
        juce::MemoryBlock writeSamples() const
        {
            Bytes h (headSize, 0); std::memcpy (h.data(), "e2s sample all\x1a", 15); juce::uint32 at = headSize; juce::MemoryBlock m;
            for (int i = 0; i < slotCount; ++i) if (! bank[(size_t) i].empty()) { putLe32 (&h[(size_t) (16 + i * 4)], at); at += (juce::uint32) bank[(size_t) i].size(); }
            m.append (h.data(), h.size()); for (auto& b : bank) if (! b.empty()) m.append (b.data(), b.size()); return m;
        }

        bool isEsx() const override { return false; }
        juce::String deviceId() const override { return isSampler() ? "electribe2_sampler" : "electribe2"; }
        int numPatterns() const override { return (int) (pats.size() / patSize); }
        int patternSize() const override { return patSize; }
        juce::uint8* pattern (int p) override { return pats.data() + (size_t) p * patSize; }
        juce::String patternLabel (int p) const override { return juce::String (p + 1).paddedLeft ('0', 3); }
        int nameLength() const override { return 16; }
        juce::String patternName (int p) override { return readName (pattern (p) + 16, 16); }
        void setPatternName (int p, const juce::String& s) override { writeName (pattern (p) + 16, 16, s, 0); }
        double tempo (int p) override { return le16 (pattern (p) + 34) / 10.0; }
        void setTempo (int p, double bpm) override { putLe16 (pattern (p) + 34, juce::roundToInt (juce::jlimit (20.0, 300.0, bpm) * 10.0)); }
        const std::vector<Field>& patternFields() const override
        {
            static const std::vector<Field> f {
                { "Länge (Takte)", 37, Field::number, 0, 3, 0, 8, 1 }, { "Swing", 36, Field::signedByte, -48, 48 }, { "Raster", 38, Field::choice, 0, 3, 0, 8, 0, { "1/16", "1/32", "1/8 Triole", "1/16 Triole" } }, { "Lautstärke", 42, Field::inverted },
                { "Tonart", 39, Field::choice, 0, 11, 0, 8, 0, { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" } },
                { "Skala", 40, Field::choice, 0, 34, 0, 8, 0, { "Chromatic", "Ionian", "Dorian", "Phrygian", "Lydian", "Mixolydian", "Aeolian", "Locrian", "Harmonic minor", "Melodic minor", "Major Blues", "Minor Blues", "Diminished", "Comb. Dim.", "Major Penta", "Minor Penta", "Raga 1", "Raga 2", "Raga 3", "Arabic", "Spanish", "Gypsy", "Egyptian", "Hawaiian", "Pelog", "Japanese", "Ryukyu", "Chinese", "Bass Line", "Whole Tone", "Minor 3rd", "Major 3rd", "4th Interval", "5th Interval", "Octave" } },
                { "Master FX", 61, Field::choice, 0, 31, 0, 8, 0, { "Mod Delay", "Tape Delay", "High Pass Delay", "Hall Reverb", "Room Reverb", "Wet Reverb", "Looper", "Pitch Looper", "Step Shifter", "Slicer", "Jag Filter", "Grain Shifter", "Vinyl Break", "Seq Reverse", "Seq Doubler", "Odd Stepper", "Even Stepper", "Low Pass Filter", "High Pass Filter", "Band Plus Filter", "Touch Wah", "Tube EQ", "Decimator", "Distortion", "Compressor", "Limiter", "Chorus", "XY Flanger", "LFO Flanger", "XY Phaser", "LFO Phaser", "Auto Pan" } },
                { "MFX X", 62 }, { "MFX Y", 63 }, { "MFX halten", 65, Field::flag, 0, 1 }, { "13/14 im Wechsel", 68, Field::flag, 0, 1 }, { "15/16 im Wechsel", 69, Field::flag, 0, 1 } };
            return f;
        }
        int numSteps (int p) override { return (juce::jlimit (0, 3, (int) pattern (p)[37]) + 1) * 16; }
        int maxSteps() const override { return 64; }
        juce::String partName (int k) const override { return "Part " + juce::String (k + 1); }
        PartKind partKind (int) const override { return PartKind::keys; }
        int partOffset (int k) const override { return 2048 + k * 816; }
        const std::vector<Field>& partFields (int) const override
        {
            static const auto make = [] (bool sampler)
            {
                Field filter { "Filter", 12, Field::choice, 0, 16, 0, 8, 0, { "Aus", "electribe LPF", "MS20 LPF", "MG LPF", "P5 LPF", "OB LPF", "Acid LPF", "electribe HPF", "MS20 HPF", "P5 HPF", "OB HPF", "Acid HPF", "electribe BPF", "MS20 BPF", "P5 BPF", "OB BPF", "Acid BPF" } };
                if (sampler) { filter.names = { "Aus", "LPF", "HPF", "BPF" }; filter.values = { 0, 1, 7, 12 }; }
                return std::vector<Field> { { "Lautstärke", 24 }, { "Tonhöhe", 36, Field::signedByte, -63, 63 }, { "Panorama", 25, Field::signedByte, -63, 63 }, { "Glide", 37 }, { "Osc Edit", 11 }, { "Attack", 20 }, { "Decay/Release", 21 }, { "Amp EG", 26, Field::flag, 0, 1 },
                    filter, { "Cutoff", 13 }, { "Resonanz", 14 }, { "EG-Stärke", 15, Field::signedByte, -63, 63 }, { "Mod-Typ", 16, Field::number, 0, 71, 0, 8, 1 }, { "Mod-Tempo", 17 }, { "Mod-Stärke", 18 },
                    { "Insert FX", 32, Field::flag, 0, 1 }, { "IFX-Typ", 33, Field::choice, 0, 37, 0, 8, 0, { "Punch", "Overdrive", "Distortion", "Decimator", "Bit Crusher", "Ring Modulator", "Sustainer", "Limiter", "Low EQ", "Mid EQ", "High EQ", "Radio EQ", "Exciter", "Low Pass Filter", "High Pass Filter", "Band Plus Filter", "Talk Filter", "Delay 1/4", "Delay 3/16", "Delay 1/8", "Delay 1/16", "Roller 1/32", "One Delay", "Short Delay", "Ring Delay 1", "Ring Delay 2", "Chorus", "Flanger LFO", "Flanger +", "Flanger -", "Phaser LFO 1", "Phaser LFO 2", "Phaser Manual", "Tremolo", "Off Beater", "Pumper", "Repeater", "Slicer" } }, { "IFX Edit", 34 },
                    { "MFX senden", 27, Field::flag, 0, 1 }, { "Stumm", 1, Field::flag, 0, 1 }, { "Letzter Step", 0, Field::number, 0, 15, 0, 8 }, { "Stimmen", 2, Field::choice, 0, 3, 0, 8, 0, { "Mono 1", "Mono 2", "Poly 1", "Poly 2" } }, { "Groove", 28, Field::number, 0, 24, 0, 8, 1 }, { "Groove-Stärke", 29 }, { "Motion", 3, Field::choice, 0, 2, 0, 8, 0, { "Aus", "Smooth", "Trig Hold" } } };
            };
            static const auto synth = make (false), sampler = make (true); return isSampler() ? sampler : synth;
        }
        const std::vector<Field>& stepFields (int) const override { static const std::vector<Field> f { { "Note", 4, Field::number, 0, 128 }, { "Note 2", 5, Field::number, 0, 128 }, { "Note 3", 6, Field::number, 0, 128 }, { "Note 4", 7, Field::number, 0, 128 }, { "Länge", 1, Field::number, 0, 127 }, { "Anschlag", 2, Field::number, 1, 127 } }; return f; }
        juce::uint8* stepBase (int p, int k, int s) override { return pattern (p) + partOffset (k) + 48 + s * 12; }
        bool step (int p, int k, int s) override { return stepBase (p, k, s)[0] != 0; }
        void setStep (int p, int k, int s, bool on) override
        {
            auto* q = stepBase (p, k, s); q[0] = q[3] = (juce::uint8) (on ? 1 : 0);
            if (on && q[4] == 0 && q[5] == 0 && q[6] == 0 && q[7] == 0) q[4] = 61;                 // leerer Step: C4, wie am Geraet
            if (on && q[2] == 0) q[2] = 96;
        }
        juce::String stepText (int p, int k, int s) override { auto* q = stepBase (p, k, s); return q[0] && q[4] ? noteName (q[4] - 1) : juce::String(); }
        bool hasSound (int) const override { return true; }
        int sound (int p, int k) override { return le16 (pattern (p) + partOffset (k) + 8); }
        void setSound (int p, int k, int i) override { putLe16 (pattern (p) + partOffset (k) + 8, juce::jlimit (0, slotCount - 1, i)); }
        juce::String soundName (int i) const override
        {
            auto n = juce::String (i + 1).paddedLeft ('0', 3); if (! juce::isPositiveAndBelow (i, slotCount)) return n;
            if (auto s = sampleInfo (i); s.used) return n + "  " + s.name;
            if (isSampler()) return n + (i < 16 ? de ("  Wellenform") : i < 18 ? de ("  Audio In") : i < firstUser ? de ("  Werksklang") : hasBank ? de ("  (leer)") : de ("  Eigenes Sample"));
            return n + de ("  Klang");
        }
        int firstSample() const override { return 18; }

        bool hasSamples() const override { return hasBank; }
        int numSampleSlots() const override { return slotCount; }
        int sampleNameLength() const override { return 16; }
        double maxRate() const override { return 48000.0; }
        SampleInfo sampleInfo (int i) const override
        {
            SampleInfo r; if (! juce::isPositiveAndBelow (i, slotCount)) return r; auto& b = bank[(size_t) i]; if (b.empty()) return r; const auto c = chunks (b); r.used = true; r.name = readName (&b[c.esli + 2], 16);
            r.channels = le16 (&b[c.fmt + 2]); r.rate = le32 (&b[c.fmt + 4]); if (r.rate < 1000 || r.rate > 192000) r.rate = 48000; r.frames = (int) (c.dataSize / (juce::uint32) juce::jmax (1, r.channels * 2)); return r;
        }
        void setSampleName (int i, const juce::String& s) override { auto& b = bank[(size_t) i]; if (! b.empty()) writeName (&b[chunks (b).esli + 2], 16, s, 0); }
        bool readSample (int i, juce::AudioBuffer<float>& o) const override
        {
            auto in = sampleInfo (i); if (! in.used || in.channels < 1 || in.channels > 2) return false; auto& b = bank[(size_t) i]; const auto* q = &b[chunks (b).data]; o.setSize (in.channels, in.frames);
            for (int c = 0; c < in.channels; ++c) for (int n = 0; n < in.frames; ++n) o.setSample (c, n, (float) (juce::int16) le16 (q + (n * in.channels + c) * 2) / 32768.0f); return true;
        }
        juce::String writeSample (int i, const juce::AudioBuffer<float>& s, double rate, const juce::String& name) override
        {
            const int ch = s.getNumChannels(), n = s.getNumSamples(); const juce::int64 size = (juce::int64) n * ch * 2, old = bank[(size_t) i].empty() ? 0 : chunks (bank[(size_t) i]).dataSize;
            if (i < 18) return de ("Die Plätze 1 bis 18 gehören den eingebauten Wellenformen.");
            if (memoryUsed() - old + size > maxPcm) return de ("Kein Platz mehr im Sample-Speicher (25 MB).");
            Bytes b (12 + 24 + 8 + (size_t) size + 8 + 1180, 0); std::memcpy (&b[0], "RIFF", 4); putLe32 (&b[4], (juce::uint32) b.size() - 8); std::memcpy (&b[8], "WAVEfmt ", 8); putLe32 (&b[16], 16); const auto sr = (juce::uint32) juce::roundToInt (rate);
            putLe16 (&b[20], 1); putLe16 (&b[22], ch); putLe32 (&b[24], sr); putLe32 (&b[28], sr * (juce::uint32) ch * 2); putLe16 (&b[32], ch * 2); putLe16 (&b[34], 16); std::memcpy (&b[36], "data", 4); putLe32 (&b[40], (juce::uint32) size);
            for (int k = 0; k < n; ++k) for (int c = 0; c < ch; ++c) putLe16 (&b[(size_t) (44 + (k * ch + c) * 2)], pcm16 (s.getSample (c, k)));
            auto* k = &b[44 + (size_t) size]; std::memcpy (k, "korg", 4); putLe32 (k + 4, 1180); std::memcpy (k + 8, "esli", 4); putLe32 (k + 12, 1172); auto* e = k + 16;
            putLe16 (e, i); writeName (e + 2, 16, name, 0); putLe16 (e + 0x12, 17); putLe16 (e + 0x14, i + 50); e[0x19] = 0x7f; e[0x1b] = 1;                       // Kategorie "User"
            putLe16 (e + 0x22, juce::roundToInt (15360.0 + 3072.0 * std::log2 (48000.0 / rate))); putLe16 (e + 0x24, 0xffff);                                  // Abspiel-Periode, volle Lautstaerke
            const auto end = (juce::uint32) (size - ch * 2); putLe32 (e + 0x2c, end); putLe32 (e + 0x30, end); e[0x34] = 1; putLe32 (e + 0x3c, (juce::uint32) size); e[0x40] = 1; e[0x41] = (juce::uint8) (ch == 2);
            const juce::uint8 fix[5] { 0x01, 0xb0, 0x04, 0, 0 }; std::copy (fix, fix + 5, e + 0x43); putLe32 (e + 0x48, sr); putLe16 (e + 0x4e, i); bank[(size_t) i] = std::move (b); hasBank = true; return {};
        }
        void clearSample (int i) override { bank[(size_t) i].clear(); }
        bool sliced (int i) const { auto& b = bank[(size_t) i]; if (b.empty()) return false; const auto* e = &b[chunks (b).esli]; for (int k = 0x50; k < 0x494; ++k) if (e[k] != 0) return true; return false; }
        juce::uint64 contentKey (int i) const override
        {
            auto b = bank[(size_t) i]; if (b.empty()) return 0; auto* e = &b[chunks (b).esli]; std::fill (e, e + 18, (juce::uint8) 0); for (int k : { 0x14, 0x15, 0x4e, 0x4f }) e[k] = 0; return hashBytes (b.data(), b.size());
        }
        bool lengthMatters (int i) const override { auto& b = bank[(size_t) i]; return ! b.empty() && (b[chunks (b).esli + 0x34] == 0 || sliced (i)); }
        bool canResample (int i) const override { return ! sliced (i); }
        int playedFrames (int i) const override { auto in = sampleInfo (i); auto& b = bank[(size_t) i]; if (b.empty()) return 0; const auto end = le32 (&b[chunks (b).esli + 0x30]) / (juce::uint32) (in.channels * 2); return end > 0 && (int) end < in.frames ? (int) end + 1 : in.frames; }
        juce::int64 bytesFor (int channels, int frames) const override { return (juce::int64) channels * frames * 2; }
        void replaceAudio (int i, const juce::AudioBuffer<float>& a, double newRate, int cut) override
        {
            auto& b = bank[(size_t) i]; const auto c = chunks (b); const auto in = sampleInfo (i); const double f = newRate / in.rate; const int ch = a.getNumChannels(), n = a.getNumSamples(), size = n * ch * 2;
            Bytes o (b.begin(), b.begin() + (long) c.data); o.resize (c.data + (size_t) size); for (int k = 0; k < n; ++k) for (int x = 0; x < ch; ++x) putLe16 (&o[c.data + (size_t) ((k * ch + x) * 2)], exact16 (a.getSample (x, k)));
            o.insert (o.end(), b.begin() + (long) (c.data + c.dataSize + (c.dataSize & 1)), b.end()); putLe32 (&o[c.data - 4], (juce::uint32) size); putLe32 (&o[4], (juce::uint32) o.size() - 8);
            const auto sr = (juce::uint32) juce::roundToInt (newRate); putLe16 (&o[c.fmt + 2], ch); putLe32 (&o[c.fmt + 4], sr); putLe32 (&o[c.fmt + 8], sr * (juce::uint32) ch * 2); putLe16 (&o[c.fmt + 12], ch * 2);
            auto* e = &o[chunks (o).esli]; for (int k : { 0x28, 0x2c, 0x30 }) { const double frame = (double) (le32 (e + k) / (juce::uint32) (in.channels * 2)); putLe32 (e + k, (juce::uint32) (juce::jlimit (0, n - 1, juce::roundToInt ((frame - cut) * f)) * ch * 2)); }
            if (std::abs (newRate - in.rate) > 0.5) putLe16 (e + 0x22, juce::roundToInt (le16 (e + 0x22) - 3072.0 * std::log2 (f)));
            putLe32 (e + 0x3c, (juce::uint32) size); e[0x41] = (juce::uint8) (ch == 2); putLe32 (e + 0x48, sr); b = std::move (o);
        }
        juce::int64 memoryUsed() const override { juce::int64 n = 0; for (auto& b : bank) if (! b.empty()) n += chunks (b).dataSize; return n; }
        juce::int64 memoryTotal() const override { return maxPcm; }
        const std::vector<Field>& sampleFields() const override
        {
            static const std::vector<Field> f { { "Kategorie", 0x12, Field::choice, 0, 17, 0, 8, 0, { "Analog", "Audio In", "Kick", "Snare", "Clap", "HiHat", "Cymbal", "Hits", "Shots", "Voice", "SE", "FX", "Tom", "Perc.", "Phrase", "Loop", "PCM", "User" } },
                { "Schleife", 0x34, Field::choice, 0, 1, 0, 8, 0, { "An", "Aus" } }, { "+12 dB", 0x42, Field::flag, 0, 1 }, { "Stimmung", 0x4d, Field::signedByte, -99, 99 } }; return f;
        }
        juce::uint8* sampleHead (int i) override { auto& b = bank[(size_t) i]; return &b[chunks (b).esli]; }
        Bytes sampleState (int i) const override { return bank[(size_t) i]; }
        void setSampleState (int i, const Bytes& b) override { auto& t = bank[(size_t) i]; t = b; if (! t.empty()) { auto* e = &t[chunks (t).esli]; putLe16 (e, i); putLe16 (e + 0x14, i + 50); putLe16 (e + 0x4e, i); } }
        std::vector<Problem> check() override
        {
            std::vector<Problem> r; if (memoryUsed() > maxPcm) r.push_back ({ true, de ("Die Samples passen nicht in den Speicher des electribe sampler.") });
            juce::StringArray where; int n = 0;
            for (int p = 0; p < numPatterns(); ++p)
            {
                const int t = le16 (pattern (p) + 34); if (t < 200 || t > 3000) r.push_back ({ true, de ("Pattern ") + patternLabel (p) + de (": Tempo außerhalb von 20 bis 300.") });
                if (pattern (p)[37] > 3) r.push_back ({ true, de ("Pattern ") + patternLabel (p) + de (": ungültige Länge.") });
                bool hit = false; if (hasBank) for (int k = 0; k < 16 && ! hit; ++k) { const int i = sound (p, k); if (i < firstUser || sampleInfo (i).used) continue; for (int s = 0; s < numSteps (p); ++s) if (step (p, k, s)) { hit = true; break; } }
                if (hit) { ++n; if (where.size() < 8) where.add (patternLabel (p)); }
            }
            if (n > 0) r.push_back ({ false, juce::String (n) + de (" Pattern(s) spielen einen leeren Sample-Platz: ") + where.joinIntoString (", ") + (n > where.size() ? u8 (" …") : juce::String()) });
            if (! hasPatterns()) r.push_back ({ false, de ("Dieses Projekt enthält nur Samples. Patterns kannst du über „Hinzufügen“ dazuladen.") });
            else if (! hasBank && isSampler()) r.push_back ({ false, de ("Dieses Projekt enthält nur Patterns. Die Samplebank (e2sSample.all) kannst du über „Hinzufügen“ dazuladen.") });
            return r;
        }
    private:
        struct Chunks { size_t fmt = 0, data = 0, esli = 0; juce::uint32 dataSize = 0; bool ok() const { return fmt && data && esli; } };
        static Chunks chunks (const Bytes& b)
        {
            Chunks c;
            for (size_t q = 12; q + 8 <= b.size();)
            {
                const auto n = le32 (&b[q + 4]); if (q + 8 + (size_t) n > b.size()) break;
                if (std::memcmp (&b[q], "fmt ", 4) == 0 && n >= 16) c.fmt = q + 8; else if (std::memcmp (&b[q], "data", 4) == 0) { c.data = q + 8; c.dataSize = n; }
                else if (std::memcmp (&b[q], "korg", 4) == 0 && n >= 1180 && std::memcmp (&b[q + 8], "esli", 4) == 0) c.esli = q + 16;
                q += 8 + (size_t) n + (n & 1);
            }
            return c;
        }
        juce::String loadSamples (const juce::uint8* d, size_t n)
        {
            decltype (bank) fresh;
            for (int i = 0; i < slotCount; ++i)
            {
                const size_t at = le32 (d + 16 + i * 4); if (at == 0) continue;
                const auto bad = de ("Die Samplebank ist beschädigt (Platz ") + juce::String (i + 1) + ").";
                if (at < headSize || at + 12 > n || std::memcmp (d + at, "RIFF", 4) != 0) return bad;
                const size_t len = (size_t) le32 (d + at + 4) + 8; if (at + len > n) return bad;
                fresh[(size_t) i].assign (d + at, d + at + len); const auto c = chunks (fresh[(size_t) i]); if (! c.ok()) return bad;
                if (le16 (&fresh[(size_t) i][c.fmt]) != 1 || le16 (&fresh[(size_t) i][c.fmt + 14]) != 16) return bad;
            }
            bank = std::move (fresh); hasBank = true; undoStack.clear(); redoStack.clear(); return {};
        }
        Bytes pre, pats, post; std::array<Bytes, slotCount> bank; bool hasBank = false;
    };
}
