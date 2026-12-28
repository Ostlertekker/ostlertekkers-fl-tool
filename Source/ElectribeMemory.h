#pragma once
#include <JuceHeader.h>
#include <map>
#include <set>
#include "ElectribeFile.h"

// Memory X: Speicher der Electribes besser ausnutzen. Nur Rechnen, keine Oberflaeche.
// Grundsatz: Es wird immer auf einer Kopie gearbeitet. Der physische Speicher des Geraets bleibt gleich gross - es passt nur mehr hinein.
// Als Abtastraten kommen nur 32000 und 22050 Hz in Frage: Beide stehen so in echten ESX-1-Dateien.
namespace TribeMem
{
    using Tribe::Document;

    // ---------------------------------------------------------------- Abtastrate wandeln: gefensterter Sinc, 80 Nulldurchgaenge
    inline juce::AudioBuffer<float> resample (const juce::AudioBuffer<float>& in, double from, double to)
    {
        if (std::abs (from - to) < 0.5 || from < 1000 || to < 1000 || from > 192000 || to > 192000 || in.getNumSamples() < 2) return in;
        const int n = in.getNumSamples(), m = juce::jmax (2, juce::roundToInt (n * to / from)), ch = in.getNumChannels(); juce::AudioBuffer<float> out (ch, m);
        const double fc = juce::jmin (1.0, to / from) * 0.965; const int half = (int) std::ceil (40.0 / fc), fine = 256; std::vector<float> h ((size_t) (half * fine + 2), 0.0f);
        auto bessel = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
        const double beta = 9.0, i0 = bessel (beta), pi = juce::MathConstants<double>::pi;
        for (int k = 0; k <= half * fine; ++k) { const double x = (double) k / fine, w = x / half, a = pi * fc * x; h[(size_t) k] = (float) (fc * (k == 0 ? 1.0 : std::sin (a) / a) * bessel (beta * std::sqrt (juce::jmax (0.0, 1.0 - w * w))) / i0); }
        for (int c = 0; c < ch; ++c)
        {
            const auto* r = in.getReadPointer (c); auto* w = out.getWritePointer (c);
            for (int k = 0; k < m; ++k)
            {
                const double pos = (double) k * from / to; const int a = juce::jmax (0, (int) std::ceil (pos - half)), b = juce::jmin (n - 1, (int) std::floor (pos + half)); double s = 0;
                for (int j = a; j <= b; ++j) { const double d = std::abs (pos - j) * fine; const int q = (int) d; const float f = (float) (d - q); s += r[j] * (h[(size_t) q] + (h[(size_t) q + 1] - h[(size_t) q]) * f); }
                w[k] = (float) s;
            }
        }
        return out;
    }

    // ---------------------------------------------------------------- Einstellungen
    enum Rate { rateKeep, rateCareful, rateStrong };
    struct Options { bool unused = true, tail = true, front = false, twins = true, mono = false; int rate = rateKeep; };
    enum Preset { quality, balanced, maximum, custom };
    inline Options preset (int p) { Options o; if (p == balanced) o.rate = rateCareful; if (p == maximum) { o.rate = rateStrong; o.mono = true; } return o; }

    // ---------------------------------------------------------------- einmal messen, danach sind alle Vorschauen sofort da
    struct Fact
    {
        Tribe::SampleInfo info; juce::int64 bytes = 0; juce::uint64 key = 0; int first = 0, last = 0, lastLoud = 0; bool fixed = false, resample = true, used = true, sameSides = false, hollow = false;
        double loss32 = 0, loss22 = 0;                                          // hoerbarer Anteil, der wegfaellt (dB, gehoerrichtig bewertet)
    };
    struct Facts { std::map<int, Fact> samples; bool knowsUse = false; juce::int64 used = 0, total = 1; };

    inline int firstSlot (const Document& d) { return d.isEsx() ? 0 : Tribe::E2::firstUser; }
    // Gehoerkurve A als Leistung
    inline double weight (double f) { f = juce::jmax (1.0, f); const double q = f * f, r = 148693636.0 * q * q / ((q + 424.36) * std::sqrt ((q + 11599.29) * (q + 544496.41)) * (q + 148693636.0)); return r * r; }
    inline double lossAbove (const juce::AudioBuffer<float>& b, double rate, std::initializer_list<double> edges, double* out)
    {
        static juce::dsp::FFT fft (11); const int N = 2048, n = b.getNumSamples(); std::vector<double> p ((size_t) N / 2 + 1, 0.0); std::vector<float> x ((size_t) N * 2);
        for (int c = 0; c < b.getNumChannels(); ++c) for (int at = 0; at == 0 || at < n - N / 2; at += N / 2)
        {
            std::fill (x.begin(), x.end(), 0.0f); for (int k = 0; k < N && at + k < n; ++k) x[(size_t) k] = b.getSample (c, at + k) * (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * k / N));
            fft.performFrequencyOnlyForwardTransform (x.data(), true); for (int k = 0; k <= N / 2; ++k) p[(size_t) k] += (double) x[(size_t) k] * x[(size_t) k];
        }
        double all = 1.0e-12; std::vector<double> top (edges.size(), 0.0); for (int k = 0; k <= N / 2; ++k) { const double f = k * rate / N, v = p[(size_t) k] * weight (f); all += v; size_t e = 0; for (double x2 : edges) { if (f > x2) top[e] += v; ++e; } }
        for (size_t e = 0; e < top.size(); ++e) out[e] = 10.0 * std::log10 (top[e] / all + 1.0e-9); return all;
    }
    inline Facts measure (Document& d)
    {
        Facts r; r.used = d.memoryUsed(); r.total = d.memoryTotal(); r.knowsUse = d.isEsx() || d.numPatterns() > 1; std::set<int> used, timed;
        for (int p = 0; p < d.numPatterns(); ++p) for (int k = 0; k < d.numParts(); ++k) if (d.hasSound (k)) { const int s = d.sound (p, k); used.insert (s); if (d.isEsx() && k >= 11) timed.insert (s); }      // Stretch- und Slice-Parts: Laenge zaehlt
        for (int i = firstSlot (d); d.hasSamples() && i < d.numSampleSlots(); ++i)
        {
            Fact f; f.info = d.sampleInfo (i); if (! f.info.used) continue; juce::AudioBuffer<float> b; if (! d.readSample (i, b) || b.getNumSamples() < 2) continue;
            f.bytes = d.bytesFor (f.info.channels, f.info.frames); f.key = d.contentKey (i); f.fixed = d.lengthMatters (i) || timed.count (i) > 0; f.resample = d.canResample (i); f.used = used.count (i) > 0;
            const int n = d.playedFrames (i), ch = b.getNumChannels(); auto level = [&] (int k) { float v = std::abs (b.getSample (0, k)); if (ch > 1) v = juce::jmax (v, std::abs (b.getSample (1, k))); return v; };
            f.last = f.lastLoud = 0; for (int k = n; --k >= 0;) { const float v = level (k); if (v > 8.5f / 32768.0f) f.last = juce::jmax (f.last, k + 1); if (v > 0.001f) { f.lastLoud = k + 1; break; } } f.first = 0; while (f.first < n && level (f.first) <= 0.001f) ++f.first; if (f.first >= n) f.first = 0;
            if (ch > 1) { double a = 0, c = 0, m = 0; bool same = true; for (int k = 0; k < b.getNumSamples(); ++k) { const float x = b.getSample (0, k), y = b.getSample (1, k); same = same && juce::exactlyEqual (x, y); a += x * x; c += y * y; m += 0.25 * (x + y) * (x + y); } f.sameSides = same; f.hollow = m < 0.35 * juce::jmax (a, c); }     // Summe loescht sich aus -> spaeter die lautere Seite nehmen
            double l[2] { 0, 0 }; lossAbove (b, f.info.rate, { 32000 * 0.45, 22050 * 0.45 }, l); f.loss32 = l[0]; f.loss22 = l[1]; r.samples[i] = std::move (f);
        }
        return r;
    }

    // ---------------------------------------------------------------- Plan: was passiert mit jedem Sample
    struct Row
    {
        enum Act { keep, remove, twin, change }; int slot = 0, act = keep, same = -1, cut = 0, end = 0, frames = 0; double rate = 0, loss = -99; bool mono = false, fade = false, exempt = false; juce::int64 before = 0, after = 0;
        juce::int64 saved() const { return before - after; }
    };
    struct Plan { std::vector<Row> rows; juce::int64 before = 0, after = 0; int touched = 0, removed = 0; };

    inline Plan makePlan (const Document& d, const Facts& f, const Options& o, const std::set<int>& exempt = {})
    {
        Plan p; std::map<juce::uint64, int> seen; int freeMono = 0; if (d.isEsx()) for (int i = 0; i < 256; ++i) freeMono += ! d.sampleInfo (i).used;
        // Freie Mono-Plaetze durch wegfallende Samples mitzaehlen
        if (d.isEsx() && o.unused && f.knowsUse) for (auto& [i, s] : f.samples) if (i < 256 && ! s.used && exempt.count (i) == 0) ++freeMono;
        for (auto& [i, s] : f.samples)
        {
            Row r; r.slot = i; r.before = r.after = s.bytes; r.end = r.frames = s.info.frames; r.rate = s.info.rate; r.exempt = exempt.count (i) > 0;
            if (! r.exempt && o.unused && f.knowsUse && ! s.used) { r.act = Row::remove; r.after = 0; }
            else if (! r.exempt && o.twins && f.knowsUse && seen.count (s.key) > 0) { r.act = Row::twin; r.same = seen[s.key]; r.after = 0; }
            else
            {
                seen.emplace (s.key, i);
                if (! r.exempt)
                {
                    int ch = s.info.channels; if (ch == 2 && (o.mono || s.sameSides) && (! d.isEsx() || freeMono > 0)) { ch = 1; r.mono = true; if (d.isEsx()) --freeMono; }
                    if (! s.fixed && o.tail) { const bool strong = o.rate == rateStrong; const int last = strong ? s.lastLoud : s.last, rest = (int) (s.info.rate * 0.005), end = juce::jlimit (juce::jmin (64, s.info.frames), s.info.frames, last + rest); if (s.info.frames - end > rest) { r.end = end; r.fade = strong; } }
                    if (! s.fixed && o.front && s.first > (int) (s.info.rate * 0.002)) r.cut = juce::jmin (s.first - (int) (s.info.rate * 0.001), r.end - 64);
                    if (r.cut < 0) r.cut = 0;
                    if (s.resample && o.rate != rateKeep)
                    {
                        const double limit22 = o.rate == rateStrong ? -20.0 : -40.0, limit32 = o.rate == rateStrong ? 1.0 : -40.0;
                        if (s.info.rate > 22051 && s.loss22 < limit22) { r.rate = 22050; r.loss = s.loss22; } else if (s.info.rate > 32001 && s.loss32 < limit32) { r.rate = 32000; r.loss = s.loss32; }
                    }
                    r.frames = std::abs (r.rate - s.info.rate) < 0.5 ? r.end - r.cut : juce::jmax (2, juce::roundToInt ((r.end - r.cut) * r.rate / s.info.rate)); r.after = d.bytesFor (ch, r.frames);
                    if (r.after < r.before || r.cut > 0) r.act = Row::change; else { r.after = r.before; r.mono = false; r.cut = 0; r.end = r.frames = s.info.frames; r.rate = s.info.rate; r.loss = -99; }
                }
            }
            p.touched += r.act != Row::keep; p.removed += r.act == Row::remove || r.act == Row::twin; p.after -= r.saved(); p.rows.push_back (r);
        }
        p.before = f.used; p.after += f.used; return p;
    }

    // Das fertige Sample - auch fuer den Vorher/Nachher-Vergleich
    inline bool render (const Document& d, const Facts& f, const Row& r, juce::AudioBuffer<float>& out)
    {
        juce::AudioBuffer<float> b; if (! d.readSample (r.slot, b)) return false; if (r.act != Row::change) { out = b; return true; } auto it = f.samples.find (r.slot); if (it == f.samples.end()) return false; auto& s = it->second;
        juce::AudioBuffer<float> c (b.getNumChannels(), r.end - r.cut); for (int k = 0; k < c.getNumChannels(); ++k) c.copyFrom (k, 0, b, k, r.cut, c.getNumSamples());
        if (r.mono)
        {
            if (s.sameSides || s.hollow) { const int side = ! s.sameSides && c.getRMSLevel (1, 0, c.getNumSamples()) > c.getRMSLevel (0, 0, c.getNumSamples()) ? 1 : 0; juce::AudioBuffer<float> m (1, c.getNumSamples()); m.copyFrom (0, 0, c, side, 0, c.getNumSamples()); c = std::move (m); }
            else c = Tribe::toMono (c);
        }
        const int n = c.getNumSamples(), fade = juce::jmin (n / 4, (int) (s.info.rate * 0.004)); if (r.fade && fade > 1) c.applyGainRamp (n - fade, fade, 1.0f, 0.0f); if (r.cut > 0) c.applyGainRamp (0, juce::jmin (n / 4, (int) (s.info.rate * 0.0008)) + 1, 0.0f, 1.0f);
        out = resample (c, s.info.rate, r.rate); return true;
    }

    inline std::unique_ptr<Document> clone (Document& d, juce::String& error)
    {
        if (auto* e = dynamic_cast<Tribe::Esx*> (&d)) return Tribe::Esx::read (e->write(), error);
        auto* t = dynamic_cast<Tribe::E2*> (&d); auto c = std::make_unique<Tribe::E2>(); if (t->hasPatterns()) error = c->load (t->writePatterns()); if (error.isEmpty() && t->hasSamples()) error = c->load (t->writeSamples()); if (error.isNotEmpty()) return {}; return c;
    }
    using Moves = std::map<int, int>;                                            // alter Platz -> neuer Platz
    inline void repoint (Document& d, const Moves& m) { for (int p = 0; p < d.numPatterns(); ++p) for (int k = 0; k < d.numParts(); ++k) if (d.hasSound (k)) if (auto it = m.find (d.sound (p, k)); it != m.end()) d.setSound (p, k, it->second); }

    // Kopf eines ESX-Samples (nur lesen). Beide Arten gleich ausgerichtet: ab 28 Rate, 32 Stimmung, 34 +12 dB, 36 Stretch
    inline Tribe::Bytes headOf (const Document& d, int slot) { auto s = d.sampleState (slot); const int at = 28 + (slot >= 256 ? 4 : 0); return Tribe::Bytes (s.begin() + at, s.begin() + at + 40); }
    // Sind Start, Ende, Stimmung, +12 dB und Stretch nach dem Umbau noch dieselben (umgerechnet auf Schnitt und Rate)?
    inline bool sameSettings (const Document& before, const Document& after, const Row& r, int now)
    {
        const auto a = headOf (before, r.slot), b = headOf (after, now); const double f = after.sampleInfo (now).rate / before.sampleInfo (r.slot).rate; const bool stA = r.slot >= 256, stB = now >= 256;
        if (a[34] != b[34] || a[36] != b[36] || std::abs (Tribe::Esx::tuneAt (&b[32]) - Tribe::Esx::tuneAt (&a[32]) - (std::abs (f - 1.0) < 1.0e-4 ? 0.0 : 12.0 * std::log2 (f))) > 0.03) return false;
        for (int k : { 0, 4 }) { const double want = juce::jlimit (0.0, r.frames - 1.0, ((double) Tribe::be32 (&a[(size_t) (k + (stA ? 20 : 16))]) - r.cut) * f); if (std::abs (want - (double) Tribe::be32 (&b[(size_t) (k + (stB ? 20 : 16))])) > 1.5) return false; }
        return true;
    }
    inline juce::String apply (Document& d, const Facts& f, const Plan& plan, Moves& moves)
    {
        for (auto& r : plan.rows) { if (r.act == Row::twin) moves[r.slot] = r.same; if (r.act == Row::remove || r.act == Row::twin) d.clearSample (r.slot); }
        for (auto& r : plan.rows)
        {
            if (r.act != Row::change) continue; juce::AudioBuffer<float> b; if (! render (d, f, r, b)) return de ("Ein Sample konnte nicht gelesen werden.");
            if (r.mono && d.isEsx())
            {
                int to = -1; for (int i = 0; i < 256 && to < 0; ++i) if (! d.sampleInfo (i).used) to = i; if (to < 0) return de ("Kein freier Mono-Platz mehr.");
                const auto in = d.sampleInfo (r.slot); const auto old = headOf (d, r.slot); d.clearSample (r.slot); if (auto e = d.writeSample (to, b, in.rate, in.name); e.isNotEmpty()) return e;
                // Einstellungen mitnehmen: Start, Ende (Mono: Schleife = Ende heisst keine), Stimmung, +12 dB, Stretch. replaceAudio rechnet sie auf Schnitt und Rate um
                auto* h = d.sampleHead (to); std::copy (old.begin() + 20, old.begin() + 28, h + 16); std::copy (old.begin() + 24, old.begin() + 28, h + 24); std::copy (old.begin() + 32, old.begin() + 37, h + 32);
                d.replaceAudio (to, b, r.rate, r.cut); moves[r.slot] = to;
            }
            else d.replaceAudio (r.slot, b, r.rate, r.cut);
        }
        for (auto& r : plan.rows) if (r.act == Row::twin) if (auto it = moves.find (r.same); it != moves.end()) moves[r.slot] = it->second;       // doppeltes Sample, dessen Vorbild auch umzog
        repoint (d, moves); return {};
    }
    // Nach dem Schreiben: stimmt wirklich alles?
    inline juce::String verify (Document& before, Document& after, const Plan& plan, const Moves& moves)
    {
        const auto bad = de ("Kontrolle fehlgeschlagen: "); if (before.numPatterns() != after.numPatterns()) return bad + "Patterns";
        for (int p = 0; p < before.numPatterns(); ++p)
        {
            Tribe::Bytes keep (before.pattern (p), before.pattern (p) + before.patternSize());
            for (int k = 0; k < before.numParts(); ++k) if (before.hasSound (k)) if (auto it = moves.find (before.sound (p, k)); it != moves.end()) before.setSound (p, k, it->second);
            const bool same = std::equal (before.pattern (p), before.pattern (p) + before.patternSize(), after.pattern (p)); std::copy (keep.begin(), keep.end(), before.pattern (p)); if (! same) return bad + "Pattern " + before.patternLabel (p);
        }
        for (int s = 0; s < before.numSongs(); ++s) if (! std::equal (before.song (s), before.song (s) + 528, after.song (s))) return bad + "Song " + juce::String (s + 1);
        for (auto& r : plan.rows)
        {
            const auto it = moves.find (r.slot); const auto a = after.sampleInfo (it != moves.end() ? it->second : r.slot); const auto name = before.soundName (r.slot);
            if (r.act == Row::keep && after.contentKey (r.slot) != before.contentKey (r.slot)) return bad + name; if (r.act != Row::remove && ! a.used) return bad + name;
            if (r.act == Row::change && (a.frames != r.frames || std::abs (a.rate - r.rate) > 1.0)) return bad + name;
            if (r.act == Row::change && before.isEsx() && ! sameSettings (before, after, r, it != moves.end() ? it->second : r.slot)) return bad + name;
        }
        if (after.memoryUsed() != plan.after) return bad + de ("Speichergröße"); for (auto& e : after.check()) if (e.error) return bad + e.text; return {};
    }

    // ---------------------------------------------------------------- Sample-Bank (ESX-1): mehrere Samples hintereinander, jedes als eigener Slice
    struct Bank { juce::AudioBuffer<float> audio; double rate = 44100; std::vector<std::pair<int, int>> slices; int steps = 0; };
    inline juce::String makeBank (const Document& d, const std::vector<int>& slots, Bank& out)
    {
        if (! d.isEsx()) return de ("Sample-Banks gibt es nur für die ESX-1."); if (slots.size() < 2) return de ("Wähle mindestens zwei Samples aus."); if (slots.size() > 64) return de ("Höchstens 64 Samples pro Bank.");
        std::vector<juce::AudioBuffer<float>> parts; out = {}; double rate = 0; for (int s : slots) { auto i = d.sampleInfo (s); if (! i.used) return de ("Ein Sample konnte nicht gelesen werden."); rate = juce::jmax (rate, juce::jmin (44100.0, i.rate)); } int total = 0; const int gap = 256;      // so viel Luft laesst auch das Geraet
        for (int s : slots) { juce::AudioBuffer<float> b; d.readSample (s, b); const auto i = d.sampleInfo (s); b.setSize (b.getNumChannels(), juce::jmax (2, d.playedFrames (s)), true); if (b.getNumChannels() > 1) b = Tribe::toMono (b); b = resample (b, i.rate, rate); out.slices.push_back ({ total, b.getNumSamples() }); total += b.getNumSamples() + gap; parts.push_back (std::move (b)); }
        out.audio.setSize (1, total); out.audio.clear(); for (size_t k = 0; k < parts.size(); ++k) out.audio.copyFrom (0, out.slices[k].first, parts[k], 0, 0, parts[k].getNumSamples()); out.rate = rate;
        // Das Geraet ordnet Slices nach der Zeit den Steps zu: Raster so waehlen, dass jeder Slice einen eigenen Step hat
        for (int steps = (int) slots.size(); steps <= 128 && out.steps == 0; ++steps) { int prev = -1; bool ok = true; for (auto& [at, len] : out.slices) { const int s = juce::roundToInt ((double) at * steps / total); ok = ok && s > prev && s < steps; prev = s; } if (ok) out.steps = steps; }
        return out.steps == 0 ? de ("Die Längen sind zu verschieden: Ein sehr kurzes Sample hätte keinen eigenen Step. Nimm Samples mit ähnlicher Länge.") : juce::String();
    }
    inline juce::String writeBank (Tribe::Esx& d, const Bank& b, int slot, const juce::String& name) { auto e = d.writeSample (slot, b.audio, b.rate, name); if (e.isEmpty()) d.setSlices (slot, b.slices, b.steps); return e; }
}
