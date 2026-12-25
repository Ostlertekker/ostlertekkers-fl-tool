#pragma once
#include <JuceHeader.h>
#include <atomic>
#include <cmath>
#include <cstring>
#include <map>
#include <vector>
#include "AppSettings.h"
#include "Platform.h"

// Eigenes Bild hinter den Elementen des Channel Racks.
//
// FL Studio kennt dafuer keine Schnittstelle: In Themes gibt es keinen Eintrag fuer ein Rack-Bild, die Rack-Flaeche ist
// eine feste Farbe im Programm. FL selbst wird hier NICHT veraendert (keine Dateien, kein Eingriff in den Prozess).
// Stattdessen: Das FL-Fenster wird gelesen, das Rack am Raster seiner Step-Tasten erkannt und das Bild nur auf die Pixel
// gelegt, die genau die leere Hintergrundfarbe haben. Tasten, Namen, Regler und Steps bleiben frei, dadurch sieht es aus,
// als laege das Bild dahinter. Klicks gehen durch die Ebene hindurch zu FL.
namespace RackBg
{
    struct Pixels { const juce::uint8* data = nullptr; int w = 0, h = 0, stride = 0; };        // BGRA, 8 Bit

    struct Rack
    {
        bool found = false;
        juce::Rectangle<int> area;               // in Pixeln der Aufnahme
        juce::uint8 b = 0, g = 0, r = 0;         // Hintergrundfarbe
        // Raster (alles in Pixeln der Aufnahme): Luecke vor Step c beginnt bei gridX + c * pitch
        float pitch = 0, gridX = 0, rowY = 0;    // rowY = Mitte irgendeiner Kanalzeile, Abstand 30/16 * pitch
        int col0 = 0, col1 = -1;                 // erste und letzte Step-Spalte
        int nameL = 0, nameR = 0;                // Kanalnamen-Tasten (0,0 = nicht erkannt)
        int headerY = -1;                        // Mitte der Titelzeile (-1 = nicht erkannt)
        int firstRow = 0, lastRow = 0;           // erste und letzte ausgewertete Pixelzeile der Kanaele (ab area)
        bool clean = false;                      // nichts liegt vor dem Rack: Namen und Steps in allen Zeilen vollstaendig
        // Wo das Bild ueberhaupt erscheinen darf: je Pixelzeile von area die freien Abschnitte (von, bis).
        // Andere FL-Fenster vor dem Rack (Sampler, Plugins ...) sind ausgespart, auch wenn sie dieselbe Farbe haben.
        std::vector<std::vector<std::pair<int, int>>> allow;
    };

    inline int diff (const juce::uint8* p, int b, int g, int r)
    {
        return juce::jmax (std::abs (p[0] - b), std::abs (p[1] - g), std::abs (p[2] - r));
    }

    // Channel Rack finden: Step-Tasten stehen in festem Abstand (16 Punkte, dazwischen ~5 Punkte leer).
    // scale = Pixel pro Punkt der Aufnahme (Retina: 2). FLs eigene Skalierung wird aus dem Raster erkannt.
    inline Rack detect (const Pixels& px, float scale)
    {
        Rack out;
        if (px.data == nullptr || px.w < 100 || px.h < 60 || scale <= 0.0f) return out;
        constexpr int tol = 6;
        struct Hit { int y, x0, x1; float pitch; juce::uint8 b, g, r; };
        std::vector<Hit> hits;
        const int stepY = juce::jmax (1, juce::roundToInt (3 * scale));
        struct Run { int a, e; juce::uint8 b, g, r; };
        std::vector<Run> runs;
        for (int y = 0; y < px.h; y += stepY)
        {
            const auto* row = px.data + (size_t) y * px.stride;
            runs.clear();
            for (int x = 0; x < px.w;)
            {
                const auto* p = row + x * 4;
                int e = x + 1;
                while (e < px.w && diff (row + e * 4, p[0], p[1], p[2]) <= tol) ++e;
                const float len = (e - x) / scale;
                if (len >= 2.5f && len <= 14.0f) runs.push_back ({ x, e, p[0], p[1], p[2] });
                x = e;
            }
            // laengste Kette gleichfarbiger Luecken mit gleichem Abstand
            Hit best { y, 0, 0, 0, 0, 0, 0 }; int bestCount = 0;
            for (size_t i = 0; i < runs.size(); ++i)
            {
                int count = 1; float pitch = 0; size_t last = i;
                for (size_t j = i + 1; j < runs.size(); ++j)
                {
                    const auto& c = runs[j]; const auto& f = runs[i];
                    const float d = (float) (c.a - runs[last].a);
                    if (d > 40 * scale) break;
                    const juce::uint8 col[3] = { c.b, c.g, c.r };
                    if (diff (col, f.b, f.g, f.r) > tol) continue;
                    if (pitch == 0)
                    {
                        const float ratio = (float) (c.e - c.a) / d;
                        if (d < 11 * scale) continue;
                        if (ratio < 0.18f || ratio > 0.45f) break;
                        pitch = d;
                    }
                    else if (d < pitch - 1.5f) continue;
                    else if (d > pitch + 1.5f) break;
                    last = j; ++count;
                }
                if (count > bestCount && pitch > 0)
                {
                    bestCount = count;
                    best = { y, runs[i].a, runs[last].e, (float) (runs[last].a - runs[i].a) / (float) (count - 1), runs[i].b, runs[i].g, runs[i].r };
                }
                if (count > 1 && count >= bestCount) i = last;      // Teilketten nicht nochmal pruefen
            }
            if (bestCount >= 11) hits.push_back (best);
        }
        // groesste Gruppe mit gleichem Raster und gleicher Farbe
        size_t bestVotes = 0; Hit ref {};
        auto same = [&] (const Hit& a, const Hit& b)
        {
            const juce::uint8 col[3] = { a.b, a.g, a.r };
            const float phase = std::fmod (std::abs ((float) (a.x0 - b.x0)), b.pitch);
            return std::abs (a.pitch - b.pitch) < 0.35f && diff (col, b.b, b.g, b.r) <= tol
                   && (phase < 0.3f * b.pitch || phase > 0.7f * b.pitch);
        };
        for (auto& h : hits) { size_t v = 0; for (auto& o : hits) v += same (o, h) ? 1 : 0; if (v > bestVotes) { bestVotes = v; ref = h; } }
        if (bestVotes < 4) return out;
        const float k = ref.pitch / 16.0f;                          // Pixel pro FL-Punkt
        int gx0 = px.w, gx1 = 0, top = px.h, bottom = 0;
        std::vector<int> rows;
        for (auto& h : hits)
            if (same (h, ref)) { gx0 = juce::jmin (gx0, h.x0); gx1 = juce::jmax (gx1, h.x1); top = juce::jmin (top, h.y); bottom = juce::jmax (bottom, h.y); rows.push_back (h.y); }
        gx0 = juce::jmax (0, gx0 - juce::roundToInt (11 * k)); gx1 = juce::jmin (px.w, gx1 + juce::roundToInt (11 * k));
        auto isBg = [&] (int x, int y) { return diff (px.data + (size_t) y * px.stride + x * 4, ref.b, ref.g, ref.r) <= tol; };

        // leere Zeilen zwischen den Kanaelen: so weit reicht die Rack-Flaeche nach links und rechts
        std::vector<int> ls, rs;
        const int spanTop = top, spanBottom = juce::jmin (px.h - 1, bottom + juce::roundToInt (8 * k));
        for (int y = spanTop; y <= spanBottom && ls.size() < 40; y += juce::jmax (1, juce::roundToInt (2 * k)))
        {
            bool empty = true;
            for (int x = gx0; x < gx1 && empty; x += juce::jmax (1, juce::roundToInt (3 * k))) empty = isBg (x, y);
            if (! empty) continue;
            int l = gx0, r = gx1 - 1;
            while (l > 0 && isBg (l - 1, y)) --l;
            while (r < px.w - 1 && isBg (r + 1, y)) ++r;
            ls.push_back (l); rs.push_back (r + 1);
        }
        if (ls.empty()) return out;
        std::sort (ls.begin(), ls.end()); std::sort (rs.begin(), rs.end());
        int left = ls[ls.size() / 10], right = rs[rs.size() - 1 - rs.size() / 10];                   // Namen sind hoeher als Steps: nur die ganz leeren Zeilen zaehlen
        // Ist die Umgebung genauso gefaerbt wie das Rack, begrenzt der letzte sichtbare Inhalt die Flaeche
        int cl = gx0, cr = gx1;
        for (int y : rows)
        {
            for (int x = gx0, blank = 0; x > left && blank < 60 * k; --x) { if (isBg (x, y)) ++blank; else { blank = 0; cl = juce::jmin (cl, x); } }
            for (int x = gx1, blank = 0; x < right && blank < 60 * k; ++x) { if (isBg (x, y)) ++blank; else { blank = 0; cr = juce::jmax (cr, x); } }
        }
        left = juce::jmax (left, cl - juce::roundToInt (9 * k));
        right = juce::jmin (right, cr + juce::roundToInt (64 * k));
        // nach unten: leere Flaeche unter dem letzten Kanal
        std::vector<int> bs;
        for (int x = gx0 + juce::roundToInt (13.5f * k); x < gx1; x += juce::roundToInt (ref.pitch * 4))
        {
            int y = bottom;
            const int limit = juce::jmin (px.h, bottom + juce::roundToInt (400 * k));
            while (y < limit && isBg (x, y)) ++y;
            bs.push_back (y);
        }
        if (! bs.empty()) { std::sort (bs.begin(), bs.end()); bottom = juce::jmax (bottom, bs[bs.size() / 2]); }
        top = juce::jmax (0, top - juce::roundToInt (33 * k));      // Titelzeile des Racks
        out.area = juce::Rectangle<int>::leftTopRightBottom (left, top, right, juce::jmin (px.h, bottom));
        out.b = ref.b; out.g = ref.g; out.r = ref.r;
        out.pitch = ref.pitch; out.gridX = (float) ref.x0;
        out.found = out.area.getWidth() > 100 * k && out.area.getHeight() > 30 * k;
        return out;
    }

    // Zweiter Schritt: Raster genau vermessen und Zeile fuer Zeile pruefen, ob dort wirklich das Rack zu sehen ist.
    // locked = zuletzt sauber erkanntes Rack. Liegt gerade ein Fenster davor, gilt dessen Lage weiter.
    inline void examine (const Pixels& px, Rack& rk, const Rack* locked)
    {
        if (! rk.found) return;
        if (locked == nullptr)                                              // Raster ueber die ganze Breite genau vermessen (sonst laeuft es bei 64 Steps weg)
        {
            const float p0 = rk.pitch; double n = 0, sc = 0, sx = 0, scc = 0, scx = 0;
            for (int y = rk.area.getY(); y < juce::jmin (px.h, rk.area.getBottom()); y += juce::jmax (1, juce::roundToInt (3 * p0 / 16)))
            {
                const auto* row = px.data + (size_t) y * px.stride;
                auto isBg = [&] (int x) { return x >= 0 && x < px.w && diff (row + x * 4, rk.b, rk.g, rk.r) <= 6; };
                for (int dir : { 1, -1 })
                {
                    std::vector<std::pair<int, float>> pts; float x = rk.gridX;
                    for (int c = 0; std::abs (c) < 600; c += dir, x += (float) dir * p0)
                    {
                        int hit = -1;                                       // Uebergang Taste -> Luecke in der Naehe
                        for (int d = 0; d <= (int) (0.12f * p0) + 1 && hit < 0; ++d) for (int sgn : { 1, -1 })
                        { const int q = juce::roundToInt (x) + sgn * d; if (isBg (q) && ! isBg (q - 1) && isBg (q + (int) (0.15f * p0))) { hit = q; break; } }
                        if (hit < 0) { if (c == 0) continue; break; }
                        x = (float) hit; if (c != 0 || dir > 0) pts.push_back ({ c, x });
                    }
                    if (pts.size() < 8) continue;
                    for (auto& q : pts) { n += 1; sc += q.first; sx += q.second; scc += (double) q.first * q.first; scx += (double) q.first * q.second; }
                }
            }
            const double det = n * scc - sc * sc;
            if (n >= 24 && det > 0)
            {
                const double p = (n * scx - sc * sx) / det;
                if (std::abs (p - p0) < 0.03 * p0) { rk.pitch = (float) p; rk.gridX = (float) ((sx - p * sc) / n); }
            }
        }
        const float k = rk.pitch / 16.0f, P = rk.pitch, rowH = 30.0f * k;
        auto at = [&] (int x, int y) { return px.data + (size_t) y * px.stride + x * 4; };
        auto in = [&] (int x, int y) { return x >= 0 && y >= 0 && x < px.w && y < px.h; };
        auto bg = [&] (float x, float y) { const int xi = (int) x, yi = (int) y; return in (xi, yi) && diff (at (xi, yi), rk.b, rk.g, rk.r) <= 6; };
        // Step-Spalte c in Zeile y zu sehen? Luecke davor leer, Taste danach nicht
        auto column = [&] (int c, float y)
        {
            const float x = rk.gridX + c * P;
            if (! bg (x + 2.5f * k, y) && ! bg (x + 1.7f * k, y)) return false;
            int solid = 0;                                                  // Tasten sind gefuellt, Schrift und Wellenformen nicht
            for (float d : { 6.8f, 8.0f, 10.5f, 13.0f, 14.2f }) solid += in ((int) (x + d * k), (int) y) && ! bg (x + d * k, y) ? 1 : 0;
            return solid >= 3;
        };
        const bool sameAsLock = locked != nullptr && locked->found && std::abs (locked->pitch - P) < 0.02f * P
                                && std::abs (std::remainder (rk.gridX - locked->gridX, P)) < 0.1f * P;
        if (sameAsLock) rk.gridX = locked->gridX;

        // ---- Zeilen der Kanaele: Mitte der Steps
        const int yTop = juce::jmax (0, rk.area.getY()), yEnd = juce::jmin (px.h, rk.area.getBottom());
        const int cGuess0 = (int) std::floor (-rk.gridX / P), cGuess1 = (int) ((px.w - rk.gridX) / P);
        std::vector<int> counts ((size_t) px.h, 0);
        std::map<int, int> starts, ends;
        for (int y = yTop; y < yEnd; ++y)
        {
            int n = 0, run = 0, runStart = 0, best = 0, bs = 0;
            for (int c = juce::jmax (cGuess0, -80); c <= juce::jmin (cGuess1, 600); ++c)
            {
                if (column (c, (float) y)) { if (run++ == 0) runStart = c; if (run > best) { best = run; bs = runStart; } }
                else run = 0;
            }
            n = best; counts[(size_t) y] = n;
            if (n >= 8) { ++starts[bs]; ++ends[bs + n - 1]; }
        }
        auto common = [] (const std::map<int, int>& m) { int best = 0, v = 0; for (auto& e : m) if (e.second > best) { best = e.second; v = e.first; } return v; };
        if (starts.empty()) { rk.found = false; return; }
        const int col0 = common (starts), col1 = common (ends);
        if (col1 < col0) { rk.found = false; return; }
        std::vector<std::pair<float, int>> centres;                         // Mitte, Zahl der Steps
        for (int y = yTop; y < yEnd;)
        {
            if (counts[(size_t) y] < 8) { ++y; continue; }
            int e = y; while (e < yEnd && counts[(size_t) e] >= 8) ++e;
            const float h = (float) (e - y) / k;
            if (h > 15.0f && h < 24.0f) centres.push_back ({ 0.5f * (float) (y + e - 1), counts[(size_t) ((y + e) / 2)] });
            y = e;
        }
        if (centres.empty()) { rk.found = false; return; }
        // haeufigste Phase im 30er-Raster
        int votes = 0; float base = centres[0].first;
        for (auto& a : centres) { int v = 0; for (auto& b : centres) v += std::abs (std::remainder (a.first - b.first, rowH)) < 2.5f * k ? b.second : 0; if (v > votes) { votes = v; base = a.first; } }
        rk.rowY = base;

        // ---- Namens-Taste links neben den Steps: gleich breite, gleichfarbige Flaeche in (fast) jeder Zeile
        auto nameRun = [&] (float yf, int firstCol, int& a, int& b)
        {
            const int y = (int) yf; a = b = 0;
            if (y < 0 || y >= px.h) return false;
            const int from = (int) (rk.gridX + firstCol * P + 4.0f * k);
            for (int x = from; x > juce::jmax (1, from - (int) (70 * k));)
            {
                if (diff (at (x, y), rk.b, rk.g, rk.r) <= 6) { --x; continue; }
                const auto* ref = at (juce::jmax (0, x - (int) (3 * k)), y);                  // Farbe der Taste, ein Stueck vom Rand weg
                int e = x;
                for (int miss = 0, i = x - 1; i >= 0 && miss < 3; --i)
                {
                    if (i > x - (int) (3 * k) || (diff (at (i, y), ref[0], ref[1], ref[2]) <= 18 && diff (at (i, y), rk.b, rk.g, rk.r) > 6)) { e = i; miss = 0; } else ++miss;
                }
                if (x - e > 60 * k) { a = e; b = x + 1; return true; }
                x = e - 1;
            }
            return false;
        };
        auto lines = [&] (std::function<void (float)> f)
        {
            const int n0 = (int) std::ceil ((yTop - base) / rowH) - 1, n1 = (int) std::floor ((yEnd - base) / rowH) + 1;
            for (int n = n0; n <= n1; ++n) { const float c = base + n * rowH; if (c > yTop - rowH / 2 && c < yEnd + rowH / 2) f (c); }
        };
        if (sameAsLock && locked->col0 <= col0 && locked->col1 >= col1) { rk.col0 = locked->col0; rk.col1 = locked->col1; } else { rk.col0 = col0; rk.col1 = col1; }
        {
            std::vector<std::pair<int, int>> runs;
            lines ([&] (float c) { for (float d : { -9.0f, 9.0f }) { int a, b; if (nameRun (c + d * k, rk.col0, a, b)) runs.push_back ({ a, b }); } });
            size_t best = 0; const int t = juce::jmax (2, (int) (1.5f * k));
            for (auto& r : runs) { size_t v = 0; for (auto& o : runs) v += std::abs (o.first - r.first) <= t && std::abs (o.second - r.second) <= t ? 1 : 0; if (v > best) { best = v; rk.nameL = r.first; rk.nameR = r.second; } }
            if (best < 2) rk.nameL = rk.nameR = 0;
            if (sameAsLock && rk.col0 == locked->col0) { rk.nameL = locked->nameL; rk.nameR = locked->nameR; }
        }
        const bool hasName = rk.nameR > rk.nameL;
        auto nameOk = [&] (float yf)
        {
            // eine Farbe von Rand zu Rand, daneben links und rechts leer
            const int y = (int) yf;
            if (! hasName || y < 0 || y >= px.h || ! bg (rk.nameL - 5.0f * k, yf) || ! bg (rk.nameR + 4.0f * k, yf)) return false;
            std::vector<int> c[3];
            for (float x = rk.nameL + 4.0f * k; x < rk.nameR - 3.0f * k; x += 4.0f * k) for (int i = 0; i < 3; ++i) c[i].push_back (at ((int) x, y)[i]);
            if (c[0].size() < 8) return false;
            int m[3]; for (int i = 0; i < 3; ++i) { auto v = c[i]; std::nth_element (v.begin(), v.begin() + (long) (v.size() / 2), v.end()); m[i] = v[v.size() / 2]; }
            const juce::uint8 med[3] = { (juce::uint8) m[0], (juce::uint8) m[1], (juce::uint8) m[2] };
            if (diff (med, rk.b, rk.g, rk.r) <= 6) return false;
            size_t ok = 0; for (size_t i = 0; i < c[0].size(); ++i) { const juce::uint8 q[3] = { (juce::uint8) c[0][i], (juce::uint8) c[1][i], (juce::uint8) c[2][i] }; ok += diff (q, m[0], m[1], m[2]) <= 22 && diff (q, rk.b, rk.g, rk.r) > 6 ? 1 : 0; }
            return ok * 100 >= c[0].size() * 88;
        };
        if (locked != nullptr) rk.headerY = -1;
        // ---- Titelzeile: erste Zeile mit Inhalt ueber den Steps, die nicht das Step-Muster hat
        {
            const int x0 = (int) (rk.gridX + rk.col0 * P), x1 = juce::jmin (px.w - 1, (int) (rk.gridX + (rk.col1 + 1) * P + 60 * k));
            int firstRow = yTop; while (firstRow < yEnd && counts[(size_t) firstRow] < 8) ++firstRow;
            int bottom = -1, top = -1;
            for (int y = firstRow - 1; y > juce::jmax (0, firstRow - (int) (62 * k)); --y)
            {
                bool any = false; int body = 0; const int cols = rk.col1 - rk.col0 + 1;
                for (int x = x0; x < x1 && ! any; ++x) any = diff (at (x, y), rk.b, rk.g, rk.r) > 40;
                for (int c = rk.col0; c <= rk.col1; ++c) body += ! bg (rk.gridX + c * P + 10.5f * k, (float) y) ? 1 : 0;
                if (body > cols * 6 / 10) any = false;                                 // Rest einer angeschnittenen Kanalzeile (oder schon das, was ueber dem Rack liegt)
                if (any) { if (bottom < 0) bottom = y; top = y; }
                else if (bottom >= 0) { if (bottom - top >= 5 * k) break; bottom = -1; }
            }
            if (bottom >= 0 && bottom - top >= 5 * k && bottom - top <= 20 * k) rk.headerY = (top + bottom) / 2;
        }
        if (rk.headerY >= 0 && locked == nullptr) rk.area.setTop (juce::jmax (0, rk.headerY - juce::roundToInt (15 * k)));

        // ---- Zeile fuer Zeile: welche Spalten und ob die linke Seite (Namen) frei sind
        const int cols = rk.col1 - rk.col0 + 1;
        struct Line { int seen = 0; bool tested = false, any = false, left = false, preview = false; int x0 = 0, x1 = 0; std::vector<std::pair<int, int>> spans; };
        if (locked != nullptr && locked->headerY >= 0 && std::abs (rk.headerY - locked->headerY) > 2) rk.headerY = locked->headerY == rk.headerY ? rk.headerY : -1;
        const int head = locked != nullptr && locked->headerY >= 0 ? locked->headerY + juce::roundToInt (13 * k) : rk.headerY >= 0 ? rk.headerY + juce::roundToInt (13 * k) : yTop;
        auto stepLine = [&] (int y, Line& ln, std::vector<char>& on)
        {
            ln.tested = true;
            for (int c = 0; c < cols;)                                                  // einzelne Aussetzer zwischen sichtbaren Steps zaehlen als sichtbar
            {
                if (on[(size_t) c]) { ++c; continue; }
                int e = c; while (e < cols && ! on[(size_t) e]) ++e;
                if (e - c < 3 && c > 0 && e < cols) for (int i = c; i < e; ++i) on[(size_t) i] = 1;
                c = e;
            }
            for (int c = 0; c < cols;)                                                  // zufaellige Muster in anderen Fenstern
            {
                if (! on[(size_t) c]) { ++c; continue; }
                int e = c; while (e < cols && on[(size_t) e]) ++e;
                if (e - c < juce::jmin (6, cols) && ! (c == 0 && ln.left && e - c >= 3) && e < cols) for (int i = c; i < e; ++i) on[(size_t) i] = 0;
                c = e;
            }
            for (int c = 0; c < cols;)
            {
                if (! on[(size_t) c]) { ++c; continue; }
                int e = c; while (e < cols && on[(size_t) e]) ++e;
                float a = rk.gridX + (rk.col0 + c) * P, b = rk.gridX + (rk.col0 + e) * P;
                if (c == 0 && ln.left) a -= 2.0f * k;
                else                                                                    // Fensterkante schneidet die erste Taste an
                {
                    int x = (int) (a + 5.0f * k); const int lim = (int) (a + 16 * k);
                    while (x < lim && bg ((float) x + 0.5f, (float) y)) ++x;
                    a = (float) x > a + 7.0f * k ? (float) x : a + 2.0f * k;
                }
                if (e < cols)
                {
                    int x = (int) (b - 1.0f); const int lim = (int) (b - 11 * k);
                    while (x > lim && bg ((float) x + 0.5f, (float) y)) --x;
                    b = (float) x < b - 2.5f * k ? (float) x + 1 : b + 2.0f * k;
                }
                ln.spans.push_back ({ (int) a, (int) b });
                ln.any = true;
                c = e;
            }
            for (char o : on) ln.seen += o;
            ln.x0 = on[0]; ln.x1 = on[(size_t) cols - 1];
        };
        const int H = juce::jmax (0, rk.area.getBottom() - rk.area.getY()), Y0 = rk.area.getY();
        std::vector<Line> ln ((size_t) H);
        struct Band { float c; bool previewCandidate = false, bad = false, good = false; };
        std::vector<Band> bands;
        lines ([&] (float c)
        {
            const bool nU = nameOk (c - 9 * k), nD = nameOk (c + 9 * k);
            int tested = 0, some = 0, good = 0;
            const int b0 = juce::jmax (head, Y0, (int) std::ceil (c - 8.5f * k)), b1 = juce::jmin (Y0 + H - 1, (int) (c + 8.5f * k)), rowsN = juce::jmax (0, b1 - b0 + 1);
            std::vector<std::vector<char>> on ((size_t) rowsN, std::vector<char> ((size_t) cols, 0));
            for (int y = b0; y <= b1; ++y) for (int i = 0; i < cols; ++i) on[(size_t) (y - b0)][(size_t) i] = column (rk.col0 + i, (float) y) ? 1 : 0;
            for (int i = 0; i < cols; ++i)                                              // eine Taste ist auch hoch: kurze Treffer sind Zufall
                for (int y = 0; y < rowsN;)
                {
                    const char v = on[(size_t) y][(size_t) i]; int e = y; while (e < rowsN && on[(size_t) e][(size_t) i] == v) ++e;
                    if (v && (float) (e - y) < 5.0f * k) for (int q = y; q < e; ++q) on[(size_t) q][(size_t) i] = 0;
                    if (! v && (float) (e - y) < 2.0f * k && y > 0 && e < rowsN) for (int q = y; q < e; ++q) on[(size_t) q][(size_t) i] = 1;
                    y = e;
                }
            for (int y = b0; y <= b1; ++y)
            {
                auto& l = ln[(size_t) (y - Y0)];
                const float d = (float) y - c;
                l.left = d < -6.5f * k ? nU : d > 6.5f * k ? nD : nU && nD;
                stepLine (y, l, on[(size_t) (y - b0)]);
                ++tested; some += l.any ? 1 : 0; good += l.left || l.seen >= 6 ? 1 : 0;
            }
            Band b { c }; b.good = tested > 9 * k && good >= tested / 2;
            if (tested > 0 && some == 0 && nU && nD)                                    // Kanal mit Piano-Roll-Vorschau statt Steps
            {
                b.previewCandidate = true;
                for (float d : { -14.0f, 14.0f }) for (float x = rk.gridX + rk.col0 * P; x < rk.gridX + (rk.col1 + 1) * P; x += 2 * k)
                    if ((int) (c + d * k) >= head && (int) (c + d * k) < rk.area.getBottom() && ! bg (x, c + d * k)) b.bad = true;
            }
            bands.push_back (b);
        });
        for (size_t i = 0; i < bands.size();)                                           // zusammenhaengende Vorschau-Zeilen: alle oder keine
        {
            if (! bands[i].previewCandidate) { ++i; continue; }
            size_t e = i; bool bad = false; while (e < bands.size() && bands[e].previewCandidate) bad |= bands[e++].bad;
            if (! bad) for (; i < e; ++i) for (int y = (int) (bands[i].c - 8.5f * k); y <= (int) (bands[i].c + 8.5f * k) + 1; ++y)
                if (y - Y0 >= 0 && y - Y0 < H && ln[(size_t) (y - Y0)].tested)
                {
                    auto& l = ln[(size_t) (y - Y0)]; l.any = l.preview = true; l.x0 = l.x1 = 1;
                    l.spans = { { (int) (rk.gridX + rk.col0 * P - 2 * k), (int) (rk.gridX + (rk.col1 + 1) * P) } };
                }
            i = e;
        }
        // angeschnittene Zeilen am oberen Rand und alles unter dem letzten Kanal sagen nichts aus: wie die naechste ganze Zeile behandeln
        {
            float g0 = 1.0e9f, g1 = -1.0e9f;
            for (auto& b : bands) if (b.good) { g0 = juce::jmin (g0, b.c); g1 = juce::jmax (g1, b.c); }
            for (int i = 0; i < H; ++i) if ((float) (i + Y0) < g0 - 8.6f * k || (float) (i + Y0) > g1 + 8.6f * k) ln[(size_t) i] = {};
            for (int i = 1; i + 2 < H; ++i)                                             // Aussetzer in ein, zwei Pixelzeilen
                for (int n = 1; n <= 2; ++n)
                {
                    const auto& a = ln[(size_t) i - 1]; const auto& b = ln[(size_t) (i + n)];
                    if (ln[(size_t) i].tested && a.tested && b.tested && a.left == b.left && a.spans == b.spans && (ln[(size_t) i].spans != a.spans || ln[(size_t) i].left != a.left)) ln[(size_t) i] = a;
                }
        }
        // Raender dazunehmen
        const int L = rk.area.getX(), R = rk.area.getRight();
        const bool rightEnd = (float) R - (rk.gridX + (rk.col1 + 1) * P) < 110.0f * k;    // sonst endet das Raster an einem Fenster, nicht am Rack
        int full = 0, testedLines = 0;
        for (auto& l : ln)
        {
            if (! l.tested) continue;
            if (l.any && l.x1 && rightEnd) l.spans.back().second = R;
            if (l.left)
            {
                const int stepsL = (int) (rk.gridX + rk.col0 * P - 2 * k);
                if (l.any && l.x0) l.spans.front().first = L; else l.spans.insert (l.spans.begin(), { L, juce::jmin (stepsL, rk.nameR + (int) (3 * k)) });
            }
        }
        int first = -1, last = -1;
        for (int i = 0; i < H; ++i) if (ln[(size_t) i].tested && (ln[(size_t) i].left || ln[(size_t) i].preview || ln[(size_t) i].seen >= 6)) { if (first < 0) first = i; last = i; }
        if (first < 0) { rk.found = false; return; }
        rk.firstRow = first; rk.lastRow = last;
        for (int i = first; i <= last; ++i) if (ln[(size_t) i].tested) { ++testedLines; const auto& l = ln[(size_t) i]; full += l.left && l.any && l.x0 && l.x1 && l.spans.size() == 1 ? 1 : 0; }
        rk.clean = hasName && rightEnd && full >= testedLines * 97 / 100 && testedLines > 0;
        // Zwischenraeume: nur was oben UND unten frei ist; Titel und leere Flaeche unter dem letzten Kanal wie die naechste Kanalzeile
        rk.allow.assign ((size_t) H, {});
        auto both = [] (const std::vector<std::pair<int, int>>& a, const std::vector<std::pair<int, int>>& b)
        {
            std::vector<std::pair<int, int>> o;
            for (auto& p : a) for (auto& q : b) { const int s0 = juce::jmax (p.first, q.first), s1 = juce::jmin (p.second, q.second); if (s1 > s0) o.push_back ({ s0, s1 }); }
            return o;
        };
        for (int i = 0; i < H; ++i)
        {
            auto& o = rk.allow[(size_t) i];
            if (i < first) o = ln[(size_t) first].spans;
            else if (i > last) o = ln[(size_t) last].spans;
            else if (ln[(size_t) i].tested) o = ln[(size_t) i].spans;
            else
            {
                int e = i; while (e < last && ! ln[(size_t) e].tested) ++e;
                auto m = both (ln[(size_t) juce::jmax (0, i - 1)].spans, ln[(size_t) e].spans);
                for (; i < e; ++i) rk.allow[(size_t) i] = m;
                --i;
            }
            }
        for (auto& r : rk.allow) for (auto& p : r) { p.first = juce::jlimit (L, R, p.first) - L; p.second = juce::jlimit (L, R, p.second) - L; }
    }

    // Lage des Racks festhalten: Beim Scrollen und unter anderen Fenstern bleibt das Bild genau, wo es war.
    // Neu uebernommen wird nur ein vollstaendig sichtbares Rack, das wirklich woanders liegt oder anders gross ist.
    struct Tracker
    {
        Rack locked;
        // Titelzeile des Racks, wie sie ohne Fenster davor aussieht: daran faellt auf, wenn nur sie verdeckt ist
        std::vector<juce::uint8> title; int titleW = 0, titleH = 0;

        Rack update (const Pixels& px, float scale)
        {
            Rack at;
            if (locked.found && locked.area.getRight() <= px.w && locked.area.getBottom() <= px.h)
            {
                at = locked; at.clean = false; at.allow.clear();
                examine (px, at, &locked);
                if (at.found) { cutTitle (px, at); cutBottom (px, at); }
                if (at.found && at.clean && at.headerY >= 0 && std::abs (at.headerY - locked.headerY) <= 2) { at.area = locked.area; return at; }
            }
            Rack r = detect (px, scale);
            if (r.found) examine (px, r, nullptr);
            if (r.found && r.clean && r.headerY >= 0 && (! at.found || sameTitle (px, r))) { lock (px, r); return r; }
            if (at.found) { misses = 0; return at; }                       // Fenster davor, Rack selbst steht noch
            if (locked.found && ++misses > 5) locked = {};                // Rack geschlossen, verschoben oder ganz verdeckt
            return r;
        }
    private:
        int misses = 0;
        // Steht die bekannte Titelzeile wirklich an der neuen Stelle (links und rechts)? Sonst taeuscht nur ein Fenster eine andere Groesse vor
        bool sameTitle (const Pixels& px, const Rack& r) const
        {
            const float k = r.pitch / 16.0f; const int w = r.area.getWidth(), edge = juce::roundToInt (56 * k);
            if (titleH <= 0 || juce::jmin (w, titleW) < 3 * edge || r.area.getY() + titleH > px.h) return false;
            auto part = [&] (int from, int to, int shift)
            {
                int ink = 0, bad = 0;
                for (int y = 0; y < titleH; ++y) for (int x = from; x < to; ++x)
                {
                    const auto* t = title.data() + ((size_t) y * titleW + x) * 4; const auto* p = px.data + (size_t) (y + r.area.getY()) * px.stride + (x + shift + r.area.getX()) * 4;
                    const bool a = diff (t, r.b, r.g, r.r) > 60, b = diff (p, r.b, r.g, r.r) > 60;
                    ink += a || b ? 1 : 0; bad += a != b ? 1 : 0;
                }
                return ink > 10 && bad * 100 < ink * 45;
            };
            if (std::abs (w - titleW) <= 3 && r.area.getX() + titleW <= px.w) return part (0, titleW, 0);
            return part (0, edge, 0) && part (titleW - edge, titleW, w - titleW);
        }
        void lock (const Pixels& px, const Rack& r)
        {
            locked = r; misses = 0;
            const float k = r.pitch / 16.0f;
            titleW = r.area.getWidth(); titleH = r.headerY >= 0 ? juce::jmin (r.area.getHeight(), r.headerY + juce::roundToInt (12 * k) - r.area.getY()) : 0;
            title.resize ((size_t) titleW * (size_t) juce::jmax (0, titleH) * 4);
            for (int y = 0; y < titleH; ++y)
                std::copy_n (px.data + (size_t) (y + r.area.getY()) * px.stride + r.area.getX() * 4, (size_t) titleW * 4, title.data() + (size_t) y * titleW * 4);
        }
        // Spalten (je 8 Punkte), in denen etwas Fremdes liegt -> zusammenhaengende Abschnitte aussparen
        static void cut (Rack& r, const std::vector<char>& hit, int bucket, int y0, int y1)
        {
            const int n = (int) hit.size(), join = 10; const float k = r.pitch / 16.0f;
            for (int i = 0; i < n;)
            {
                if (! hit[(size_t) i]) { ++i; continue; }
                int e = i, last = i, count = 0;
                while (e < n && e - last <= join) { if (hit[(size_t) e]) { last = e; ++count; } ++e; }
                if (count >= 3)
                {
                    const int a = i * bucket - juce::roundToInt (14 * k), b = (last + 1) * bucket + juce::roundToInt (14 * k);
                    for (int y = juce::jmax (0, y0); y < juce::jmin (y1, (int) r.allow.size()); ++y)
                    {
                        std::vector<std::pair<int, int>> o;
                        for (auto& s : r.allow[(size_t) y]) { if (s.first < juce::jmin (a, s.second)) o.push_back ({ s.first, juce::jmin (a, s.second) }); if (juce::jmax (b, s.first) < s.second) o.push_back ({ juce::jmax (b, s.first), s.second }); }
                        r.allow[(size_t) y] = o;
                    }
                }
                i = e;
            }
        }
        void cutTitle (const Pixels& px, Rack& r) const
        {
            if (titleH <= 0 || r.area.getX() != locked.area.getX() || titleW != r.area.getWidth()) return;
            const float k = r.pitch / 16.0f; const int bucket = juce::jmax (4, juce::roundToInt (8 * k));
            std::vector<char> hit ((size_t) (titleW / bucket), 0);
            for (size_t i = 0; i < hit.size(); ++i)
            {
                int d = 0;
                for (int y = 0; y < titleH; y += 2) for (int x = (int) i * bucket; x < (int) (i + 1) * bucket; x += 2)
                {
                    const auto* t = title.data() + ((size_t) y * titleW + x) * 4;
                    // FL dunkelt die Titelzeile ab, wenn ein anderes Fenster aktiv ist: nur Neues oder ganz Verschwundenes zaehlt
                    const int was = diff (t, r.b, r.g, r.r), is = diff (px.data + (size_t) (y + locked.area.getY()) * px.stride + (x + r.area.getX()) * 4, r.b, r.g, r.r);
                    d += (was <= 30 && is > 60) || (was > 100 && is <= 8) ? 1 : 0;
                }
                hit[i] = d >= 3;
            }
            cut (r, hit, bucket, locked.area.getY() - r.area.getY(), r.firstRow);
        }
        // Unter dem letzten Kanal ist das Rack leer (bis auf das Plus unter den Namen)
        void cutBottom (const Pixels& px, Rack& r) const
        {
            const float k = r.pitch / 16.0f; const int bucket = juce::jmax (4, juce::roundToInt (8 * k)), y0 = r.lastRow + juce::roundToInt (4 * k);
            std::vector<char> hit ((size_t) (r.area.getWidth() / bucket), 0);
            for (size_t i = 0; i < hit.size(); ++i)
            {
                const int x0 = r.area.getX() + (int) i * bucket; int d = 0;
                if (x0 + bucket > r.nameL && x0 < r.nameR) continue;
                for (int y = y0; y < r.area.getHeight() - juce::roundToInt (4 * k); y += 2) for (int x = x0; x < x0 + bucket; x += 2)
                    d += diff (px.data + (size_t) (y + r.area.getY()) * px.stride + x * 4, r.b, r.g, r.r) > 40 ? 1 : 0;
                hit[i] = d >= 3;
            }
            cut (r, hit, bucket, y0, r.area.getHeight());
        }
    };

    // Wie stark das Bild an jedem Pixel sichtbar sein darf: 255 = leerer Hintergrund, 0 = Bedienelement
    inline void makeMask (const Pixels& px, const Rack& rack, std::vector<juce::uint8>& mask)
    {
        const int w = rack.area.getWidth(), h = rack.area.getHeight();
        mask.resize ((size_t) w * h);
        juce::uint8 lut[256];
        for (int d = 0; d < 256; ++d) lut[d] = (juce::uint8) (d <= 3 ? 255 : d >= 14 ? 0 : 255 * (14 - d) / 11);
        for (int y = 0; y < h; ++y)
        {
            const auto* p = px.data + (size_t) (y + rack.area.getY()) * px.stride + rack.area.getX() * 4;
            auto* m = mask.data() + (size_t) y * w;
            if ((int) rack.allow.size() != h) { for (int x = 0; x < w; ++x, p += 4) m[x] = lut[juce::jmin (255, diff (p, rack.b, rack.g, rack.r))]; continue; }
            std::fill (m, m + w, (juce::uint8) 0);
            for (auto& s : rack.allow[(size_t) y])
                for (int x = s.first; x < juce::jmin (w, s.second); ++x) m[x] = lut[juce::jmin (255, diff (p + x * 4, rack.b, rack.g, rack.r))];
        }
    }

    // Bild ohne Verzerrung in die Flaeche einpassen: 100 % = fuellt das Rack ganz aus, Position 0..1 (0.5 = Mitte)
    inline juce::Rectangle<float> placement (int imgW, int imgH, float w, float h, float size, float px, float py)
    {
        if (imgW <= 0 || imgH <= 0) return {};
        const float s = juce::jmax (w / (float) imgW, h / (float) imgH) * size;
        const float dw = imgW * s, dh = imgH * s;
        return { (w - dw) * px, (h - dh) * py, dw, dh };
    }
    inline juce::Image renderArt (const juce::Image& picture, int w, int h, const RackBackgroundSettings& s)
    {
        juce::Image art (juce::Image::ARGB, juce::jmax (1, w), juce::jmax (1, h), true);
        if (! picture.isValid()) return art;
        juce::Graphics g (art);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (picture, placement (picture.getWidth(), picture.getHeight(), (float) w, (float) h, s.size, s.posX, s.posY), juce::RectanglePlacement::stretchToFit);
        return art;
    }
    inline juce::Image compose (const juce::Image& art, const std::vector<juce::uint8>& mask, float opacity)
    {
        const int w = art.getWidth(), h = art.getHeight();
        juce::Image out (juce::Image::ARGB, w, h, true);
        if (mask.size() != (size_t) w * h) return out;
        const int op = juce::roundToInt (juce::jlimit (0.0f, 1.0f, opacity) * 256.0f);
        juce::Image::BitmapData a (art, juce::Image::BitmapData::readOnly), o (out, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y)
        {
            const auto* s = a.getLinePointer (y); auto* d = o.getLinePointer (y); const auto* m = mask.data() + (size_t) y * w;
            for (int x = 0; x < w; ++x, s += a.pixelStride, d += o.pixelStride)
            {
                const int f = (m[x] * op) >> 8;                     // vormultipliziert: alle vier Kanaele gleich skalieren
                for (int c = 0; c < 4; ++c) d[c] = (juce::uint8) ((s[c] * f + 127) / 255);
            }
        }
        return out;
    }

    // Fassung fuer den Moment des Scrollens: Farbe ohne Deckkraft (Alpha 0). Der Mac zaehlt sie zum Fenster darunter dazu.
    // Auf dem leeren Hintergrund ergibt das genau dasselbe Bild wie sonst, aber es braucht keine Aussparungen fuer die Tasten:
    // Die Zeilen gleiten durch, das Bild steht still, nichts zieht nach.
    inline juce::Image composeMoving (const juce::Image& art, const Rack& rack, float opacity)
    {
        const int w = art.getWidth(), h = art.getHeight();
        juce::Image out (juce::Image::ARGB, w, h, true);
        if ((int) rack.allow.size() != h) return out;
        const int op = juce::roundToInt (juce::jlimit (0.0f, 1.0f, opacity) * 256.0f);
        const int back[3] = { rack.b, rack.g, rack.r };
        juce::Image::BitmapData a (art, juce::Image::BitmapData::readOnly), o (out, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y)
            for (auto& span : rack.allow[(size_t) y])
            {
                const auto* s = a.getPixelPointer (span.first, y); auto* d = o.getPixelPointer (span.first, y);
                for (int x = span.first; x < juce::jmin (w, span.second); ++x, s += a.pixelStride, d += o.pixelStride)
                    for (int c = 0; c < 3; ++c) d[c] = (juce::uint8) juce::jmax (0, ((s[c] - back[c] * s[3] / 255) * op) >> 8);      // s ist vormultipliziert, Reihenfolge B G R A
            }
        return out;
    }
    inline void clearRects (juce::Image& img, const std::vector<juce::Rectangle<int>>& rects)
    {
        for (auto& r : rects) if (auto c = r.getIntersection (img.getBounds()); ! c.isEmpty()) img.clear (c, juce::Colours::transparentBlack);
    }
    // Wurde gescrollt? Viele Pixel anders, aber die freie Flaeche ist gleich geblieben (sonst ging ein Fenster auf oder zu)
    inline bool looksLikeScroll (const Rack& a, const std::vector<juce::uint8>& ma, const Rack& b, const std::vector<juce::uint8>& mb)
    {
        if (! a.found || ! b.found || a.area != b.area || ma.size() != mb.size() || ma.empty()) return false;
        size_t changed = 0, n = 0;
        for (size_t i = 0; i < ma.size(); i += 7) { ++n; changed += std::abs ((int) ma[i] - (int) mb[i]) > 100 ? 1 : 0; }
        auto free = [] (const Rack& r) { juce::int64 v = 0; for (auto& l : r.allow) for (auto& s : l) v += s.second - s.first; return v; };
        const auto fa = free (a), fb = free (b);
        return changed * 100 > n && std::abs (fa - fb) * 100 < juce::jmax (fa, fb) * 9;
    }

    // ---- gespeichertes Bild (Kopie im Ordner des FL Tools, das Original darf danach verschoben werden)
    inline juce::File folder()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("OstlerTekkers FL Tool").getChildFile ("ChannelRack");
    }
    inline bool importImage (const juce::File& source, RackBackgroundSettings& s)
    {
        if (! source.hasFileExtension ("png;jpg;jpeg") || ! juce::ImageFileFormat::loadFrom (source).isValid()) return false;
        auto dir = folder(); dir.createDirectory();
        auto target = dir.getChildFile ("bild_" + juce::String::toHexString (juce::Time::currentTimeMillis()) + source.getFileExtension().toLowerCase());
        if (! source.copyFileTo (target)) return false;
        const auto old = s.image;
        s.image = target; s.imageName = source.getFileName();
        if (old != target && old.isAChildOf (dir)) old.deleteFile();
        return true;
    }
    inline void removeImage (RackBackgroundSettings& s)
    {
        if (s.image.isAChildOf (folder())) s.image.deleteFile();
        s.image = juce::File(); s.imageName.clear(); s.on = false;
    }

    enum class State { off, noImage, needsPermission, waitingForFL, rackNotVisible, active, unsupported };

    // Durchsichtiges, klick-durchlaessiges Fenster genau ueber dem Rack
    class Layer : public juce::Component
    {
    public:
        Layer()
        {
            setOpaque (false);
            setInterceptsMouseClicks (false, false);
            addToDesktop (juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowIgnoresMouseClicks | juce::ComponentPeer::windowIsSemiTransparent);
            setAlwaysOnTop (true);
            Platform::makeOverlayWindow (*this);
            canvas = Platform::createOverlayCanvas (*this);
        }
        ~Layer() override { canvas.reset(); }
        void paint (juce::Graphics& g) override
        {
            if (canvas == nullptr) g.drawImage (picture, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
        }
        void setPicture (juce::Image i)
        {
            picture = std::move (i);
            if (canvas != nullptr) { juce::Image::BitmapData d (picture, juce::Image::BitmapData::readOnly); canvas->show (d.data, d.width, d.height, d.lineStride); }
            else repaint();
        }
        bool canAdd() const { return canvas != nullptr; }           // Farbe ohne Deckkraft wird wirklich dazugezaehlt
    private:
        std::unique_ptr<Platform::OverlayCanvas> canvas;
        juce::Image picture;
    };

    // Laeuft im Hintergrund mit, solange das FL Tool offen (oder versteckt) ist
    class Controller : private juce::Timer, private juce::AsyncUpdater
    {
    public:
        explicit Controller (AppSettings& s) : app (s)
        {
            wheel = Platform::watchScrollWheel ([this] (juce::Point<int> p)      // sofort umschalten, nicht erst mit der naechsten Aufnahme
            { if (layer != nullptr && layer->isVisible() && overRack (p)) moving(); });
            startTimer (1000);
        }
        ~Controller() override { wheel.reset(); stopTimer(); stopCapture(); cancelPendingUpdate(); }

        void settingsChanged() { artDirty = true; redraw = true; timerCallback(); if (layer != nullptr && layer->isVisible()) triggerAsyncUpdate(); }
        State getState() const { return state; }

    private:
        struct Frame { Rack rack; std::vector<juce::uint8> mask; };

        void timerCallback() override
        {
            const auto& s = app.rackBackground;
            if (! Platform::windowCaptureSupported()) { idle (State::unsupported, 5000); return; }
            if (! s.on)                               { idle (State::off, 1000); return; }
            if (! s.image.existsAsFile())             { idle (State::noImage, 1000); return; }
            host = Platform::findFLMainWindow();
            if (! host.found)                         { idle (State::waitingForFL, 1000); return; }
            if (! Platform::screenCaptureAllowed())   { idle (State::needsPermission, 2000); return; }
            if (capture != nullptr && ! capture->alive())               // macOS hat die Aufnahme beendet (z. B. Ruhezustand)
            {
                if (juce::Time::getMillisecondCounter() - startedAt < 3000) { state = State::rackNotVisible; return; }
                stopCapture();
            }
            if (capture == nullptr || captureId != host.windowId || captureSize != juce::Point<int> (host.bounds.getWidth(), host.bounds.getHeight()))
                startCapture();
            if (motion && juce::Time::getMillisecondCounter() - movedAt > 160) { motion = false; redraw = true; triggerAsyncUpdate(); }     // Scrollen vorbei: Tasten wieder frei stellen
            place();
            if (getTimerInterval() != 80) startTimer (80);
        }
        void idle (State st, int ms)
        {
            state = st; stopCapture();
            layer.reset(); motion = shownMoving = false; picture = {}; pictureFile = juce::File(); art = {};
            if (getTimerInterval() != ms) startTimer (ms);
        }
        void startCapture()
        {
            stopCapture();
            captureId = host.windowId; startedAt = juce::Time::getMillisecondCounter();
            captureSize = { host.bounds.getWidth(), host.bounds.getHeight() };
            capture = Platform::captureWindow (captureId, captureSize.x, captureSize.y, 20,
                [this] (const juce::uint8* data, int w, int h, int stride, float scale) { frameArrived ({ data, w, h, stride }, scale); });
        }
        void stopCapture()
        {
            capture.reset();                                          // wartet, bis kein Rueckruf mehr laeuft
            const juce::ScopedLock sl (lock);
            latest = {}; hasFrame = false; tracker = {}; seen.clear();
        }
        // Aufnahme-Thread: nur wenn sich im FL-Fenster etwas geaendert hat
        void frameArrived (const Pixels& px, float scale)
        {
            // Nichts am Rack geaendert (FL zeichnet beim Abspielen staendig anderswo)? Dann gleich fertig
            const auto known = tracker.locked.found ? tracker.locked.area : juce::Rectangle<int>();
            if (! known.isEmpty() && known == seenArea && known.getRight() <= px.w && known.getBottom() <= px.h && seen.size() == (size_t) known.getWidth() * 4 * (size_t) known.getHeight())
            {
                bool same = true;
                for (int y = 0; y < known.getHeight() && same; ++y)
                    same = std::memcmp (px.data + (size_t) (y + known.getY()) * px.stride + known.getX() * 4, seen.data() + (size_t) y * known.getWidth() * 4, (size_t) known.getWidth() * 4) == 0;
                if (same) return;
            }
            Frame f; f.rack = tracker.update (px, scale);
            if (f.rack.found) makeMask (px, f.rack, f.mask);
            if (tracker.locked.found && tracker.locked.area.getRight() <= px.w && tracker.locked.area.getBottom() <= px.h)
            {
                seenArea = tracker.locked.area; seen.resize ((size_t) seenArea.getWidth() * 4 * (size_t) seenArea.getHeight());
                for (int y = 0; y < seenArea.getHeight(); ++y)
                    std::memcpy (seen.data() + (size_t) y * seenArea.getWidth() * 4, px.data + (size_t) (y + seenArea.getY()) * px.stride + seenArea.getX() * 4, (size_t) seenArea.getWidth() * 4);
            }
            else seen.clear();
            const juce::ScopedLock sl (lock);
            if (hasFrame && frameScale == scale && latest.rack.found == f.rack.found && latest.rack.area == f.rack.area && latest.mask == f.mask) return;
            if (hasFrame && looksLikeScroll (latest.rack, latest.mask, f.rack, f.mask)) scrolled = true;
            latest = std::move (f); frameScale = scale; hasFrame = true; redraw = true;
            triggerAsyncUpdate();
        }
        bool overRack (juce::Point<int> p) const                     // Maus auf dem Rack selbst (nicht auf einem Fenster davor)
        {
            const juce::ScopedLock sl (lock);
            if (! hasFrame || ! latest.rack.found) return false;
            const auto q = ((p - layer->getPosition()).toFloat() * frameScale).toInt();
            if (! juce::isPositiveAndBelow (q.y, (int) latest.rack.allow.size())) return false;
            for (auto& s : latest.rack.allow[(size_t) q.y]) if (q.x >= s.first && q.x < s.second) return true;
            return false;
        }
        void moving()
        {
            movedAt = juce::Time::getMillisecondCounter();
            if (motion || layer == nullptr || ! layer->canAdd()) return;
            motion = true; redraw = true;
            handleUpdateNowIfNeeded(); triggerAsyncUpdate(); handleUpdateNowIfNeeded();
        }
        void handleAsyncUpdate() override
        {
            const auto& s = app.rackBackground;
            if (capture == nullptr) return;
            if (scrolled.exchange (false)) { movedAt = juce::Time::getMillisecondCounter(); if (layer != nullptr && layer->canAdd()) motion = true; }
            if (pictureFile != s.image) { picture = juce::ImageFileFormat::loadFrom (s.image); pictureFile = s.image; artDirty = true; }
            if (host.covers != covers) { covers = host.covers; redraw = true; }
            if (redraw.exchange (false))
            {
                juce::Image shown; float sc = 1.0f; juce::Rectangle<int> a;
                {
                    const juce::ScopedLock sl (lock);
                    if (! hasFrame) return;
                    if (latest.rack.found)
                    {
                        a = latest.rack.area; sc = frameScale;
                        if (artDirty || art.getWidth() != a.getWidth() || art.getHeight() != a.getHeight())
                        { art = renderArt (picture, a.getWidth(), a.getHeight(), s); artDirty = false; shownMoving = false; }
                        // Beim Scrollen bleibt dasselbe Bild einfach stehen, solange kein Fenster davor auf- oder zugeht
                        if (motion && shownMoving && movingAllow == latest.rack.allow && movingCovers == covers) return;
                        shown = motion ? composeMoving (art, latest.rack, 1.0f - s.transparency) : compose (art, latest.mask, 1.0f - s.transparency);
                        shownMoving = motion;
                        if (motion) { movingAllow = latest.rack.allow; movingCovers = covers; }
                    }
                }
                rackInWindow = a.toFloat() / sc;
                if (shown.isValid())
                {
                    if (layer == nullptr) layer = std::make_unique<Layer>();
                    // Fenster und Menues anderer Programme oder von FL, die davor liegen, bleiben frei
                    const auto origin = (rackInWindow + host.bounds.getPosition().toFloat()).toNearestInt().getPosition();
                    std::vector<juce::Rectangle<int>> holes;
                    for (auto& c : covers) holes.push_back (((c - origin).toFloat() * sc).getSmallestIntegerContainer());
                    clearRects (shown, holes);
                    layer->setPicture (shown);
                }
            }
            place();
        }
        void place()
        {
            const bool show = ! rackInWindow.isEmpty() && layer != nullptr;
            state = show ? State::active : State::rackNotVisible;
            if (layer == nullptr) return;
            if (show)
            {
                auto b = (rackInWindow + host.bounds.getPosition().toFloat()).toNearestInt();
                if (layer->getBounds() != b) layer->setBounds (b);
                if (host.covers != covers) { redraw = true; triggerAsyncUpdate(); }
            }
            if (layer->isVisible() != show) layer->setVisible (show);
        }

        AppSettings& app;
        State state = State::off;
        Platform::FLMainWindow host;
        std::unique_ptr<Platform::WindowCapture> capture;
        juce::uint32 captureId = 0, startedAt = 0; juce::Point<int> captureSize;
        juce::CriticalSection lock;
        Tracker tracker;                                              // nur im Aufnahme-Thread (bzw. ohne laufende Aufnahme)
        std::vector<juce::uint8> seen; juce::Rectangle<int> seenArea;
        std::unique_ptr<Platform::ScrollWatch> wheel;
        std::atomic<bool> redraw { false }, scrolled { false };
        bool motion = false, shownMoving = false; juce::uint32 movedAt = 0;
        std::vector<std::vector<std::pair<int, int>>> movingAllow; std::vector<juce::Rectangle<int>> covers, movingCovers;
        Frame latest; bool hasFrame = false; float frameScale = 1.0f;
        juce::Rectangle<float> rackInWindow;
        juce::Image picture, art; juce::File pictureFile; bool artDirty = true;
        std::unique_ptr<Layer> layer;
    };
}
