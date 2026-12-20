#pragma once
#include <JuceHeader.h>
#include "Theme.h"
#include <array>
#include <cmath>

// Spezial-Effekte: Multichrome (dunkler Flip-Flop-Lack, Farbwechsel violett -> blau -> tuerkis -> gruen -> gold),
// Holo Galaxy (Spiralgalaxie in holografischen Folienfarben mit funkelnden Sternen) und
// Liquid Glass (schwebende Glastropfen, die das Club-Licht dahinter brechen - fuer das LIVEGIG-Theme).
// Dieselben Formeln laufen als Standbild (FL-Hintergrund, Vorschau) und animiert im Browser (Startbildschirm,
// FL-Hintergrund unter Windows, Video-Ebene ueber FL auf dem Mac).
namespace HoloFx
{
    enum class Effect { none, multichrome, holo, glass, chrome, laser, tunnel, plasma, oil, aurora, grid, lava, bass };
    constexpr int effectCount = 12;
    inline Effect byIndex (int i) { return (i >= 1 && i <= effectCount) ? (Effect) i : Effect::none; }

    inline const char* keyOf (Effect e)
    {
        static const char* k[] = { "", "multichrome", "holo", "glass", "chrome", "laser", "tunnel", "plasma", "oil", "aurora", "grid", "lava", "bass" };
        return k[juce::jlimit (0, effectCount, (int) e)];
    }

    inline juce::String nameOf (Effect e)
    {
        static const char* n[] = { "", "Multichrome", "Holo Galaxy", "Liquid Glass", "Flüssiges Chrom", "Laser Bunker", "Tunnel 666",
                                   "Plasma Rave", "Ölfilm", "Nordlicht", "Neon Raster", "Lava Bude", "Bass Welle" };
        return juce::String::fromUTF8 (n[juce::jlimit (0, effectCount, (int) e)]);
    }

    // Quelle: "otfx:<name>" oder "otfx:<name>@<tempo>" oder "otfx:<name>@<tempo>@<farbe>,<farbe>,..." (Hex, eigene Farben)
    inline juce::String sourceFor (Effect e, float speed = 1.0f, const juce::Array<juce::Colour>& colours = {})
    {
        if (e == Effect::none) return {};
        juce::String s = juce::String ("otfx:") + keyOf (e);
        if (std::abs (speed - 1.0f) > 0.001f || ! colours.isEmpty()) s << "@" << juce::String (speed, 2);
        if (! colours.isEmpty())
        {
            juce::StringArray hex;
            for (auto& c : colours) hex.add (c.toDisplayString (false));
            s << "@" << hex.joinIntoString (",");
        }
        return s;
    }

    inline Effect fromSource (const juce::String& s)
    {
        auto t = s.trim();
        if (! t.startsWithIgnoreCase ("otfx:")) return Effect::none;
        auto key = t.substring (5).upToFirstOccurrenceOf ("@", false, false);
        for (int i = 1; i <= effectCount; ++i)
            if (key.equalsIgnoreCase (keyOf ((Effect) i))) return (Effect) i;
        return Effect::none;
    }

    inline float speedOf (const juce::String& s)
    {
        auto parts = juce::StringArray::fromTokens (s.trim(), "@", "");
        return parts.size() > 1 ? juce::jlimit (0.1f, 4.0f, parts[1].getFloatValue()) : 1.0f;
    }

    struct Rgb { float r, g, b; };

    inline const std::vector<Rgb>& palette (Effect e)
    {
        static const std::vector<std::vector<Rgb>> all {
            {},
            { { 0.42f, 0.00f, 1.00f }, { 0.13f, 0.31f, 1.00f }, { 0.00f, 0.82f, 0.88f }, { 0.36f, 1.00f, 0.42f }, { 1.00f, 0.77f, 0.00f }, { 1.00f, 0.16f, 0.54f } },
            { { 1.00f, 0.35f, 0.80f }, { 0.62f, 0.45f, 1.00f }, { 0.30f, 0.85f, 1.00f }, { 0.35f, 1.00f, 0.72f }, { 1.00f, 0.95f, 0.40f }, { 1.00f, 0.55f, 0.45f } },
            { { 0.85f, 0.97f, 1.00f }, { 0.18f, 0.90f, 1.00f }, { 0.95f, 0.95f, 1.00f }, { 1.00f, 0.30f, 0.80f } },
            { { 0.85f, 0.88f, 0.95f }, { 0.55f, 0.65f, 0.90f }, { 0.95f, 0.90f, 0.85f }, { 0.70f, 0.75f, 0.82f } },        // Chrom
            { { 1.00f, 0.08f, 0.30f }, { 0.10f, 1.00f, 0.40f }, { 0.20f, 0.50f, 1.00f }, { 1.00f, 0.10f, 0.90f }, { 1.00f, 0.90f, 0.10f } },   // Laser
            { { 0.95f, 0.02f, 0.20f }, { 0.55f, 0.00f, 0.65f }, { 1.00f, 0.35f, 0.00f }, { 0.20f, 0.00f, 0.45f } },        // Tunnel
            { { 0.90f, 0.00f, 0.60f }, { 0.30f, 0.00f, 1.00f }, { 0.00f, 0.80f, 1.00f }, { 0.00f, 1.00f, 0.40f }, { 1.00f, 0.90f, 0.00f } },   // Plasma
            { { 0.42f, 0.00f, 1.00f }, { 0.00f, 0.82f, 0.88f }, { 1.00f, 0.77f, 0.00f }, { 1.00f, 0.16f, 0.54f } },        // Oelfilm (Tonung)
            { { 0.10f, 1.00f, 0.50f }, { 0.10f, 0.60f, 1.00f }, { 0.60f, 0.20f, 1.00f }, { 1.00f, 0.30f, 0.60f } },        // Nordlicht
            { { 1.00f, 0.10f, 0.60f }, { 0.10f, 0.90f, 1.00f }, { 0.60f, 0.20f, 1.00f }, { 1.00f, 0.60f, 0.10f } },        // Neon Raster
            { { 0.05f, 0.00f, 0.00f }, { 0.60f, 0.00f, 0.00f }, { 1.00f, 0.25f, 0.00f }, { 1.00f, 0.70f, 0.10f }, { 1.00f, 1.00f, 0.60f } },   // Lava
            { { 0.00f, 1.00f, 0.80f }, { 1.00f, 0.10f, 0.60f }, { 0.60f, 0.30f, 1.00f }, { 1.00f, 0.90f, 0.20f }, { 0.20f, 0.60f, 1.00f } } }; // Bass
        return all[(size_t) juce::jlimit (1, effectCount, (int) e)];
    }

    // Eigene Farben aus der Quelle (falls angegeben), sonst die Farben des Effekts
    inline std::vector<Rgb> paletteFor (const juce::String& source)
    {
        auto parts = juce::StringArray::fromTokens (source.trim(), "@", "");
        if (parts.size() > 2)
        {
            std::vector<Rgb> p;
            for (auto& h : juce::StringArray::fromTokens (parts[2], ",", ""))
                if (h.trim().isNotEmpty()) { auto c = juce::Colour::fromString (h.trim().length() == 6 ? "ff" + h.trim() : h.trim()); p.push_back ({ c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue() }); }
            if (p.size() >= 2) return p;
        }
        return palette (fromSource (source));
    }

    inline Rgb sample (const std::vector<Rgb>& p, float t)
    {
        float n = (float) p.size();
        t = t - std::floor (t);
        float x = t * n;
        int i = (int) x;
        float f = x - (float) i;
        f = f * f * (3.0f - 2.0f * f);
        const auto& a = p[(size_t) i % p.size()];
        const auto& b = p[(size_t) (i + 1) % p.size()];
        return { a.r + (b.r - a.r) * f, a.g + (b.g - a.g) * f, a.b + (b.b - a.b) * f };
    }
    inline Rgb sample (Effect e, float t) { return sample (palette (e), t); }

    inline float hash (int x, int y)
    {
        unsigned h = (unsigned) x * 374761393u + (unsigned) y * 668265263u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return (float) ((h ^ (h >> 16)) & 0xffff) / 65535.0f;
    }

    inline float vnoise (float x, float y)
    {
        int ix = (int) std::floor (x), iy = (int) std::floor (y);
        float fx = x - (float) ix, fy = y - (float) iy;
        fx = fx * fx * (3.0f - 2.0f * fx); fy = fy * fy * (3.0f - 2.0f * fy);
        float a = hash (ix, iy), b = hash (ix + 1, iy), c = hash (ix, iy + 1), d = hash (ix + 1, iy + 1);
        return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
    }

    inline float fbm (float x, float y)
    {
        return 0.5f * vnoise (x, y) + 0.3f * vnoise (x * 2.03f + 5.2f, y * 2.03f + 1.3f) + 0.2f * vnoise (x * 4.1f + 2.7f, y * 4.1f + 8.1f);
    }

    // Liquid-Glass-Hintergrund: dunkler Club, zwei weiche Lichter
    inline Rgb glassBack (float u, float v, float T)
    {
        float x1 = 0.25f + 0.1f * std::sin (T * 0.07f), y1 = 0.3f + 0.08f * std::cos (T * 0.05f);
        float x2 = 0.78f + 0.08f * std::cos (T * 0.06f), y2 = 0.72f + 0.1f * std::sin (T * 0.08f);
        float d1 = ((u - x1) * 1.6f) * ((u - x1) * 1.6f) + (v - y1) * (v - y1);
        float d2 = ((u - x2) * 1.6f) * ((u - x2) * 1.6f) + (v - y2) * (v - y2);
        float l1 = std::exp (-d1 * 5.0f) * 0.45f, l2 = std::exp (-d2 * 5.0f) * 0.4f;
        return { 0.018f + 0.10f * l1 + 0.95f * l2, 0.02f + 0.85f * l1 + 0.12f * l2, 0.035f + 1.0f * l1 + 0.75f * l2 };
    }

    // Farbe an Stelle (u, v) zur Zeit T - dieselben Formeln laufen in der JavaScript-Version unten
    inline Rgb pixel (Effect e, const std::vector<Rgb>& P, float u, float v, float T, float dim)
    {
        if (e == Effect::holo)
        {
            // Holo-Galaxie: Spiralarme in Regenbogen-Folienfarben, Nebel, heller Kern
            float ax = (u - 0.5f) * 1.6f, ay = v - 0.5f;
            float r = std::sqrt (ax * ax + ay * ay), a = std::atan2 (ay, ax);
            float n = fbm (u * 4.0f + T * 0.02f, v * 4.0f - T * 0.01f);
            float arms = std::pow (0.5f + 0.5f * std::cos (2.0f * (a - 3.2f * std::log (r + 0.06f)) - T * 0.15f + n * 1.5f), 2.5f);
            float dens = arms * std::exp (-r * 2.6f) * 1.5f * (0.45f + 0.9f * n) + std::exp (-r * 12.0f) * 1.1f + 0.12f * n * n;
            auto c = sample (P, a / 6.2832f + r * 1.5f + n * 0.4f + T * 0.02f);
            float core = std::exp (-r * 18.0f) * 0.8f;
            float k = dim * 1.4f * dens;
            return { 0.015f + c.r * k + core * dim, 0.01f + c.g * k + core * dim, 0.04f + c.b * k + core * dim };
        }
        if (e == Effect::glass)
        {
            // Liquid Glass: Glas-Tropfen, die langsam schweben, das Licht dahinter brechen und Kanten-Glanz haben
            float f = 0.0f, gx = 0.0f, gy = 0.0f, glint = 0.0f;
            for (int i = 0; i < 6; ++i)
            {
                float fi = (float) i;
                float cx = 0.5f + 0.36f * std::sin (T * 0.05f * (fi + 1.0f) + fi * 1.7f);
                float cy = 0.5f + 0.3f * std::cos (T * 0.04f * (fi + 2.0f) + fi * 2.3f);
                float rr = 0.08f + 0.03f * (float) (i % 3);
                float dx = (u - cx) * 1.6f, dy = v - cy;
                float d2 = dx * dx + dy * dy + 1e-4f;
                f += rr * rr / d2;
                gx += -2.0f * rr * rr * dx / (d2 * d2);
                gy += -2.0f * rr * rr * dy / (d2 * d2);
                float qx = dx / rr + 0.38f, qy = dy / rr + 0.42f;                 // Glanzpunkt oben links
                glint += std::exp (-(qx * qx + qy * qy) * 9.0f);
            }
            float gl = std::sqrt (gx * gx + gy * gy) + 1e-5f;
            float nx = gx / gl, ny = gy / gl;
            float inside = juce::jlimit (0.0f, 1.0f, (f - 0.94f) / 0.12f);
            float rim = std::exp (-std::pow ((f - 1.0f) * 4.0f, 2.0f)) * juce::jlimit (0.0f, 1.0f, (gl - 6.0f) / 8.0f);   // keine Spitzen zwischen Tropfen
            float edge = juce::jlimit (0.0f, 1.0f, 1.0f / f);                     // 1 am Rand, 0 in der Mitte
            auto b = glassBack (u, v, T);
            auto br = glassBack (u + nx * 0.09f * edge, v + ny * 0.09f * edge, T);
            float spec = std::pow (juce::jmax (0.0f, nx * 0.6f + ny * 0.8f), 4.0f);
            float hl = rim * (0.15f + 0.85f * spec) * 0.75f + inside * juce::jmin (1.0f, glint) * 0.22f;
            auto mixc = [&] (float bb, float rb) { return (bb * (1.0f - inside) + (rb * 1.25f + 0.035f) * inside + hl) * dim * 1.6f; };
            return { mixc (b.r, br.r), mixc (b.g, br.g), mixc (b.b, br.b) };
        }
        auto fract = [] (float x) { return x - std::floor (x); };
        auto clamp01 = [] (float x) { return juce::jlimit (0.0f, 1.0f, x); };
        if (e == Effect::chrome)
        {
            // Fluessiges Chrom: verlaufende Spiegelbaender, die sich wie Quecksilber bewegen
            float n = fbm (u * 3.0f + T * 0.05f, v * 3.0f - T * 0.04f);
            float w = std::sin ((u * 1.4f + v + n * 2.2f) * 9.0f + T * 0.5f);
            float ch = 0.5f + 0.5f * w;
            float k = dim * (0.06f + 0.8f * std::pow (ch, 3.0f));
            float sp = std::pow (ch, 40.0f) * 0.4f * dim;
            auto c = sample (P, n + T * 0.02f);
            return { k * (0.7f + 0.3f * c.r) + sp, k * (0.7f + 0.3f * c.g) + sp, k * (0.7f + 0.3f * c.b) + sp };
        }
        if (e == Effect::laser)
        {
            // Laser Bunker: Laserfaecher von unten durch Club-Nebel
            float haze = fbm (u * 3.0f + T * 0.08f, v * 2.0f - T * 0.05f);
            float dx = (u - 0.5f) * 1.78f, dy = 1.05f - v;
            float ang = std::atan2 (dx, dy);
            float r = 0.0f, g = 0.0f, b = 0.0f;
            for (int i = 0; i < 7; ++i)
            {
                float fi = (float) i;
                float ai = -1.1f + 2.2f * fi / 6.0f + 0.35f * std::sin (T * 0.6f + fi * 1.3f);
                float d = ang - ai;
                float beam = std::exp (-d * d * 900.0f) * (0.35f + 0.65f * haze) * std::exp (-dy * 0.6f);
                auto c = sample (P, fi / 7.0f + T * 0.03f);
                r += c.r * beam; g += c.g * beam; b += c.b * beam;
            }
            float fog = haze * haze * 0.12f;
            return { (r * 1.6f + fog * 0.5f) * dim * 1.6f, (g * 1.6f + fog * 0.4f) * dim * 1.6f, (b * 1.6f + fog * 0.8f) * dim * 1.6f };
        }
        if (e == Effect::tunnel)
        {
            // Tunnel 666: Ringe fliegen auf dich zu, Puls auf 150 BPM
            float ax = (u - 0.5f) * 1.78f, ay = v - 0.5f;
            float r = std::sqrt (ax * ax + ay * ay), a = std::atan2 (ay, ax);
            float z = 0.35f / (r + 0.02f) + T * 1.5f;
            float rings = std::pow (0.5f + 0.5f * std::cos (z * 6.2832f), 8.0f);
            float spokes = std::pow (0.5f + 0.5f * std::cos (a * 6.0f + T * 0.3f), 20.0f) * 0.3f;
            float pulse = std::exp (-fract (T * 2.5f) * 6.0f);
            float k = (rings * (0.4f + 0.6f * pulse) + spokes) * (1.0f - std::exp (-r * 30.0f)) * dim * 1.8f;
            auto c = sample (P, z * 0.05f);
            return { c.r * k, c.g * k, c.b * k };
        }
        if (e == Effect::plasma)
        {
            float qx = (u - 0.5f) * 16.0f, qy = (v - 0.5f) * 9.0f;
            float p = std::sin (u * 10.0f + T) + std::sin (v * 8.0f - T * 1.3f) + std::sin ((u + v) * 7.0f + T * 0.7f)
                    + std::sin (std::sqrt (qx * qx + qy * qy) * 1.2f - T);
            auto c = sample (P, p * 0.125f + T * 0.03f);
            float k = dim * (0.5f + 0.5f * std::sin (p * 3.1416f)) * 1.3f;
            return { c.r * k, c.g * k, c.b * k };
        }
        if (e == Effect::oil)
        {
            // Oelfilm: schillernde Interferenzfarben wie Oel auf nassem Asphalt
            float n = fbm (u * 2.5f + T * 0.03f, v * 2.5f + T * 0.02f);
            float th = n * 3.0f + (u - v) * 0.6f + T * 0.02f;
            float dk = std::pow (fbm (u * 6.0f, v * 6.0f - T * 0.05f), 2.0f);
            float k = dim * (0.15f + 1.1f * dk);
            auto c = sample (P, n * 0.5f);
            auto f = [&] (float o, float tint) { return (0.5f + 0.5f * std::cos (6.2832f * (th + o))) * k * (0.75f + 0.25f * tint); };
            return { f (0.0f, c.r), f (0.33f, c.g), f (0.67f, c.b) };
        }
        if (e == Effect::aurora)
        {
            float r = 0.01f, g = 0.015f + 0.04f * v, b = 0.05f + 0.05f * v;
            for (int i = 0; i < 3; ++i)
            {
                float fi = (float) i;
                float y0 = 0.3f + 0.1f * fi + 0.08f * std::sin (u * 3.0f + T * 0.2f + fi) + 0.05f * fbm (u * 5.0f + T * 0.1f, fi * 3.0f);
                float wdt = 0.05f + 0.03f * fi;
                float dv = (v - y0) / wdt;
                float band = std::exp (-dv * dv) * (dv > 0 ? 1.0f : 0.6f);
                float rays = 0.55f + 0.45f * vnoise (u * 40.0f, T * 0.5f + fi * 7.0f);
                auto c = sample (P, fi * 0.3f + u * 0.2f + T * 0.01f);
                float k = band * rays * dim * 1.5f;
                r += c.r * k; g += c.g * k; b += c.b * k;
            }
            float st = hash ((int) (u * 600.0f), (int) (v * 340.0f)) > 0.997f ? 0.6f * (1.0f - v) : 0.0f;
            return { r + st, g + st, b + st };
        }
        if (e == Effect::grid)
        {
            // Neon Raster: Sonne mit Streifen, perspektivisches Gitter, das auf dich zufaehrt
            const float hz = 0.58f;
            if (v < hz)
            {
                auto sky = sample (P, 0.15f + v * 0.6f + T * 0.03f);
                float k = dim * 0.25f * (v / hz);
                float sx = (u - 0.5f) * 1.78f, sy = v - 0.36f;
                float sr = std::sqrt (sx * sx + sy * sy);
                float sun = sr < 0.2f ? 1.0f : std::exp (-(sr - 0.2f) * 18.0f) * 0.5f;
                float stripe = (v > 0.38f && fract ((v - 0.38f) * 40.0f) < (v - 0.38f) * 4.5f) ? 0.0f : 1.0f;
                auto sc = sample (P, 0.6f - v);
                float s2 = sun * stripe * dim * 1.6f * (0.8f + 0.2f * std::sin (T * 1.7f));
                return { sky.r * k + sc.r * s2, sky.g * k + sc.g * s2, sky.b * k + sc.b * s2 };
            }
            float d = v - hz + 0.001f;
            float z = 0.12f / d;
            float x = (u - 0.5f) * z * 8.0f + std::sin (T * 0.25f) * 1.5f;
            float gz = std::abs (fract (z * 2.0f + T * 0.8f) - 0.5f), gx = std::abs (fract (x) - 0.5f);
            float gl = std::exp (-std::pow ((0.5f - gz) / (0.015f + 0.06f * d), 2.0f)) + std::exp (-std::pow ((0.5f - gx) / (0.03f + 0.02f * z), 2.0f));
            auto c = sample (P, 0.0f + x * 0.02f);
            float k = clamp01 (gl) * dim * 1.7f * clamp01 (d * 6.0f);
            return { 0.02f + c.r * k, 0.01f + c.g * k, 0.04f + c.b * k };
        }
        if (e == Effect::lava)
        {
            float q = fbm (u * 3.0f, v * 3.0f + T * 0.08f);
            float n = fbm (u * 3.0f + q * 2.0f, v * 3.0f + q * 2.0f - T * 0.1f);
            float heat = clamp01 (std::pow (n, 3.5f) * 3.0f);
            auto c = sample (P, heat * 0.78f);
            float k = dim * 1.1f;
            return { c.r * k, c.g * k, c.b * k };
        }
        if (e == Effect::bass)
        {
            // Bass Welle: Oszilloskop-Linien, die im Kick-Takt (150 BPM) springen
            float pulse = 0.45f + 0.55f * std::exp (-fract (T * 2.5f) * 5.0f);
            float env = std::sin (u * 3.1416f);
            float r = 0.01f, g = 0.01f, b = 0.02f;
            for (int i = 0; i < 5; ++i)
            {
                float fi = (float) i;
                float y = 0.5f + 0.2f * std::sin (u * 12.0f * (1.0f + fi * 0.3f) + T * 2.0f * (1.0f + fi * 0.2f)) * env * pulse * (1.0f - fi * 0.12f);
                float dv = v - y;
                float gl = std::exp (-dv * dv * 3600.0f) + 0.3f * std::exp (-dv * dv * 144.0f);
                auto c = sample (P, fi / 5.0f + T * 0.02f);
                float k = gl * dim * 1.5f;
                r += c.r * k; g += c.g * k; b += c.b * k;
            }
            return { r, g, b };
        }
        // Multichrome: fast schwarzer Lack, der je nach Winkel in den Farben aufblitzt
        float t = 0.45f * (u * 1.1f - v * 0.6f) + 0.1f * std::sin (4.0f * v + 2.0f * u + T * 0.4f) + T * 0.025f;
        auto c = sample (P, t * 1.3f);
        float flip = 0.5f + 0.5f * std::sin ((u * 2.0f - v) * 5.0f + std::sin (v * 4.0f) * 1.2f - T * 0.6f);
        float shine = 0.18f + 0.82f * std::pow (flip, 1.6f);
        float spec = std::pow (flip, 22.0f) * 0.5f;
        float vig = 1.0f - 0.6f * ((u - 0.5f) * (u - 0.5f) + (v - 0.5f) * (v - 0.5f)) * 2.2f;
        float k = dim * vig * shine;
        return { c.r * k + spec, c.g * k + spec, c.b * k + spec };
    }

    inline Rgb pixel (Effect e, float u, float v, float T, float dim) { return pixel (e, palette (e), u, v, T, dim); }

    inline juce::uint8 byte (float v) { return (juce::uint8) juce::jlimit (0, 255, (int) (v * 255.0f + 0.5f)); }

    // Logo, gefuellt mit dem Effekt (fuer Hintergrundbild und Vorschau)
    inline void drawLogo (juce::Graphics& g, juce::Rectangle<float> area, Effect e, const std::vector<Rgb>* pal = nullptr)
    {
        auto logo = Theme::logo();
        if (! logo.isValid()) return;
        auto fit = juce::RectanglePlacement (juce::RectanglePlacement::centred).appliedTo (
                       juce::Rectangle<float> (0, 0, (float) logo.getWidth(), (float) logo.getHeight()), area).toNearestInt();
        if (fit.isEmpty()) return;
        juce::Image tinted (juce::Image::ARGB, fit.getWidth(), fit.getHeight(), true);
        {
            juce::Graphics lg (tinted);
            lg.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            lg.drawImage (logo, tinted.getBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
        }
        juce::Image::BitmapData d (tinted, juce::Image::BitmapData::readWrite);
        for (int y = 0; y < d.height; ++y)
            for (int x = 0; x < d.width; ++x)
            {
                auto px = d.getPixelColour (x, y);
                if (px.getAlpha() == 0) continue;
                float u = (float) x / (float) d.width, v = (float) y / (float) d.height;
                auto c = sample (pal != nullptr ? *pal : palette (e), 0.15f + u * 0.9f + v * 0.25f);
                float white = e == Effect::holo ? 0.35f : e == Effect::glass ? 0.6f : 0.15f;          // etwas Chrom, damit das Logo knallt
                float sheen = std::pow (0.5f + 0.5f * std::sin ((u - v * 0.6f) * 9.0f), 10.0f) * 0.5f;
                auto mix = [&] (float ch) { return ch + (1.0f - ch) * white + sheen; };
                d.setPixelColour (x, y, juce::Colour (byte (mix (c.r)), byte (mix (c.g)), byte (mix (c.b)), px.getAlpha()));
            }
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        for (auto o : { juce::Point<int> (3, 4), juce::Point<int> (2, 2), juce::Point<int> (5, 6) })
            g.drawImageAt (tinted, fit.getX() + o.x, fit.getY() + o.y, true);
        g.drawImageAt (tinted, fit.getX(), fit.getY());
    }

    // Standbild in beliebiger Groesse (gerechnet in 1/4 Aufloesung, dann weich hochskaliert)
    // Effekte mit scharfen Linien (Glas, Laser, Raster, Oszilloskop ...) brauchen mehr Aufloesung
    inline bool sharp (Effect e) { return e == Effect::glass || e == Effect::laser || e == Effect::grid || e == Effect::bass || e == Effect::aurora || e == Effect::tunnel; }

    inline juce::Image render (Effect e, int w, int h, bool withLogo, float dim = 0.55f, const std::vector<Rgb>* pal = nullptr, float T = 0.0f)
    {
        w = juce::jmax (1, w); h = juce::jmax (1, h);
        const auto& P = pal != nullptr && pal->size() >= 2 ? *pal : palette (e);
        int div = sharp (e) ? 2 : 4;
        int sw = juce::jmax (8, w / div), sh = juce::jmax (8, h / div);
        juce::Image small (juce::Image::RGB, sw, sh, false);
        {
            juce::Image::BitmapData d (small, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < sh; ++y)
                for (int x = 0; x < sw; ++x)
                {
                    auto c = pixel (e, P, (float) x / (float) (sw - 1), (float) y / (float) (sh - 1), T, dim);
                    d.setPixelColour (x, y, juce::Colour (byte (c.r), byte (c.g), byte (c.b)));
                }
        }
        juce::Image img (juce::Image::RGB, w, h, false);
        juce::Graphics g (img);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (small, img.getBounds().toFloat(), juce::RectanglePlacement::stretchToFit);

        // feines Korn (Metallic-Flakes bzw. Glitzer)
        {
            juce::Image::BitmapData d (img, juce::Image::BitmapData::readWrite);
            int step = juce::jmax (1, w / 1400);
            for (int y = 0; y < h; y += step)
                for (int x = 0; x < w; x += step)
                {
                    float n = hash (x / step, y / step);
                    if (e != Effect::holo && e != Effect::multichrome) break;
                    if (e == Effect::holo ? n < 0.996f : n < 0.985f) continue;
                    auto c = d.getPixelColour (x, y);
                    float add = e == Effect::holo ? 0.35f + 0.6f * hash (y, x) : 0.18f;
                    d.setPixelColour (x, y, c.interpolatedWith (juce::Colours::white, add));
                }
        }
        if (withLogo)
        {
            auto r = img.getBounds().toFloat();
            drawLogo (g, r.withSizeKeepingCentre (r.getWidth() * 0.5f, r.getHeight() * 0.3f), e, &P);
        }
        return img;
    }

    // ------------------------------------------------------------------ animierte Version (HTML)
    inline juce::String jsPalette (const std::vector<Rgb>& pal)
    {
        juce::StringArray items;
        for (auto& c : pal)
            items.add ("[" + juce::String (c.r, 3) + "," + juce::String (c.g, 3) + "," + juce::String (c.b, 3) + "]");
        return "[" + items.joinIntoString (",") + "]";
    }

    inline juce::String cssGradient (const std::vector<Rgb>& p)
    {
        juce::StringArray stops;
        for (int k = 0; k < 3; ++k)
            for (auto& c : p)
                stops.add ("rgb(" + juce::String ((int) (c.r * 255)) + "," + juce::String ((int) (c.g * 255)) + "," + juce::String ((int) (c.b * 255)) + ")");
        return "linear-gradient(100deg," + stops.joinIntoString (",") + ")";
    }

    // CSS fuer das Logo im Effekt (wird in Media::writePage verwendet)
    inline juce::String logoCss (Effect e, const std::vector<Rgb>& pal)
    {
        return ".logo.fxl{background:linear-gradient(rgba(255,255,255," + juce::String (e == Effect::holo ? "0.35" : "0.15") + "),rgba(255,255,255,"
               + juce::String (e == Effect::holo ? "0.35" : "0.15") + "))," + cssGradient (pal) + ";background-size:100% 100%,300% 100%;"
               "-webkit-mask:url(ostlertekker_logo.png) center/contain no-repeat;mask:url(ostlertekker_logo.png) center/contain no-repeat;"
               "animation:fxl 7s ease-in-out infinite alternate}\n"
               "@keyframes fxl{from{background-position:0 0,0% 0}to{background-position:0 0,100% 0}}\n";
    }

    inline juce::String markup (Effect e, float opacity, float dim = 0.55f, float speed = 1.0f, const std::vector<Rgb>* pal = nullptr)
    {
        int mode = (int) e - 1;
        bool hiRes = sharp (e);
        juce::String W = hiRes ? "384" : "256", H = hiRes ? "216" : "144", blur = hiRes ? "1.5px" : "10px";
        juce::String h;
        h << "<canvas id=\"fx\" style=\"position:fixed;left:-3%;top:-3%;width:106%;height:106%;filter:blur(" << blur << ");opacity:" << juce::String (opacity, 2) << "\"></canvas>\n"
          << "<canvas id=\"sp\" style=\"position:fixed;left:0;top:0;width:100%;height:100%;pointer-events:none;opacity:" << juce::String (opacity, 2) << "\"></canvas>\n"
          << "<script>(function(){\n"
          << "var P=" << jsPalette (pal != nullptr && pal->size() >= 2 ? *pal : palette (e)) << ",MODE=" << mode << ",DIM=" << juce::String (dim, 2) << ",SPD=" << juce::String (speed, 2) << ";\n"
          << "function smp(t){t=t-Math.floor(t);var x=t*P.length,i=Math.floor(x),f=x-i;f=f*f*(3-2*f);var a=P[i%P.length],b=P[(i+1)%P.length];"
             "return[a[0]+(b[0]-a[0])*f,a[1]+(b[1]-a[1])*f,a[2]+(b[2]-a[2])*f];}\n"
          << "function hs(x,y){var h=(Math.imul(x,374761393)+Math.imul(y,668265263))>>>0;h=Math.imul(h^(h>>>13),1274126177)>>>0;return((h^(h>>>16))&65535)/65535;}\n"
          << "function vn(x,y){var ix=Math.floor(x),iy=Math.floor(y),fx=x-ix,fy=y-iy;fx=fx*fx*(3-2*fx);fy=fy*fy*(3-2*fy);"
             "var a=hs(ix,iy),b=hs(ix+1,iy),c=hs(ix,iy+1),d=hs(ix+1,iy+1);return a+(b-a)*fx+(c-a)*fy+(a-b-c+d)*fx*fy;}\n"
          << "function fbm(x,y){return .5*vn(x,y)+.3*vn(x*2.03+5.2,y*2.03+1.3)+.2*vn(x*4.1+2.7,y*4.1+8.1);}\n"
          << "function gb(u,v,T){var s=Math.sin,c=Math.cos,x1=.25+.1*s(T*.07),y1=.3+.08*c(T*.05),x2=.78+.08*c(T*.06),y2=.72+.1*s(T*.08);"
             "var d1=Math.pow((u-x1)*1.6,2)+(v-y1)*(v-y1),d2=Math.pow((u-x2)*1.6,2)+(v-y2)*(v-y2),l1=Math.exp(-d1*5)*.45,l2=Math.exp(-d2*5)*.4;"
             "return[.018+.1*l1+.95*l2,.02+.85*l1+.12*l2,.035+l1+.75*l2];}\n"
          << "function px(u,v,T){var s=Math.sin,E=Math.exp,c,k;\n"
          << "var fr_=function(x){return x-Math.floor(x);},cl=function(x){return Math.min(1,Math.max(0,x));};\n"
             "if(MODE==3){var n=fbm(u*3+T*.05,v*3-T*.04),w=s((u*1.4+v+n*2.2)*9+T*.5),ch=.5+.5*w,k=DIM*(.06+.8*Math.pow(ch,3)),sp=Math.pow(ch,40)*.4*DIM;c=smp(n+T*.02);"
             "return[k*(.7+.3*c[0])+sp,k*(.7+.3*c[1])+sp,k*(.7+.3*c[2])+sp];}\n"
             "if(MODE==4){var hz=fbm(u*3+T*.08,v*2-T*.05),dx=(u-.5)*1.78,dy=1.05-v,an=Math.atan2(dx,dy),R=0,G=0,B=0;for(var i=0;i<7;i++){var ai=-1.1+2.2*i/6+.35*s(T*.6+i*1.3),d=an-ai;"
             "var bm=E(-d*d*900)*(.35+.65*hz)*E(-dy*.6),q=smp(i/7+T*.03);R+=q[0]*bm;G+=q[1]*bm;B+=q[2]*bm;}var fg=hz*hz*.12;"
             "return[(R*1.6+fg*.5)*DIM*1.6,(G*1.6+fg*.4)*DIM*1.6,(B*1.6+fg*.8)*DIM*1.6];}\n"
             "if(MODE==5){var ax=(u-.5)*1.78,ay=v-.5,r=Math.sqrt(ax*ax+ay*ay),a=Math.atan2(ay,ax),z=.35/(r+.02)+T*1.5,rg=Math.pow(.5+.5*Math.cos(z*6.2832),8),"
             "spk=Math.pow(.5+.5*Math.cos(a*6+T*.3),20)*.3,pu=E(-fr_(T*2.5)*6);k=(rg*(.4+.6*pu)+spk)*(1-E(-r*30))*DIM*1.8;c=smp(z*.05);return[c[0]*k,c[1]*k,c[2]*k];}\n"
             "if(MODE==6){var qx=(u-.5)*16,qy=(v-.5)*9,p=s(u*10+T)+s(v*8-T*1.3)+s((u+v)*7+T*.7)+s(Math.sqrt(qx*qx+qy*qy)*1.2-T);c=smp(p*.125+T*.03);k=DIM*(.5+.5*s(p*3.1416))*1.3;"
             "return[c[0]*k,c[1]*k,c[2]*k];}\n"
             "if(MODE==7){var n=fbm(u*2.5+T*.03,v*2.5+T*.02),th=n*3+(u-v)*.6+T*.02,dk=Math.pow(fbm(u*6,v*6-T*.05),2);k=DIM*(.15+1.1*dk);c=smp(n*.5);"
             "var f=function(o,t){return(.5+.5*Math.cos(6.2832*(th+o)))*k*(.75+.25*t);};return[f(0,c[0]),f(.33,c[1]),f(.67,c[2])];}\n"
             "if(MODE==8){var R=.01,G=.015+.04*v,B=.05+.05*v;for(var i=0;i<3;i++){var y0=.3+.1*i+.08*s(u*3+T*.2+i)+.05*fbm(u*5+T*.1,i*3),wd=.05+.03*i,dv=(v-y0)/wd,"
             "bd=E(-dv*dv)*(dv>0?1:.6),ry=.55+.45*vn(u*40,T*.5+i*7),q=smp(i*.3+u*.2+T*.01),kk=bd*ry*DIM*1.5;R+=q[0]*kk;G+=q[1]*kk;B+=q[2]*kk;}"
             "var st=hs(Math.floor(u*600),Math.floor(v*340))>.997?.6*(1-v):0;return[R+st,G+st,B+st];}\n"
             "if(MODE==9){var HZ=.58;if(v<HZ){var sk=smp(.15+v*.6+T*.03),kk=DIM*.25*(v/HZ),sx=(u-.5)*1.78,sy=v-.36,sr=Math.sqrt(sx*sx+sy*sy),sun=sr<.2?1:E(-(sr-.2)*18)*.5,"
             "str=(v>.38&&fr_((v-.38)*40)<(v-.38)*4.5)?0:1,sc=smp(.6-v),s2=sun*str*DIM*1.6*(.8+.2*s(T*1.7));return[sk[0]*kk+sc[0]*s2,sk[1]*kk+sc[1]*s2,sk[2]*kk+sc[2]*s2];}"
             "var d=v-HZ+.001,z=.12/d,x=(u-.5)*z*8+s(T*.25)*1.5,gz=Math.abs(fr_(z*2+T*.8)-.5),gx=Math.abs(fr_(x)-.5),"
             "gl=E(-Math.pow((.5-gz)/(.015+.06*d),2))+E(-Math.pow((.5-gx)/(.03+.02*z),2));c=smp(x*.02);k=cl(gl)*DIM*1.7*cl(d*6);return[.02+c[0]*k,.01+c[1]*k,.04+c[2]*k];}\n"
             "if(MODE==10){var q=fbm(u*3,v*3+T*.08),n=fbm(u*3+q*2,v*3+q*2-T*.1),ht=cl(Math.pow(n,3.5)*3);c=smp(ht*.78);k=DIM*1.1;return[c[0]*k,c[1]*k,c[2]*k];}\n"
             "if(MODE==11){var pu=.45+.55*E(-fr_(T*2.5)*5),en=s(u*3.1416),R=.01,G=.01,B=.02;for(var i=0;i<5;i++){var y=.5+.2*s(u*12*(1+i*.3)+T*2*(1+i*.2))*en*pu*(1-i*.12),dv=v-y,"
             "g=E(-dv*dv*3600)+.3*E(-dv*dv*144),q=smp(i/5+T*.02),kk=g*DIM*1.5;R+=q[0]*kk;G+=q[1]*kk;B+=q[2]*kk;}return[R,G,B];}\n"

             "if(MODE==1){var ax=(u-.5)*1.6,ay=v-.5,r=Math.sqrt(ax*ax+ay*ay),a=Math.atan2(ay,ax),n=fbm(u*4+T*.02,v*4-T*.01);"
             "var arms=Math.pow(.5+.5*Math.cos(2*(a-3.2*Math.log(r+.06))-T*.15+n*1.5),2.5);var dens=arms*E(-r*2.6)*1.5*(.45+.9*n)+E(-r*12)*1.1+.12*n*n;"
             "c=smp(a/6.2832+r*1.5+n*.4+T*.02);var core=E(-r*18)*.8;k=DIM*1.4*dens;return[.015+c[0]*k+core*DIM,.01+c[1]*k+core*DIM,.04+c[2]*k+core*DIM];}\n"
             "if(MODE==2){var f=0,gx=0,gy=0,gn=0;for(var i=0;i<6;i++){var cx=.5+.36*s(T*.05*(i+1)+i*1.7),cy=.5+.3*Math.cos(T*.04*(i+2)+i*2.3),rr=.08+.03*(i%3);"
             "var dx=(u-cx)*1.6,dy=v-cy,d2=dx*dx+dy*dy+1e-4;f+=rr*rr/d2;gx+=-2*rr*rr*dx/(d2*d2);gy+=-2*rr*rr*dy/(d2*d2);var qx=dx/rr+.38,qy=dy/rr+.42;gn+=E(-(qx*qx+qy*qy)*9);}"
             "var gl=Math.sqrt(gx*gx+gy*gy)+1e-5,nx=gx/gl,ny=gy/gl,ins=Math.min(1,Math.max(0,(f-.94)/.12)),rim=E(-Math.pow((f-1)*4,2))*Math.min(1,Math.max(0,(gl-6)/8));"
             "var b=gb(u,v,T),dp=Math.min(1,1/f),br=gb(u+nx*.09*dp,v+ny*.09*dp,T),sp=Math.pow(Math.max(0,nx*.6+ny*.8),4);"
             "var hl=rim*(.15+.85*sp)*.75+ins*Math.min(1,gn)*.22;var o=[];for(var j=0;j<3;j++)o.push((b[j]*(1-ins)+(br[j]*1.25+.035)*ins+hl)*DIM*1.6);return o;}\n"
             "var t=.45*(u*1.1-v*.6)+.1*s(4*v+2*u+T*.4)+T*.025;c=smp(t*1.3);var fl=.5+.5*s((u*2-v)*5+s(v*4)*1.2-T*.6);"
             "var shine=.18+.82*Math.pow(fl,1.6),spec=Math.pow(fl,22)*.5,vig=1-.6*((u-.5)*(u-.5)+(v-.5)*(v-.5))*2.2;k=DIM*vig*shine;"
             "return[c[0]*k+spec,c[1]*k+spec,c[2]*k+spec];}\n"
          << "var cv=document.getElementById('fx'),cx=cv.getContext('2d'),W=" << W << ",H=" << H << ";cv.width=W;cv.height=H;var im=cx.createImageData(W,H);\n"
          << "var sp=document.getElementById('sp'),sx=sp.getContext('2d'),dots=[];\n"
          << "function rs(){sp.width=innerWidth;sp.height=innerHeight;dots=[];var n=MODE==1?260:MODE==0?140:0;"
             "for(var i=0;i<n;i++)dots.push([Math.random(),Math.random(),Math.random()*6.28,.4+Math.random()*1.8,Math.random()]);}\n"
          << "addEventListener('resize',rs);rs();\n"
          << "function fr(ms){var T=ms/1000*SPD,d=im.data,o=0;for(var y=0;y<H;y++)for(var x=0;x<W;x++){var c=px(x/(W-1),y/(H-1),T);"
             "d[o++]=Math.min(255,c[0]*255);d[o++]=Math.min(255,c[1]*255);d[o++]=Math.min(255,c[2]*255);d[o++]=255;}cx.putImageData(im,0,0);\n"
             "sx.clearRect(0,0,sp.width,sp.height);for(var i=0;i<dots.length;i++){var q=dots[i],tw=Math.pow(Math.max(0,Math.sin(T*q[3]+q[2])),MODE==1?10:30);"
             "var a=MODE==1?(.12+.5*q[4]*q[4])+.88*tw*q[4]:tw;if(a<.02)continue;var X=q[0]*sp.width,Y=q[1]*sp.height,r=(MODE==1?.6+1.8*tw*q[4]:1.3*a+.4);"
             "sx.fillStyle='rgba(255,255,255,'+Math.min(1,a*(MODE==1?.95:.5))+')';sx.beginPath();sx.arc(X,Y,r,0,6.283);sx.fill();"
             "if(MODE==1&&tw*q[4]>.55){sx.fillRect(X-r*4,Y-.5,r*8,1);sx.fillRect(X-.5,Y-r*4,1,r*8);}}\n"
             "requestAnimationFrame(fr);}requestAnimationFrame(fr);\n"
          << "})();</script>\n";
        return h;
    }
}
