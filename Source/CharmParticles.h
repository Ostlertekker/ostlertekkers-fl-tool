#pragma once
#include <JuceHeader.h>
#include <cmath>
#include <vector>
#include <array>

// Partikel-Effekte zum Fenster-Anhaenger: Wird das Fenster bewegt (oder schwingt der Anhaenger stark),
// fliegen vom Anhaenger aus Partikel durch das ganze Programmfenster. Sie sind traege: ruckt das Fenster,
// bleiben sie zurueck und fliegen quer durchs Bild. Blut und Lean tropfen und hinterlassen Flecken am
// Fensterrand, die langsam verblassen. Alles klick-durchlaessig, nur gezeichnet solange etwas zu sehen ist.
namespace CharmFx
{
    enum Kind { Blood, Lean, Sparks, Embers, Confetti, Smoke, Lightning, Glitter, kKinds };

    inline const char* kindName (int k, bool en)
    {
        static const char* de[kKinds] = { "Blut", "Lean", "Funken", "Glut", "Konfetti", "Rauch", "Blitze", "Glitzer" };
        static const char* enN[kKinds] = { "Blood", "Lean", "Sparks", "Embers", "Confetti", "Smoke", "Lightning", "Glitter" };
        return k >= 0 && k < kKinds ? (en ? enN[k] : de[k]) : "";
    }

    struct Settings
    {
        int mask = 1 << Blood;          // welche Effekte an sind (Bit je Kind)
        bool randomMix = false;         // true: immer nur einer der gewaehlten, wechselt zufaellig
        int intensity = 1;              // 0 wenig, 1 normal, 2 viel
        bool any() const { return (mask & ((1 << kKinds) - 1)) != 0; }
        bool has (int k) const { return (mask >> k) & 1; }
    };

    struct Particle
    {
        juce::Point<float> pos, vel, prev;
        float life = 0, maxLife = 1, size = 3, rot = 0, spin = 0, phase = 0;
        int kind = Blood;
        juce::Colour col;
        std::vector<juce::Point<float>> bolt;    // nur Blitze
    };
    struct Stain
    {
        juce::Point<float> pos; float r = 4, life = 0, maxLife = 5, run = 0; int kind = Blood; bool wall = false;
        std::array<juce::Point<float>, 5> drops {}; std::array<float, 5> dropR {};
    };

    class System
    {
    public:
        explicit System (int seed = 0) : rng (seed == 0 ? juce::Random::getSystemRandom().nextInt() : seed) {}

        // dt: Sekunden. area: Fensterinhalt (lokal). pendant/pendantVel: Mitte des Anhaengers und seine Geschwindigkeit
        // (lokal, px/s). windowAccel/windowSpeed: Bewegung des Fensters auf dem Bildschirm (px/s^2, px/s).
        void update (float dt, juce::Rectangle<float> area, juce::Point<float> pendant, juce::Point<float> pendantVel,
                     juce::Point<float> windowAccel, float windowSpeed, const Settings& s)
        {
            dt = juce::jlimit (0.0f, 0.1f, dt);
            bounds = area;
            // Aktivitaet: steigt mit der Bewegung, klingt in ~1 s ab (Tropfen laufen noch kurz nach)
            const float now = juce::jlimit (0.0f, 1.6f, windowSpeed / 1400.0f + pendantVel.getDistanceFromOrigin() / 700.0f);
            activity = juce::jmax (now, activity * std::exp (-dt / 0.9f));
            if (activity < 0.02f) activity = 0;
            if (s.any() && activity > 0.05f) emit (dt, pendant, pendantVel, windowAccel, s);
            step (dt, windowAccel);
        }

        void draw (juce::Graphics& g) const
        {
            for (auto& st : stains) drawStain (g, st);
            for (auto& p : parts) drawParticle (g, p);
        }

        // Bereich, der neu gezeichnet werden muss (alles, was gerade zu sehen ist)
        juce::Rectangle<float> visibleArea() const
        {
            juce::Rectangle<float> r;
            auto add = [&r] (juce::Rectangle<float> b) { r = r.isEmpty() ? b : r.getUnion (b); };
            for (auto& p : parts)
            {
                float m = p.kind == Smoke ? p.size * 2.0f + 4 : p.size * 3.0f + 12;
                add (juce::Rectangle<float> (p.pos, p.prev).expanded (m));
                for (auto& b : p.bolt) add (juce::Rectangle<float> (b.x - 8, b.y - 8, 16, 16));
            }
            for (auto& st : stains) add (juce::Rectangle<float> (st.pos.x - st.r * 3 - 6, st.pos.y - st.r * 3 - 6, st.r * 6 + 12, st.r * 6 + 12 + st.run));
            return r;
        }

        bool idle() const { return parts.empty() && stains.empty() && activity <= 0; }
        int count() const { return (int) parts.size(); }
        int countOf (int k) const { int n = 0; for (auto& p : parts) n += p.kind == k; return n; }
        int stainCount() const { return (int) stains.size(); }
        const std::vector<Stain>& getStains() const { return stains; }
        const std::vector<Particle>& getParticles() const { return parts; }
        float getActivity() const { return activity; }
        int currentRandomKind() const { return randomKind; }
        void clear() { parts.clear(); stains.clear(); activity = 0; }
        static int maxParticles (int intensity) { return 250 + 250 * juce::jlimit (0, 2, intensity); }

    private:
        float rnd (float a, float b) { return a + (b - a) * rng.nextFloat(); }
        juce::Point<float> dir (float speed) { const float a = rnd (0, juce::MathConstants<float>::twoPi); return { std::cos (a) * speed, std::sin (a) * speed }; }

        void emit (float dt, juce::Point<float> at, juce::Point<float> pv, juce::Point<float> wacc, const Settings& s)
        {
            std::vector<int> on; for (int k = 0; k < kKinds; ++k) if (s.has (k)) on.push_back (k);
            if (on.empty()) return;
            if (s.randomMix)
            {
                mixTimer -= dt;
                if (mixTimer <= 0 || randomKind < 0 || ! s.has (randomKind)) { randomKind = on[(size_t) rng.nextInt ((int) on.size())]; mixTimer = rnd (1.2f, 2.6f); }
                on = { randomKind };
            }
            const float mul = (s.intensity == 0 ? 0.45f : s.intensity == 2 ? 2.0f : 1.0f) / std::sqrt ((float) on.size());
            const juce::Point<float> fling = -wacc * 0.035f;                       // traege: gegen den Ruck des Fensters
            for (int k : on)
            {
                static const float rate[kKinds] = { 55, 55, 90, 45, 70, 18, 16, 60 };   // pro Sekunde bei voller Bewegung
                acc[k] += rate[k] * activity * mul * dt;
                // Blut/Lean tropfen auch noch nach, solange der Anhaenger schwingt
                if ((k == Blood || k == Lean) && activity > 0.05f) acc[k] += 6.0f * activity * dt;
                while (acc[k] >= 1.0f)
                {
                    acc[k] -= 1.0f;
                    if ((int) parts.size() >= maxParticles (s.intensity)) { acc[k] = 0; break; }
                    spawn (k, at, pv, fling);
                }
            }
        }

        void spawn (int k, juce::Point<float> at, juce::Point<float> pv, juce::Point<float> fling)
        {
            Particle p; p.kind = k; p.pos = at + juce::Point<float> (rnd (-14, 14), rnd (-10, 18)); p.prev = p.pos;
            p.phase = rnd (0, 6.28f);
            auto base = pv * 0.55f + fling;
            switch (k)
            {
                case Blood: case Lean:
                    p.vel = base + juce::Point<float> (rnd (-160, 160), rnd (-120, 80)); p.size = rnd (2.2f, 5.0f); p.maxLife = rnd (2.5f, 4.0f);
                    p.col = k == Blood ? juce::Colour::fromHSV (rnd (0.98f, 1.0f), rnd (0.85f, 1.0f), rnd (0.45f, 0.7f), 1.0f)
                                       : juce::Colour::fromHSV (rnd (0.74f, 0.80f), rnd (0.7f, 0.95f), rnd (0.55f, 0.85f), 1.0f);
                    p.pos.y = at.y + rnd (10, 30); break;
                case Sparks:
                    p.vel = base + dir (rnd (350, 1100)); p.size = rnd (1.0f, 2.2f); p.maxLife = rnd (0.35f, 0.9f);
                    p.col = juce::Colour::fromHSV (rnd (0.07f, 0.15f), rnd (0.2f, 0.9f), 1.0f, 1.0f); break;
                case Embers:
                    p.vel = base * 0.4f + juce::Point<float> (rnd (-120, 120), rnd (-220, -40)); p.size = rnd (1.6f, 3.4f); p.maxLife = rnd (1.2f, 2.6f);
                    p.col = juce::Colour::fromHSV (rnd (0.0f, 0.09f), 1.0f, 1.0f, 1.0f); break;
                case Confetti:
                {
                    static const juce::uint32 pal[] = { 0xffff2d95, 0xffbf5af2, 0xff64d2ff, 0xffffd60a, 0xffffffff, 0xff30d158 };
                    p.vel = base + juce::Point<float> (rnd (-420, 420), rnd (-520, -80)); p.size = rnd (3.5f, 6.0f); p.maxLife = rnd (2.5f, 4.0f);
                    p.rot = rnd (0, 6.28f); p.spin = rnd (-12, 12); p.col = juce::Colour (pal[rng.nextInt (6)]); break;
                }
                case Smoke:
                    p.vel = base * 0.3f + juce::Point<float> (rnd (-50, 50), rnd (-90, -20)); p.size = rnd (8, 14); p.maxLife = rnd (1.6f, 2.8f);
                    p.col = juce::Colour::fromHSV (rnd (0.72f, 0.78f), rnd (0.0f, 0.25f), rnd (0.55f, 0.8f), 1.0f); break;
                case Lightning:
                {
                    p.maxLife = rnd (0.14f, 0.30f); p.size = rnd (1.6f, 2.6f);
                    p.col = rng.nextBool() ? juce::Colour (0xff64d2ff) : juce::Colour (0xffbf5af2);
                    const float ang = rnd (0, 6.28f), len = rnd (90, 300);
                    const juce::Point<float> end = at + juce::Point<float> (std::cos (ang) * len, std::sin (ang) * len);
                    const int segs = 9;
                    for (int i = 0; i <= segs; ++i)
                    {
                        auto q = at + (end - at) * ((float) i / segs);
                        if (i > 0 && i < segs) q += juce::Point<float> (-(end - at).y, (end - at).x) / len * rnd (-22, 22);
                        p.bolt.push_back (q);
                    }
                    p.vel = {}; break;
                }
                default:   // Glitzer
                    p.vel = base + dir (rnd (120, 420)); p.size = rnd (2.0f, 4.2f); p.maxLife = rnd (1.0f, 2.0f);
                    p.col = rng.nextBool() ? juce::Colours::white : juce::Colour (0xffff7ac8); p.spin = rnd (4, 10); break;
            }
            parts.push_back (std::move (p));
        }

        void step (float dt, juce::Point<float> wacc)
        {
            const juce::Point<float> inertia = -juce::Point<float> (juce::jlimit (-30000.0f, 30000.0f, wacc.x), juce::jlimit (-30000.0f, 30000.0f, wacc.y)) * 0.45f * dt;
            for (size_t i = 0; i < parts.size();)
            {
                auto& p = parts[i];
                p.life += dt;
                p.prev = p.pos;
                if (p.kind != Lightning)
                {
                    float grav = 0, drag = 0.2f;
                    switch (p.kind)
                    {
                        case Blood: case Lean: grav = 1500; drag = 0.15f; break;
                        case Sparks: grav = 650; drag = 0.6f; break;
                        case Embers: grav = -110; drag = 1.2f; p.vel.x += std::sin (p.life * 7 + p.phase) * 140 * dt; break;
                        case Confetti: grav = 520; drag = 2.4f; p.vel.x += std::sin (p.life * 6 + p.phase) * 260 * dt; p.rot += p.spin * dt; break;
                        case Smoke: grav = -70; drag = 1.5f; p.size += 22 * dt; break;
                        default: grav = 160; drag = 1.1f; p.rot += p.spin * dt; break;
                    }
                    p.vel += inertia;
                    p.vel.y += grav * dt;
                    p.vel *= std::exp (-drag * dt);
                    p.pos += p.vel * dt;
                    // Fensterkanten: Tropfen werden zu Flecken, Funken springen ab
                    if (! bounds.isEmpty())
                    {
                        const bool hitB = p.pos.y >= bounds.getBottom() - 1, hitL = p.pos.x <= bounds.getX() + 1, hitR = p.pos.x >= bounds.getRight() - 1;
                        if ((p.kind == Blood || p.kind == Lean) && (hitB || hitL || hitR))
                        {
                            splat (p, hitB);
                            parts.erase (parts.begin() + (long) i);
                            continue;
                        }
                        if ((p.kind == Sparks || p.kind == Confetti || p.kind == Glitter) && hitB && p.vel.y > 0)
                        {
                            p.pos.y = bounds.getBottom() - 1; p.vel.y *= p.kind == Sparks ? -0.35f : -0.15f; p.vel.x *= 0.7f;
                        }
                    }
                }
                const bool gone = p.life >= p.maxLife || (! bounds.isEmpty() && ! bounds.expanded (80).contains (p.pos));
                if (gone) { parts.erase (parts.begin() + (long) i); continue; }
                ++i;
            }
            for (size_t i = 0; i < stains.size();)
            {
                auto& st = stains[i];
                st.life += dt;
                if (st.wall) st.run = juce::jmin (st.r * 9.0f, st.run + 14.0f * dt * (1.0f - st.life / st.maxLife));   // an der Wand laeuft es runter
                if (st.life >= st.maxLife) { stains.erase (stains.begin() + (long) i); continue; }
                ++i;
            }
        }

        void splat (const Particle& p, bool bottom)
        {
            if (stains.size() >= 60) stains.erase (stains.begin());
            Stain st; st.kind = p.kind; st.wall = ! bottom;
            st.pos = { juce::jlimit (bounds.getX() + 2, bounds.getRight() - 2, p.pos.x), juce::jlimit (bounds.getY(), bounds.getBottom() - 2, p.pos.y) };
            st.r = p.size * rnd (1.1f, 1.7f) * (1.0f + juce::jmin (1.0f, p.vel.getDistanceFromOrigin() / 1600.0f));
            st.maxLife = rnd (4.0f, 6.0f);
            for (int d = 0; d < 5; ++d)
            {
                float a = bottom ? rnd (3.3f, 6.1f) : rnd (0, 6.28f);
                float dist = st.r * rnd (1.3f, 2.8f);
                st.drops[(size_t) d] = { std::cos (a) * dist, std::sin (a) * dist * (bottom ? 0.45f : 1.0f) };
                st.dropR[(size_t) d] = st.r * rnd (0.15f, 0.45f);
            }
            stains.push_back (st);
        }

        static float fade (float life, float maxLife, float tail) { return juce::jlimit (0.0f, 1.0f, (maxLife - life) / tail); }

        void drawStain (juce::Graphics& g, const Stain& st) const
        {
            const float a = fade (st.life, st.maxLife, 1.8f);
            const juce::Colour c = st.kind == Blood ? juce::Colour (0xff7a0710) : juce::Colour (0xff5b17b8);
            g.setColour (c.withAlpha (0.85f * a));
            if (st.wall)
            {
                g.fillEllipse (st.pos.x - st.r * 0.6f, st.pos.y - st.r, st.r * 1.2f, st.r * 2.0f);
                g.fillRoundedRectangle (st.pos.x - st.r * 0.3f, st.pos.y, st.r * 0.6f, st.run, st.r * 0.3f);
                g.fillEllipse (st.pos.x - st.r * 0.42f, st.pos.y + st.run - st.r * 0.3f, st.r * 0.84f, st.r * 0.84f);
            }
            else
                g.fillEllipse (st.pos.x - st.r * 1.4f, st.pos.y - st.r * 0.55f, st.r * 2.8f, st.r * 1.1f);
            for (size_t d = 0; d < st.drops.size(); ++d)
                g.fillEllipse (st.pos.x + st.drops[d].x - st.dropR[d], st.pos.y + st.drops[d].y - st.dropR[d], st.dropR[d] * 2, st.dropR[d] * 2);
            g.setColour (juce::Colours::white.withAlpha (0.25f * a));                 // nasser Glanz
            g.fillEllipse (st.pos.x - st.r * 0.6f, st.pos.y - st.r * (st.wall ? 0.7f : 0.35f), st.r * 0.5f, st.r * 0.25f);
        }

        void drawParticle (juce::Graphics& g, const Particle& p) const
        {
            const float t = p.life / p.maxLife;
            switch (p.kind)
            {
                case Blood: case Lean:
                {   // Tropfen: in Flugrichtung gestreckt, mit Glanzpunkt
                    const float sp = p.vel.getDistanceFromOrigin();
                    const float stretch = 1.0f + juce::jmin (2.2f, sp / 500.0f);
                    const float ang = std::atan2 (p.vel.y, p.vel.x);
                    juce::Graphics::ScopedSaveState ss (g);
                    g.addTransform (juce::AffineTransform::rotation (ang).translated (p.pos));
                    g.setColour (p.col.withAlpha (0.95f * fade (p.life, p.maxLife, 0.4f)));
                    juce::Path d; d.addEllipse (-p.size * stretch, -p.size * 0.8f, p.size * stretch * 1.6f, p.size * 1.6f);
                    g.fillPath (d);
                    g.setColour (juce::Colours::white.withAlpha (0.45f));
                    g.fillEllipse (-p.size * 0.1f, -p.size * 0.55f, p.size * 0.5f, p.size * 0.35f);
                    break;
                }
                case Sparks:
                {
                    const float a = 1.0f - t;
                    auto tail = p.pos - p.vel * 0.025f;
                    g.setColour (p.col.withAlpha (0.25f * a)); g.drawLine ({ tail, p.pos }, p.size * 4.0f);
                    g.setColour (p.col.withAlpha (a)); g.drawLine ({ tail, p.pos }, p.size);
                    g.setColour (juce::Colours::white.withAlpha (a)); g.fillEllipse (p.pos.x - p.size, p.pos.y - p.size, p.size * 2, p.size * 2);
                    break;
                }
                case Embers:
                {
                    const float fl = 0.6f + 0.4f * std::sin (p.life * 25 + p.phase);
                    const float a = fade (p.life, p.maxLife, 0.8f) * fl;
                    g.setColour (p.col.withAlpha (0.22f * a)); g.fillEllipse (p.pos.x - p.size * 3, p.pos.y - p.size * 3, p.size * 6, p.size * 6);
                    g.setColour (p.col.brighter (0.4f).withAlpha (a)); g.fillEllipse (p.pos.x - p.size, p.pos.y - p.size, p.size * 2, p.size * 2);
                    break;
                }
                case Confetti:
                {
                    juce::Graphics::ScopedSaveState ss (g);
                    g.addTransform (juce::AffineTransform::rotation (p.rot).translated (p.pos));
                    const float flip = std::abs (std::cos (p.rot * 1.7f));               // dreht sich im Fallen
                    g.setColour (p.col.withMultipliedBrightness (0.6f + 0.4f * flip).withAlpha (fade (p.life, p.maxLife, 0.6f)));
                    g.fillRect (-p.size * 0.5f, -p.size * 0.8f * flip - 0.5f, p.size, p.size * 1.6f * flip + 1.0f);
                    break;
                }
                case Smoke:
                {
                    const float a = 0.16f * std::sin (juce::jlimit (0.0f, 1.0f, t) * juce::MathConstants<float>::pi);
                    juce::ColourGradient cg (p.col.withAlpha (a), p.pos.x, p.pos.y, p.col.withAlpha (0.0f), p.pos.x + p.size, p.pos.y, true);
                    g.setGradientFill (cg); g.fillEllipse (p.pos.x - p.size, p.pos.y - p.size, p.size * 2, p.size * 2);
                    break;
                }
                case Lightning:
                {
                    const float a = 1.0f - t;
                    juce::Path bolt; bolt.startNewSubPath (p.bolt.front()); for (size_t i = 1; i < p.bolt.size(); ++i) bolt.lineTo (p.bolt[i]);
                    g.setColour (p.col.withAlpha (0.25f * a)); g.strokePath (bolt, juce::PathStrokeType (p.size * 5.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
                    g.setColour (p.col.withAlpha (0.9f * a)); g.strokePath (bolt, juce::PathStrokeType (p.size * 1.6f));
                    g.setColour (juce::Colours::white.withAlpha (a)); g.strokePath (bolt, juce::PathStrokeType (p.size * 0.6f));
                    break;
                }
                default:
                {   // Glitzer: funkelnder 4-Zacken-Stern
                    const float tw = 0.4f + 0.6f * std::abs (std::sin (p.life * p.spin + p.phase));
                    const float a = fade (p.life, p.maxLife, 0.5f);
                    const float r = p.size * tw * 1.8f;
                    juce::Path star;
                    star.startNewSubPath (p.pos.x, p.pos.y - r);
                    star.quadraticTo (p.pos, { p.pos.x + r, p.pos.y }); star.quadraticTo (p.pos, { p.pos.x, p.pos.y + r });
                    star.quadraticTo (p.pos, { p.pos.x - r, p.pos.y }); star.quadraticTo (p.pos, { p.pos.x, p.pos.y - r }); star.closeSubPath();
                    g.setColour (p.col.withAlpha (0.3f * a)); g.fillEllipse (p.pos.x - r, p.pos.y - r, r * 2, r * 2);
                    g.setColour (p.col.withAlpha (a)); g.fillPath (star);
                    break;
                }
            }
        }

        juce::Random rng;
        std::vector<Particle> parts;
        std::vector<Stain> stains;
        juce::Rectangle<float> bounds;
        float activity = 0, mixTimer = 0;
        float acc[kKinds] {};
        int randomKind = -1;
    };

    // Ebene ueber dem Fensterinhalt (unter dem Anhaenger), laesst alle Klicks durch
    class Layer : public juce::Component
    {
    public:
        Layer() { setOpaque (false); setInterceptsMouseClicks (false, false); setWantsKeyboardFocus (false); }
        void paint (juce::Graphics& g) override { if (sys != nullptr) sys->draw (g); }
        const System* sys = nullptr;
    };
}
