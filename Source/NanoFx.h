#pragma once
#include <array>
#include <cmath>
#include <functional>
#include <numeric>
#include "NanoStudio.h"
#include "Text.h"

// Grosse Lichtshow fuer den nanoKONTROL2: 53 Effekte, jeder eine reine Rechnung aus Zeit t (Schlaege) und Bildbreite w.
// DIESELBE Rechnung steckt im FL-Skript (fx_...), tests/data/fx_masks.json prueft beide gegeneinander.
// "wide" = groesser als das Geraet: Dinge kommen von draussen, fliegen durch und verschwinden wieder. Mehrere nanos zeigen
// nebeneinander ein gemeinsames Bild.
namespace Nano::Fx
{
    using Lit = std::function<bool (int y, int x)>;
    constexpr int width = 13, gap = 1;
    constexpr double tau = 2.0 * 3.141592653589793;

    inline double rnd (std::initializer_list<long long> numbers)
    {
        juce::uint32 v = 2166136261u;
        for (auto n : numbers) { v = (v ^ (juce::uint32) n) * 16777619u; v ^= v >> 15; v *= 2246822519u; v ^= v >> 13; }
        return v / 4294967296.0;
    }
    struct Turn { long long k; double p; };
    inline Turn turn (double t, double beats) { const double u = t / beats, k = std::floor (u); return { (long long) k, u - k }; }
    inline double frac (double v) { return v - std::floor (v); }
    inline long long fl (double v) { return (long long) std::floor (v); }
    inline int row (double r) { return (int) (r * 3); }
    using Sprite = std::array<const char*, 3>;
    inline bool sprite (const Sprite& s, double left, int x, int y)
    {
        const auto c = fl (x - left);
        return y >= 0 && y < 3 && c >= 0 && c < (long long) std::strlen (s[0]) && s[(size_t) y][c] == '#';
    }
    inline Lit flyby (Sprite s, double t, int w, double speed, bool back, int tail = 0, double on = 0.6)
    {
        const int size = (int) std::strlen (s[0]); const double all = w + size + tail + 6, run = turn (t, all / speed).p * all, left = back ? w + 2 - run : run - size - 2; const auto q = fl (t * 6);
        return [=] (int y, int x)
        {
            if (sprite (s, left, x, y)) return true;
            const double d = back ? x - (left + size) : left - x;
            return 0 < d && d < tail && (y == 1 || d < tail * 0.5) && rnd ({ x, y, q }) < on;
        };
    }
    struct Shot { double at; int row; bool back; };
    inline Lit shots (std::vector<Shot> v, int w, double length)
    {
        return [=] (int y, int x) { for (auto& s : v) { const double d = s.at - (s.back ? w - 1 - x : x); if (y == s.row && 0 <= d && d < length) return true; } return false; };
    }

    // ---------------------------------------------------------------- groesser als das Geraet
    // Abriss: in FL spielt diese Show den Track mit (Smash im Skript), hier laeuft die Vorfuehrung
    struct Wave { double age, y, x; int kind; };
    inline Lit smash (std::vector<Wave> waves, bool isDead, double dead, bool isDrop, double drop, int w)
    {
        const double c = (w - 1) / 2.0; const int spot = (int) c - ((int) c % (width + gap) == width ? 3 : 0);
        auto covered = [waves] (int y, int x)
        {
            int n = 0;
            for (auto& v : waves)
            {
                const double d = std::hypot (x - v.x, (y - v.y) * (v.kind == 0 ? 0.6 : 1.0));
                if (v.kind == 0) n += -1.6 < d - v.age * 14 && d - v.age * 14 < 1.2 ? 1 : 0; else if (v.kind == 1) n += std::abs (d - v.age * 10) < 0.75 && d < 6 ? 1 : 0; else n += v.age < 0.2 && d < 1.1 ? 1 : 0;
            }
            return n;
        };
        return [=] (int y, int x)
        {
            if (isDrop && drop < 2.5)
            {
                if (drop < 0.35) return true;
                const double r = (drop - 0.5) * 12, d = std::hypot (x - c, (y - 1) * 1.4); if (drop < 0.5) return false;
                for (double back : { 0.0, 3.5, 7.0 }) if (std::abs (d - r + back) < 1.0) return true;
                return false;
            }
            if (covered (y, x) > 0) return true;
            if (covered (y, x + 1) > 1 || covered (y, x - 1) > 1 || covered (y + 1, x) > 1 || covered (y - 1, x) > 1) return true;
            if (! isDead) return false;
            if (dead < 8.0) return rnd ({ x, y, 31 }) > dead / 8.0;
            const double p = turn (dead, 2).p; return y == 1 && x == spot && (p < 0.14 || (0.24 < p && p < 0.42));
        };
    }
    inline Lit abriss (double t, int w)
    {
        const double u = turn (t, 32).p * 32, c = (w - 1) / 2.0; const auto last = fl (u * 4); std::vector<Wave> v;
        for (int j = 0; j < 12; ++j)
        {
            const auto s = last - j; if (s < 0) break;
            const double age = u - (double) s / 4.0; const bool kick = s < 64 || s >= 112;
            if (kick && s % 4 == 0) v.push_back ({ age, 1, c, 0 });
            if (s % 4 == 2) v.push_back ({ age, 2, std::floor (rnd ({ s, 1 }) * w), 2 });
            if (kick && s % 8 == 4) v.push_back ({ age, 0, w - 4.0, 1 });
            if (s % 4 == 3 && rnd ({ s, 2 }) < (kick ? 0.6 : 0.25)) v.push_back ({ age, (double) row (rnd ({ s, 3 })), std::floor (rnd ({ s, 4 }) * w), 1 });
        }
        return smash (v, u >= 16 && u < 28, u - 16, u >= 28, u - 28, w);
    }
    inline Lit ostler (double t, int w)
    {
        const double u = turn (t, 16).p * 16, p = frac (u), c = (w - 1) / 2.0; const int part = (int) (u / 4); const auto q = fl (t * 8);
        if (part == 0)
        {
            if (p < 0.3) return [] (int, int) { return true; };
            if (p < 0.5) return [=] (int, int x) { return std::abs (x - c) > (c + 1) * (p - 0.3) * 5; };
            return [=] (int y, int x) { return (x + y + q) % 2 == 0; };
        }
        if (part == 1) { const double f = frac (u * 1.5), at = (w + 3) * (1 - std::abs (2 * f - 1)) - 2; return [=] (int y, int x) { return std::abs (x - at) < 2.6 || (y == q % 3 && x < at) || (y == (q + 1) % 3 && x > at); }; }
        if (part == 2) { const double r = (c + 5) * (p < 0.5 ? p * 2 : 2 - p * 2); return [=] (int y, int x) { const double d = std::hypot (x - c, (y - 1) * 1.4); return p < 0.5 ? d < r : std::abs (d - r) < 1.9; }; }
        if (u < 15) { const double full = 0.3 + (u - 12) / 3.0 * 0.7; return [=] (int y, int x) { return rnd ({ x, y, q }) < full; }; }
        const bool on = p >= 0.25 && std::fmod (p * 4, 1.0) < 0.6; return [=] (int, int) { return on; };
    }
    inline Lit ostler2 (double t, int w)
    {
        static const Sprite s { "###..##.###.#...###.##.", "#.#..#...#..#...##..##.", "###.##...#..###.###.#.#" };
        const double u = turn (t, 16).p * 16, half = std::fmod (u, 8.0); const bool second = u >= 8;
        if (half < 7) { const double left = w - half / 7.0 * (w + (int) std::strlen (s[0])); return [=] (int y, int x) { return sprite (s, left, x, y) != second; }; }
        const double p = half - 7; if (second) { const bool on = std::fmod (p * 4, 1.0) < 0.6; return [=] (int, int) { return on; }; }
        const double f = frac (p * 2), c = (w - 1) / 2.0; return [=] (int, int x) { return std::abs (x - c) >= (c + 1) * (1 - f * 1.3); };
    }
    inline Lit comet (double t, int w)
    {
        auto [k, p] = turn (t, (w + 14) / 7.0); const double head = -2 + p * (w + 14); const int r = row (rnd ({ k, 1 })); const bool back = rnd ({ k, 2 }) < 0.5;
        return [=] (int y, int x) { const double d = head - (back ? w - 1 - x : x); return 0 <= d && d < 7 && (y == r || (d < 1.6 && std::abs (y - r) == 1)); };
    }
    inline Lit comets (double t, int w)
    {
        std::vector<Shot> v; for (int i = 0; i < 5; ++i) { const double speed = 4 + 4 * rnd ({ i, 9 }); auto [k, p] = turn (t + i * 1.7, (w + 10) / speed); v.push_back ({ -2 + p * (w + 10), row (rnd ({ i, k, 1 })), rnd ({ i, k, 2 }) < 0.5 }); }
        return shots (v, w, 3.2);
    }
    inline Lit shock (double t, int w)
    {
        auto [k, p] = turn (t, 6); const double ox = rnd ({ k, 3 }) < 0.5 ? -6 : w + 5, r = p * (w + 13);
        return [=] (int y, int x) { const double d = std::hypot (x - ox, (y - 1) * 1.6); return std::abs (d - r) < 0.8 || std::abs (d - r + 3) < 0.6; };
    }
    inline Lit warp (double t, int w)
    {
        const double c = (w - 1) / 2.0; struct S { double d; int s, r; }; std::vector<S> v;
        for (int i = 0; i < 14; ++i) { auto [k, p] = turn (t + i * 3 / 14.0, 3); v.push_back ({ 0.4 * std::exp (p * std::log ((c + 6) / 0.4)), rnd ({ i, k, 4 }) < 0.5 ? 1 : -1, row (rnd ({ i, k, 5 })) }); }
        return [=] (int y, int x) { for (auto& a : v) { const double d = a.d - (x - c) * a.s; if (y == a.r && 0 <= d && d < 0.6 + a.d * 0.3) return true; } return false; };
    }
    inline Lit monster (double t, int) { return [=] (int y, int x) { return y >= 1 + 2.8 * std::sin (tau * (x / 17.0 - t / 4.0)); }; }
    inline Lit scan (double t, int w) { const double c = (w - 1) / 2.0, at = c + (c + 6) * std::sin (tau * t / 8.0); return [=] (int, int x) { return std::abs (x - at) < 1.7; }; }
    inline Lit ufo (double t, int w) { return flyby ({ "....###....", "..#######..", "#.#.#.#.#.#" }, t, w, 6, (turn (t, (w + 17) / 6.0).k % 2 + 2) % 2 == 1); }
    inline Lit rocket (double t, int w) { return flyby ({ "###..####...", "##########..", "###..####..." }, t, w, 9, false, 7); }
    inline Lit train (double t, int w) { return flyby ({ "#.###..#####.#####.#####", "######.#.#.#.#.#.#.#.#.#", "########################" }, t, w, 6, true); }
    inline Lit crawler (double t, int w) { const double head = -1 + turn (t, (w + 24) / 5.0).p * (w + 24); return [=] (int y, int x) { return 0 <= head - x && head - x < 20 && std::abs (y - (1 + 1.2 * std::sin (0.9 * x - 3 * t))) < 0.62; }; }
    inline Lit saw (double t, int) { return [=] (int y, int x) { return std::abs (y - std::abs (frac ((x + t * 4) / 5.0) * 5 - 2.5) * 0.9) < 0.6; }; }
    inline Lit helix (double t, int) { return [=] (int y, int x) { const double s = 1.25 * std::sin (x * 0.75 - t * 1.6); return std::abs (y - 1 - s) < 0.6 || std::abs (y - 1 + s) < 0.6; }; }
    inline Lit tsunami (double t, int w)
    {
        const double p = turn (t, 8).p, front = -5 + p * 2 * (w + 10), drain = w + 4 - (p * 2 - 1) * (w + 8);
        return [=] (int y, int x) { return p < 0.5 ? x < front - y * 1.4 : (y > (p < 0.6 ? 1.0 : 0.5) && x < drain) || x < drain - 4; };
    }
    inline Lit ball (double t, int w) { const double c = (w - 1) / 2.0, a = std::sin (tau * t / 8.0), xc = c + (c + 5) * a, yc = 1 - 2 * a * a; return [=] (int y, int x) { return std::hypot (x - xc, y - yc) < 2.2; }; }
    inline Lit wheel (double t, int w)
    {
        const double run = turn (t, (w + 18) / 4.0).p * (w + 18), xc = -9 + run, rot = run / 6.0;
        return [=] (int y, int x) { const double d = std::hypot (x - xc, y + 3.5); return std::abs (d - 5.6) < 0.7 || (d < 5.6 && std::abs (std::sin (2.5 * (std::atan2 (y + 3.5, x - xc) - rot))) * d < 1.1); };
    }
    inline Lit search (double t, int w)
    {
        const double c = (w - 1) / 2.0; double ox[2], slope[2]; for (int i = 0; i < 2; ++i) { const int s = i == 0 ? 1 : -1; ox[i] = c - s * c * 0.6; slope[i] = std::tan (0.95 * std::sin (tau * t / 8.0 + s)); }
        return [=] (int y, int x) { return std::abs (x - ox[0] - (6 - y) * slope[0]) < 1.0 || std::abs (x - ox[1] - (6 - y) * slope[1]) < 1.0; };
    }
    inline Lit laser (double t, int w)
    {
        const double c = (w - 1) / 2.0; struct R { double ox, oy, sn, cs; }; std::array<R, 2> rays; const double o[2][3] = { { -4.0, -5.0, 0.0 }, { w + 3.0, 7.0, 2.0 } };
        for (size_t i = 0; i < 2; ++i) { const double aim = c + (c + 5) * std::sin (tau * t / 6.0 + o[i][2]), a = std::atan2 (1 - o[i][1], aim - o[i][0]); rays[i] = { o[i][0], o[i][1], std::sin (a), std::cos (a) }; }
        return [=] (int y, int x) { for (auto& r : rays) if (std::abs ((x - r.ox) * r.sn - (y - r.oy) * r.cs) < 0.62) return true; return false; };
    }
    inline Lit bullets (double t, int w) { std::vector<Shot> v; const auto last = fl (t * 2); for (int j = 0; j < 8; ++j) { const auto n = last - j; v.push_back ({ -2 + (t - n / 2.0) * 13, row (rnd ({ n, 6 })), (n % 2 + 2) % 2 == 1 }); } return shots (v, w, 2.3); }
    inline Lit crash (double t, int w)
    {
        const double c = (w - 1) / 2.0, p = turn (t, 4).p;
        if (p < 0.5) { const double d = (c + 6) * (1 - p * 2); return [=] (int y, int x) { return std::abs (std::abs (x - c) - d) < (y == 1 ? 1.8 : 0.8); }; }
        if (p < 0.56) return [=] (int, int x) { return std::abs (x - c) < 6; };
        const double r = (p - 0.5) * 2 * (c + 9); return [=] (int y, int x) { return std::abs (std::hypot (x - c, (y - 1) * 1.5) - r) < 1.1; };
    }
    inline Lit hole (double t, int w)
    {
        const double c = (w - 1) / 2.0; std::array<double, 3> rings; for (int j = 0; j < 3; ++j) rings[(size_t) j] = (c + 6) * std::pow (1 - turn (t / 4.0 + j / 3.0, 1).p, 1.5); const bool core = turn (t, 1).p < 0.5;
        return [=] (int y, int x) { const double d = std::hypot (x - c, (y - 1) * 1.4); if (core && d < 1.1) return true; for (double r : rings) if (std::abs (d - r) < 0.6) return true; return false; };
    }
    inline Lit meteors (double t, int w)
    {
        std::vector<std::pair<double, double>> v; for (int i = 0; i < 8 + w / 5; ++i) { auto [k, p] = turn (t * (0.3 + 0.25 * rnd ({ i, 1 })) + rnd ({ i, 3 }) * 5, 1); v.push_back ({ rnd ({ i, k }) * (w + 9) - 8 + p * 9, -4 + p * 11 }); }
        return [=] (int y, int x) { for (auto& [rx, ry] : v) if (0 <= ry - y && ry - y < 2.6 && std::abs (x - rx + (ry - y) * 0.82) < 0.6) return true; return false; };
    }
    inline Lit belt (double t, int) { return [=] (int y, int x) { return frac ((x - t * 3 + y * 1.2) / 6.0) < 0.6; }; }
    inline int mod3 (int y) { return (y % 3 + 3) % 3; }
    inline Lit storm (double t, int) { return [=] (int y, int x) { return rnd ({ fl ((x + t * (5 + 3 * mod3 (y))) / 3.0), y }) < 0.36; }; }
    inline Lit traffic (double t, int) { return [=] (int y, int x) { const int s = y % 2 == 0 ? 1 : -1; return frac ((x - s * t * (3 + mod3 (y))) / 7.0) < 0.45; }; }
    inline Lit tornado (double t, int w)
    {
        const double c = (w - 1) / 2.0, xc = c + (c + 3) * std::sin (tau * t / 12.0);
        return [=] (int y, int x) { const double wide = juce::jmax (0.4, 3.2 - y * 1.2), s = std::sin (t * 5 + y * 1.7); return std::abs (x - xc - wide * s) < 0.9 || std::abs (x - xc + wide * s) < 0.6; };
    }
    inline Lit meander (double t, int) { return [=] (int y, int x) { const auto u = (fl (x + t * 4) % 4 + 4) % 4; return u % 2 == 0 || y == (u == 1 ? 0 : 2); }; }
    inline Lit lightning (double t, int w)
    {
        auto [k, p] = turn (t, 2); const bool on = p < 0.1 || (0.15 < p && p < 0.26) || (0.34 < p && p < 0.38), back = rnd ({ k, 8 }) < 0.5; const double front = p < 0.1 ? (p / 0.1) * (w + 2) : w + 2; const auto kk = k;
        return [=] (int y, int x) { const int u = back ? w - 1 - x : x; return on && u < front && (y == row (rnd ({ kk, u })) || rnd ({ kk, u, y }) < 0.12); };
    }

    // ---------------------------------------------------------------- auf dem Geraet
    inline Lit fire (double t, int) { const auto q = fl (t * 4); return [=] (int y, int x) { return 2 - y < 3.4 * (0.25 + 0.75 * rnd ({ x, q })) - 0.6; }; }
    inline Lit matrix (double t, int) { return [=] (int y, int x) { auto [k, p] = turn (t * (1.5 + 1.5 * rnd ({ x })) / 5.0 + rnd ({ x, 7 }), 1); const double d = -1 + p * 6.5 - y; return rnd ({ x, k }) < 0.8 && 0 <= d && d < 1.9; }; }
    inline Lit sparks (double t, int) { const auto q = fl (t * 4); return [=] (int y, int x) { return rnd ({ x, y, q }) < 0.2; }; }
    inline Lit bars (double t, int) { auto [k, p] = turn (t, 1); const auto kk = k; const auto pp = p; return [=] (int y, int x) { return 2 - y < 3.6 * rnd ({ x, kk }) * (1 - 0.75 * pp) - 0.3; }; }
    inline Lit ekg (double t, int w) { auto [k, p] = turn (t, 4); const double at = p * (w + 9); const auto kk = k; return [=] (int y, int x) { const auto u = ((x + kk * 2) % 6 + 6) % 6; return 0 <= at - x && at - x < 9 && y == (u == 3 ? 0 : u == 4 ? 2 : 1); }; }
    inline Lit disco (double t, int) { const auto q = fl (t * 2); return [=] (int y, int x) { return rnd ({ x / 2, y, q }) < 0.38; }; }
    inline Lit checker (double t, int) { const auto q = fl (t * 2); return [=] (int y, int x) { return (x + y + q) % 2 == 0; }; }
    inline Lit orbit (double t, int)
    {
        static const std::vector<std::pair<int, int>> ring = [] { std::vector<std::pair<int, int>> r; for (int x = 5; x < 13; ++x) r.push_back ({ 0, x }); r.push_back ({ 1, 12 }); for (int x = 12; x >= 0; --x) r.push_back ({ 2, x }); r.push_back ({ 1, 0 }); return r; }();
        const auto n = (long long) ring.size(), at = fl (t * 6);
        return [=] (int y, int x) { for (long long a : { 0LL, n / 2 }) for (int b = 0; b < 4; ++b) if (ring[(size_t) (((at + a - b) % n + n) % n)] == std::make_pair (y, x)) return true; return false; };
    }
    inline Lit stack (double t, int) { auto [k, q] = turn (t, 1); const int n = (int) ((k % 15 + 15) % 15); const double p = q; if (n >= 13) return [=] (int, int) { return p < 0.5; }; return [=] (int, int x) { return x > 12 - n || std::abs (x - p * (12 - n)) < 0.7; }; }
    inline Lit bounce (double t, int) { const double u = turn (t, 8).p * 2, bx = 12 * (u < 1 ? u : 2 - u), by = 2.2 - 2.4 * std::abs (std::sin (tau / 2 * t)); return [=] (int y, int x) { return std::abs (x - bx) < 1.1 && std::abs (y - by) < 0.75; }; }
    inline Lit siren (double t, int) { auto [k, p] = turn (t, 1); const bool on = std::fmod (p, 0.5) < 0.25, left = k % 2 == 0; return [=] (int, int x) { return on && (x < 6.5) == left; }; }
    inline Lit pump (double t, int) { const double p = 1 - turn (t, 1).p, r = 7.5 * p * p; return [=] (int, int x) { return std::abs (x - 6) < r; }; }
    inline Lit curtain (double t, int) { const double g = 7.2 * (0.5 - 0.5 * std::cos (tau * t / 8.0)); return [=] (int, int x) { return std::abs (x - 6) >= g; }; }
    inline Lit spiral (double t, int) { return [=] (int y, int x) { return frac (std::atan2 ((y - 1) * 1.5, (double) (x - 6)) / tau + std::hypot (x - 6, y - 1) / 5.0 - t / 3.0) < 0.38; }; }
    inline Lit plasma (double t, int) { return [=] (int y, int x) { return std::sin (x * 0.7 + t) + std::sin (y * 1.3 - t * 0.8) + std::sin ((x + y) * 0.5 + t * 1.3) > 0.55; }; }
    inline Lit domino (double t, int) { const double p = turn (t, 8).p * 2; return [=] (int y, int x) { return p < 1 ? x < p * 14 - (2 - y) * 0.7 : x >= (p - 1) * 14 - (2 - y) * 0.7; }; }
    inline Lit twins (double t, int) { const double a = 6.4 * std::sin (tau * t / 4.0); return [=] (int, int x) { return std::abs (x - 6 - a) < 0.9 || std::abs (x - 6 + a) < 0.9; }; }
    inline Lit buildup (double t, int)
    {
        const double u = turn (t, 8).p * 8; if (u < 6) { const double v = frac (u * (1 + u * 0.12)); return [=] (int, int x) { return v < 0.5 && std::abs (x - 6) <= 1 + u; }; }
        const bool on = u >= 7 && std::fmod (u * 2, 1.0) < 0.6; return [=] (int, int) { return on; };
    }
    inline Lit tekk (double t, int) { const double p = turn (t, 1).p; const auto q = fl (t * 4); if (p < 0.5) return [=] (int, int x) { return std::abs (x - 6) >= 7 * p * 2; }; return [=] (int y, int x) { return y == 0 && (x + q) % 2 == 0; }; }
    inline Lit mill (double t, int) { const double s = std::sin (t * 1.2), c = std::cos (t * 1.2); return [=] (int y, int x) { return std::abs ((x - 6) * s - (y - 1) * 2.2 * c) < 0.95; }; }
    inline Lit zip (double t, int) { const double p = turn (t, 8).p * 2, at = 14 * (p < 1 ? p : 2 - p); return [=] (int y, int x) { return x < at ? y == 1 : y != 1 && (x + y / 2) % 2 == 0; }; }
    inline Lit breathe (double t, int) { const double r = 8 * (0.5 - 0.5 * std::cos (tau * t / 8.0)); return [=] (int y, int x) { return std::hypot (x - 6, (y - 1) * 1.6) < r; }; }
    inline Lit hearts (double t, int)
    {
        const double p = turn (t, 2).p; const Sprite s = p < 0.12 || (0.22 < p && p < 0.4) ? Sprite { ".##..##.", "########", "..####.." } : Sprite { "........", "..#..#..", "...##..." };
        return [=] (int y, int x) { return sprite (s, 5, x, y); };
    }

    // ---------------------------------------------------------------- Liste
    struct Info { const char* code; const char* label; bool wide; Lit (*make) (double t, int w); };
    inline const std::vector<Info>& all()                                        // Reihenfolge wie FX_NAMES im Skript
    {
        static const std::vector<Info> v {
            { "ABRISS", "Abriss (spielt deinen Track mit)", true, abriss }, { "OSTLER", "Ostler 1", true, ostler }, { "OSTLER2", "Ostler 2", true, ostler2 },
            { "COMET", "Komet", true, comet }, { "COMETS", "Kometenschauer", true, comets }, { "SHOCK", "Schockwelle", true, shock }, { "WARP", "Warp-Tunnel", true, warp }, { "MONSTER", "Monsterwelle", true, monster },
            { "SCAN", "Riesen-Scanner", true, scan }, { "UFO", "UFO-Überflug", true, ufo }, { "ROCKET", "Rakete", true, rocket }, { "TRAIN", "Güterzug", true, train }, { "CRAWLER", "Riesenraupe", true, crawler }, { "SAW", "Sägezahn", true, saw },
            { "HELIX", "Doppelhelix", true, helix }, { "TSUNAMI", "Tsunami", true, tsunami }, { "BALL", "Abrissbirne", true, ball }, { "WHEEL", "Riesenrad", true, wheel }, { "SEARCH", "Suchscheinwerfer", true, search },
            { "LASER", "Laser von außen", true, laser }, { "BULLETS", "Dauerfeuer", true, bullets }, { "CRASH", "Zusammenstoß", true, crash }, { "HOLE", "Schwarzes Loch", true, hole }, { "METEORS", "Meteoriten", true, meteors },
            { "BELT", "Fließband", true, belt }, { "STORM", "Sturm", true, storm }, { "TRAFFIC", "Gegenverkehr", true, traffic }, { "TORNADO", "Tornado", true, tornado }, { "MEANDER", "Endlos-Schlange", true, meander },
            { "LIGHTNING", "Blitzeinschlag", true, lightning },
            { "FIRE", "Feuer", false, fire }, { "MATRIX", "Matrix-Regen", false, matrix }, { "SPARKS", "Funkenflug", false, sparks }, { "BARS", "Equalizer", false, bars }, { "EKG", "EKG", false, ekg }, { "DISCO", "Discokugel", false, disco },
            { "CHECKER", "Schachbrett", false, checker }, { "ORBIT", "Umlaufbahn", false, orbit }, { "STACK", "Stapeln", false, stack }, { "BOUNCE", "Flummi", false, bounce }, { "SIREN", "Blaulicht", false, siren },
            { "PUMP", "Kick-Pumpe", false, pump }, { "CURTAIN", "Vorhang", false, curtain }, { "SPIRAL", "Spirale", false, spiral }, { "PLASMA", "Plasma", false, plasma }, { "DOMINO", "Domino", false, domino },
            { "TWINS", "Doppel-Scanner", false, twins }, { "BUILDUP", "Build-up & Drop", false, buildup }, { "TEKK", "Tekk-Stampfer", false, tekk }, { "MILL", "Windmühle", false, mill }, { "ZIP", "Reißverschluss", false, zip },
            { "BREATHE", "Atmen", false, breathe }, { "HEARTS", "Herz", false, hearts } };
        return v;
    }
    inline const Info* find (const juce::String& code) { for (auto& i : all()) if (code.equalsIgnoreCase (i.code)) return &i; return nullptr; }
    inline bool isMix (const juce::String& code) { return code.equalsIgnoreCase ("MIX") || code.equalsIgnoreCase ("MIXWIDE"); }
    inline bool isCode (const juce::String& code) { return isMix (code) || find (code) != nullptr; }
    inline juce::String label (const juce::String& code)
    {
        if (code.equalsIgnoreCase ("MIX")) return de ("Mega-Mix (alle neuen)"); if (code.equalsIgnoreCase ("MIXWIDE")) return de ("Mix über den Rand hinaus");
        auto* i = find (code); return i != nullptr ? de (i->label) : juce::String();
    }
    inline const Info& mix (const juce::String& kind, long long slot)
    {
        std::vector<int> order; for (int i = 0; i < (int) all().size(); ++i) if (all()[(size_t) i].wide || ! kind.equalsIgnoreCase ("MIXWIDE")) order.push_back (i);
        const auto n = (long long) order.size(), k = slot / n; std::sort (order.begin(), order.end(), [k] (int a, int b) { const double x = rnd ({ k, a, 77 }), y = rnd ({ k, b, 77 }); return x < y || (juce::exactlyEqual (x, y) && a < b); });
        return all()[(size_t) order[(size_t) (slot % n)]];
    }
    inline Studio::Mask mask (const Info& i, double t, int w = width, int offset = 0)
    {
        auto lit = i.make (t, i.wide ? w : width); if (! i.wide) offset = 0;
        Studio::Mask m = 0; for (int l = 0; l < 30; ++l) if (lit (Studio::rowOf (l), Studio::colOf (l) + offset)) m |= (Studio::Mask) 1 << l;
        return m;
    }
    // Was laeuft zur Zeit "beats"? nullptr = kurz dunkel zwischen zwei Effekten im Mix. t = Zeit im Effekt
    inline const Info* playing (const juce::String& code, double beats, int slotBeats, double speed, double& t)
    {
        if (! isMix (code)) { t = beats * speed; return find (code); }
        const auto slot = fl (beats / slotBeats); t = beats - (double) slot * slotBeats; if (slotBeats - t < 0.3) return nullptr;
        t *= speed; return &mix (code, slot);
    }
}
