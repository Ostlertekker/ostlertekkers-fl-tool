#pragma once
#include <JuceHeader.h>
#include "Theme.h"

// Logo oben links: OSTLERTEKKER und BWK wechseln sich ab. Der Wechsel ist ein Glitch, der Punkt fuer Punkt gerechnet wird:
// verrutschte Zeilen, springende Bloecke, auseinandergezogene Farben, Nachzieher und ein Aufleuchten in dem Moment,
// in dem das neue Logo durchbricht. Dazwischen steht das Logo ruhig. Mit der Maus darueber wechselt es sofort.
class GlitchLogo : public juce::Component, private juce::Timer
{
public:
    static constexpr int padX = 20, padY = 6;                 // Platz um das Logo herum, damit Streifen herausfliegen koennen
    static constexpr double swapSeconds = 1.5;

    GlitchLogo()
    {
        setInterceptsMouseClicks (true, false);
        nextAt = now() + 4.0;
        startTimerHz (5);                                     // in Ruhe selten pruefen, beim Glitch schnell
    }

    void mouseEnter (const juce::MouseEvent&) override { if (mode == Mode::still && now() > restUntil) begin (Mode::swap); }

    void paint (juce::Graphics& g) override
    {
        const float scale = juce::jlimit (1.0f, 2.5f, g.getInternalContext().getPhysicalPixelScaleFactor());
        prepare (getWidth(), getHeight(), scale);
        if (! frame.isValid()) return;
        const double t = mode == Mode::still ? 0.0 : now() - startAt;
        const int next = 1 - current;
        if (mode == Mode::swap)      { const double p = juce::jlimit (0.0, 1.0, t / swapSeconds); render (current, next, amountAt (p), mixAt (p), flashAt (p), t); }
        else if (mode == Mode::tick) render (current, current, 0.30f, 0.0f, 0.0f, t);
        else                         render (current, current, 0.0f, 0.0f, 0.0f, 0.0);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (frame, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    }

    // Verlauf des Wechsels (p = 0..1): erst Stottern, dann der volle Ausbruch, zuletzt ein Nachbeben
    static float amountAt (double p)
    {
        auto bump = [p] (double a, double b, double peak) { return p <= a || p >= b ? 0.0 : peak * std::pow (std::sin (juce::MathConstants<double>::pi * (p - a) / (b - a)), 0.7); };
        return (float) (bump (0.00, 0.09, 0.35) + bump (0.13, 0.20, 0.5) + bump (0.23, 0.70, 1.0) + bump (0.76, 0.83, 0.4) + bump (0.90, 0.95, 0.2));
    }
    static float mixAt (double p)   { const double v = juce::jlimit (0.0, 1.0, (p - 0.30) / 0.26); return (float) (v * v * (3 - 2 * v)); }
    static float flashAt (double p) { return p < 0.40 ? 0.0f : (float) std::exp (-(p - 0.40) * 9.0) * (float) juce::jlimit (0.0, 1.0, (p - 0.40) / 0.03); }       // genau ein Aufleuchten

    // Fuer Vorschau und Test: ein einzelnes Bild des Wechsels
    juce::Image frameForTest (int w, int h, float scale, int from, double t)
    {
        prepare (w, h, scale);
        if (! frame.isValid()) return {};
        const double p = juce::jlimit (0.0, 1.0, t / swapSeconds);
        render (from, 1 - from, amountAt (p), mixAt (p), flashAt (p), t);
        return frame.createCopy();
    }

private:
    enum class Mode { still, tick, swap };
    struct Px { float r = 0, g = 0, b = 0, a = 0; };          // Farbe schon mit der Deckkraft malgenommen

    static double now() { return juce::Time::getMillisecondCounterHiRes() / 1000.0; }

    static float hash (int x, int y, int s)
    {
        auto h = (juce::uint32) x * 374761393u + (juce::uint32) y * 668265263u + (juce::uint32) s * 2246822519u;
        h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16;
        return (float) (h & 0xffffffu) / 16777216.0f;
    }

    // Logo sauber auf die gebrauchte Groesse verkleinern (Mittelwert je Bildpunkt, damit feine Spitzen nicht flimmern)
    void place (std::vector<Px>& out, const juce::Image& image, juce::Rectangle<float> r) const
    {
        out.assign ((size_t) (W * H), {});
        if (! image.isValid()) return;
        const auto src = image.convertedToFormat (juce::Image::ARGB);
        const juce::Image::BitmapData d (src, juce::Image::BitmapData::readOnly);
        const float sx = (float) src.getWidth() / r.getWidth(), sy = (float) src.getHeight() / r.getHeight();
        for (int y = juce::jmax (0, (int) r.getY()); y < juce::jmin (H, (int) std::ceil (r.getBottom())); ++y)
            for (int x = juce::jmax (0, (int) r.getX()); x < juce::jmin (W, (int) std::ceil (r.getRight())); ++x)
            {
                const float x0 = ((float) x - r.getX()) * sx, y0 = ((float) y - r.getY()) * sy;
                Px sum; float n = 0;
                for (int j = (int) std::floor (y0); (float) j < y0 + sy; ++j)
                    for (int i = (int) std::floor (x0); (float) i < x0 + sx; ++i)
                    {
                        const float w = (juce::jmin ((float) i + 1.0f, x0 + sx) - juce::jmax ((float) i, x0)) * (juce::jmin ((float) j + 1.0f, y0 + sy) - juce::jmax ((float) j, y0));
                        if (w <= 0) continue;
                        n += w;
                        if (i < 0 || j < 0 || i >= src.getWidth() || j >= src.getHeight()) continue;
                        const auto& c = *(const juce::PixelARGB*) d.getPixelPointer (i, j); const float f = w / 255.0f;       // Farbe ist dort schon mit der Deckkraft malgenommen
                        sum.r += (float) c.getRed() * f; sum.g += (float) c.getGreen() * f; sum.b += (float) c.getBlue() * f; sum.a += (float) c.getAlpha() * f;
                    }
                if (n > 0) out[(size_t) (y * W + x)] = { sum.r / n, sum.g / n, sum.b / n, sum.a / n };
            }
    }

    void prepare (int w, int h, float scale)
    {
        const int nw = juce::roundToInt ((float) w * scale), nh = juce::roundToInt ((float) h * scale);
        if (nw < 8 || nh < 8) { frame = {}; W = H = 0; return; }
        if (nw == W && nh == H) return;
        W = nw; H = nh; unit = scale;
        const juce::Rectangle<float> all (0, 0, (float) W, (float) H), inner = all.reduced ((float) padX * unit, (float) padY * unit);
        auto fit = [] (const juce::Image& im, juce::Rectangle<float> area, int flags) { return juce::RectanglePlacement (flags).appliedTo (im.getBounds().toFloat(), area); };
        const auto a = Theme::logo4k(), b = Theme::logoBwk4k();       // 3840 Punkte breit; nur zum Verkleinern geladen, bleibt nicht im Speicher
        const auto ra = fit (a, inner, juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid);
        place (logo[0], a, ra);
        place (logo[1], b, fit (b, all.reduced (0, 1.0f * unit).withX (ra.getX()).withWidth (ra.getWidth()), juce::RectanglePlacement::centred));      // BWK mittig ueber derselben Breite
        trail.assign ((size_t) (W * H), {}); work = trail; blurA = trail; blurB = trail;
        frame = juce::Image (juce::Image::ARGB, W, H, true, juce::SoftwareImageType());
        rendered = -1;
    }

    const Px& at (int which, int x, int y) const
    {
        static const Px none;
        return x < 0 || y < 0 || x >= W || y >= H ? none : logo[which][(size_t) (y * W + x)];
    }

    void render (int from, int to, float amt, float mix, float flash, double t)
    {
        const bool calm = amt < 0.01f && flash < 0.01f && mix <= 0.0f;
        if (calm && rendered == from) return;                 // steht schon fertig da
        rendered = calm ? from : -1;
        const int seed = (int) (t * 22.0) + from * 977 + run * 131;          // ruckelt mit 22 Bildern, das wirkt haerter als weiche Bewegung
        const float u = unit, hit = juce::jmin (1.0f, amt);
        const float split = hit * (1.5f + 6.0f * hash (1, 2, seed)) * u, lift = hit > 0.75f ? (hash (3, 1, seed) - 0.5f) * 12.0f * u : 0.0f;
        const int bandShift = (int) (hash (5, 5, seed) * 9.0f * u), tear = (int) (hash (8, 1, seed) * (float) H);
        const Px cyan { 0.05f, 0.90f, 1.0f, 1.0f }, pink { 1.0f, 0.05f, 0.50f, 1.0f };

        for (int y = 0; y < H; ++y)
        {
            const int wide = (int) ((float) (y + bandShift) / (7.0f * u)), thin = (int) ((float) y / (2.0f * u)), line = (int) ((float) y / u);
            float off = std::sin ((float) y / (4.0f * u) + (float) t * 45.0f) * hit * hit * 1.2f * u;
            if (hash (wide, 11, seed) < hit * 0.60f) off += (hash (wide, 12, seed) - 0.5f) * hit * 54.0f * u;
            if (hash (thin, 13, seed) < hit * 0.30f) off += (hash (thin, 14, seed) - 0.5f) * hit * 26.0f * u;
            const bool swapBand = hash (wide, 15, seed) < hit * 0.22f && mix > 0.0f && mix < 1.0f, ghostOnly = hash (wide, 16, seed) < hit * 0.18f;
            const float scan = 1.0f - hit * 0.38f * (float) (line & 1);

            for (int x = 0; x < W; ++x)
            {
                const int bx = (int) ((float) x / (9.0f * u)), by = (int) ((float) y / (5.0f * u));
                float ox = off, oy = lift;
                if (hash (bx, by, seed + 21) < hit * 0.14f) { ox += (hash (bx, by, seed + 22) - 0.5f) * 70.0f * u; oy += (hash (bx, by, seed + 23) - 0.5f) * 18.0f * u; }

                // das neue Logo frisst sich in kleinen Bloecken durch das alte
                int which = from;
                if (mix >= 1.0f) which = to;
                else if (mix > 0.0f)
                {
                    const float when = 0.75f * hash ((int) ((float) x / (4.0f * u)), (int) ((float) y / (3.0f * u)), 400 + run) + 0.25f * std::abs ((float) x / (float) W * 2.0f - 1.0f);
                    if ((when < mix) != swapBand) which = to;
                }
                const int sx = (int) std::floor ((float) x - ox + 0.5f), sy = (int) std::floor ((float) y - oy + 0.5f), sp = (int) (split + 0.5f);
                Px c = at (which, sx, sy);
                if (hit > 0.01f)
                {
                    if (ghostOnly) c = {};
                    const float l = at (which, sx + sp, sy).a * 0.9f, r = at (which, sx - sp, sy).a * 0.9f, under = 1.0f - c.a;
                    c.r += under * juce::jmin (1.0f, cyan.r * l + pink.r * r); c.g += under * juce::jmin (1.0f, cyan.g * l + pink.g * r);
                    c.b += under * juce::jmin (1.0f, cyan.b * l + pink.b * r); c.a += under * juce::jmax (l, r);
                    const float dim = scan * (1.0f - hit * 0.30f * hash ((int) ((float) x / u), line, seed + 31));
                    c.r *= dim; c.g *= dim; c.b *= dim;

                    // Datenmuell: kurze, grelle Balken rund ums Logo
                    const int nx = (int) ((float) x / (6.0f * u)), ny = (int) ((float) y / (1.5f * u));
                    if (hash (nx, ny, seed + 41) < hit * hit * 0.030f)
                    {
                        const float k = hash (nx, ny, seed + 42);
                        c = k < 0.40f ? cyan : k < 0.75f ? pink : k < 0.9f ? Px { 1.0f, 0.16f, 0.08f, 1.0f } : Px { 1.0f, 1.0f, 1.0f, 1.0f };
                    }
                    if (hit > 0.5f && std::abs (y - tear) < (int) juce::jmax (1.0f, 0.5f * u)) { c.r = juce::jmin (1.0f, c.r + 0.45f); c.g = juce::jmin (1.0f, c.g + 0.45f); c.b = juce::jmin (1.0f, c.b + 0.45f); c.a = juce::jmax (c.a, 0.45f); }
                }
                work[(size_t) (y * W + x)] = c;
            }
        }

        const float glow = juce::jmin (1.0f, 0.55f * hit + 1.3f * flash);
        if (glow > 0.02f) blur (juce::jmax (2, (int) (3.5f * u)));
        const float keep = hit > 0.01f ? 0.66f : 0.0f, edge = 12.0f * u;
        {
            juce::Image::BitmapData d (frame, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x)
                {
                    const auto i = (size_t) (y * W + x);
                    Px c = work[i]; auto& old = trail[i];
                    c.r = juce::jmax (c.r, old.r * keep); c.g = juce::jmax (c.g, old.g * keep); c.b = juce::jmax (c.b, old.b * keep); c.a = juce::jmax (c.a, old.a * keep);       // Nachzieher
                    old = c;
                    if (glow > 0.02f) { const auto& b = blurA[i]; c.r += b.r * glow; c.g += b.g * glow; c.b += b.b * glow; c.a = juce::jmax (c.a, juce::jmin (1.0f, juce::jmax (b.r, b.g, b.b) * glow)); }
                    if (flash > 0.02f) { const float f = flash * 0.75f * c.a; c.r += f; c.g += f; c.b += f; }
                    const float fade = ! calm ? juce::jlimit (0.0f, 1.0f, juce::jmin ((float) x, (float) (W - 1 - x)) / edge) * juce::jlimit (0.0f, 1.0f, juce::jmin ((float) y + 1.0f, (float) (H - y)) / (3.0f * u)) : 1.0f;
                    c.a = juce::jmin (1.0f, c.a);
                    auto b8 = [&] (float v) { return (juce::uint8) juce::roundToInt (juce::jlimit (0.0f, c.a, v) * fade * 255.0f); };
                    ((juce::PixelARGB*) d.getPixelPointer (x, y))->setARGB ((juce::uint8) juce::roundToInt (c.a * fade * 255.0f), b8 (c.r), b8 (c.g), b8 (c.b));
                }
        }
    }

    void blur (int radius)                                    // work -> blurA, zweimal hin und her (weiches Leuchten)
    {
        blurA = work;
        for (int pass = 0; pass < 2; ++pass)
        {
            line (blurA, blurB, W, H, 1, W, radius);
            line (blurB, blurA, H, W, W, 1, radius);
        }
    }
    static void line (const std::vector<Px>& in, std::vector<Px>& out, int n, int rows, int step, int rowStep, int radius)
    {
        const float k = 1.0f / (float) (radius * 2 + 1);
        for (int row = 0; row < rows; ++row)
        {
            Px s; const auto idx = [&] (int i) { return (size_t) (row * rowStep + i * step); };
            auto add = [&] (int i, float f) { if (i < 0 || i >= n) return; const auto& p = in[idx (i)]; s.r += p.r * f; s.g += p.g * f; s.b += p.b * f; s.a += p.a * f; };
            for (int i = 0; i < radius; ++i) add (i, k);
            for (int i = 0; i < n; ++i) { add (i + radius, k); out[idx (i)] = s; add (i - radius, -k); }
        }
    }

    void begin (Mode m)
    {
        mode = m; startAt = now(); ++run;
        endAt = startAt + (m == Mode::swap ? swapSeconds : 0.12 + rnd.nextDouble() * 0.12);
        startTimerHz (60);
        repaint();
    }

    void timerCallback() override
    {
        const auto t = now();
        if (mode != Mode::still)
        {
            if (t >= endAt)
            {
                if (mode == Mode::swap) { current = 1 - current; nextAt = t + 6.0 + rnd.nextDouble() * 2.0; tickAt = t + 2.5 + rnd.nextDouble() * 1.5; restUntil = t + 1.0; }
                mode = Mode::still;
                std::fill (trail.begin(), trail.end(), Px());
                startTimerHz (5);
            }
            repaint();
        }
        else if (isShowing())
        {
            if (t >= nextAt) begin (Mode::swap);
            else if (tickAt > 0 && t >= tickAt) { tickAt = 0; begin (Mode::tick); }      // dazwischen ein kurzes Zucken
        }
    }

    std::vector<Px> logo[2], work, trail, blurA, blurB;
    juce::Image frame;
    int W = 0, H = 0, rendered = -1, current = 0, run = 0;
    float unit = 1.0f;
    Mode mode = Mode::still;
    double nextAt = 0, tickAt = 0, startAt = 0, endAt = 0, restUntil = 0;
    juce::Random rnd;
};
