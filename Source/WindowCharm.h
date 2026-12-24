#pragma once
#include <JuceHeader.h>
#include <cmath>
#include "Platform.h"
#include "CharmImage.h"
#include "CharmParticles.h"

// Fenster-Anhaenger: ein Cartoon-Doublecup an einer Kugelkette, der unten am Programmfenster haengt
// und physikalisch mitschwingt, wenn das Fenster bewegt wird. Links, rechts oder aus (Einstellung).
// Eigenes durchsichtiges, klick-durchlaessiges Fenster, das als Kind-Fenster am Hauptfenster haengt.
namespace Charm
{
    // ---------------------------------------------------------------- Physik
    // Pendel (Kette) mit nachfederndem Becher. Angetrieben von der Beschleunigung des Aufhaengepunkts:
    // theta'' = (-a_x cos(theta) - (g - a_y) sin(theta)) / L - d * theta'   (y nach unten, theta = 0 haengt gerade)
    struct Physics
    {
        float theta = 0.0f, omega = 0.0f;       // Kette
        float phi = 0.0f, phiVel = 0.0f;        // Becher (federt der Kette nach - Cartoon-Wackeln)

        static constexpr float length = 100.0f;     // Pixel bis zum Schwerpunkt
        static constexpr float gravity = 2600.0f;   // Pixel/s^2 - etwas mehr als echt, wirkt lebendiger
        static constexpr float damping = 2.2f;      // 1/s
        static constexpr float spring = 320.0f, springDamping = 10.0f;
        static constexpr float maxAccel = 60000.0f, maxAngle = 1.3f;    // hoechstens ~75 Grad: nie ueber die Fensterkante
        static constexpr float inertia = 0.42f;     // wie stark Fensterbewegungen ziehen (schwerer Anhaenger)

        void step (float ax, float ay, float dt)
        {
            ax = juce::jlimit (-maxAccel, maxAccel, ax) * inertia;
            ay = juce::jlimit (-maxAccel, maxAccel, ay) * inertia;
            const int sub = 4;                       // kleine Schritte: stabil auch bei 30 Hz
            const float h = dt / (float) sub;
            for (int i = 0; i < sub; ++i)
            {
                float alpha = (-ax * std::cos (theta) - (gravity - ay) * std::sin (theta)) / length - damping * omega;
                omega += alpha * h;
                theta += omega * h;
                // weicher Anschlag: kurz vor dem Maximum stark bremsen, am Maximum zurueckfedern
                if (std::abs (theta) > maxAngle * 0.8f && theta * omega > 0) omega *= 0.85f;
                if (theta > maxAngle)  { theta = maxAngle;  omega = -std::abs (omega) * 0.25f; }
                if (theta < -maxAngle) { theta = -maxAngle; omega =  std::abs (omega) * 0.25f; }
                float beta = spring * (theta - phi) - springDamping * phiVel;
                phiVel += beta * h;
                phi += phiVel * h;
            }
            if (! std::isfinite (theta) || ! std::isfinite (omega) || ! std::isfinite (phi) || ! std::isfinite (phiVel))
                reset();
        }
        void reset() { theta = omega = phi = phiVel = 0.0f; }
        bool resting() const
        {
            return std::abs (theta) < 0.002f && std::abs (omega) < 0.01f && std::abs (phi - theta) < 0.002f && std::abs (phiVel) < 0.01f;
        }
    };

    // Beschleunigung aus Fensterpositionen (geglaettet; ein Sprung, z. B. auf einen anderen Bildschirm, zaehlt nicht)
    struct Tracker
    {
        bool has = false;
        juce::Point<float> last, vel;
        juce::Point<float> update (juce::Point<float> p, float dt)
        {
            if (! has || p.getDistanceFrom (last) > 600.0f) { has = true; last = p; vel = {}; return {}; }
            auto v = (p - last) / dt;
            last = p;
            auto smooth = vel + (v - vel) * 0.55f;
            auto a = (smooth - vel) / dt;
            vel = smooth;
            return a;
        }
    };

    // ---------------------------------------------------------------- Zeichnung
    static constexpr float chainLength = 58.0f;

    // Kugelkette von der Oese bis zur Schlaufe (lokale Koordinaten: Oese bei 0/0, nach unten)
    inline void drawChain (juce::Graphics& g, float s)
    {
        auto bead = [&] (juce::Point<float> c)
        {
            float r = 3.1f * s;
            g.setColour (juce::Colour (0xff121214)); g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
            g.setColour (juce::Colour (0xff9a9aa8)); g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 0.9f * s);   // heller Rand: auch auf dunklem Grund sichtbar
            g.setColour (juce::Colours::white.withAlpha (0.7f)); g.fillEllipse (c.x - r * 0.45f, c.y - r * 0.65f, r * 0.7f, r * 0.7f);
        };
        // zwei Straenge, unten durch die Schlaufe des Strohhalms
        for (float side : { -1.0f, 1.0f })
        {
            juce::Point<float> a (side * 1.5f * s, 4.0f * s), b (side * 5.5f * s, chainLength * s);
            int n = (int) (a.getDistanceFrom (b) / (6.9f * s));
            for (int i = 0; i <= n; ++i) bead (a + (b - a) * ((float) i / (float) juce::jmax (1, n)));
        }
    }

    // Oese (Klammer an der Fensterkante)
    inline void drawClip (juce::Graphics& g, float s)
    {
        juce::Rectangle<float> r (-8.0f * s, -5.0f * s, 16.0f * s, 10.0f * s);
        g.setColour (juce::Colour (0xff1a1a1e)); g.fillRoundedRectangle (r, 3.5f * s);
        g.setColour (juce::Colours::white.withAlpha (0.25f)); g.fillRoundedRectangle (r.withHeight (3.0f * s).translated (0, 1.0f * s).reduced (2.5f * s, 0), 1.5f * s);
        g.setColour (juce::Colour (0xff0b0b0d)); g.drawEllipse (-3.0f * s, 1.0f * s, 6.0f * s, 6.0f * s, 1.6f * s);
    }

    // Becher (lokale Koordinaten: Schlaufe oben bei 0/0)
    inline void drawCup (juce::Graphics& g, float s)
    {
        const juce::Colour ink (0xff141418), white (0xfff6f6f8), shade (0xffd3d3dc), purple (0xff8b3ff0), purpleDark (0xff5b17b8), purpleLight (0xffc7a2ff);
        const float ow = 2.6f * s;                                       // Umrisslinie
        auto P = [s] (float x, float y) { return juce::Point<float> (x * s, y * s); };

        // weicher Schatten
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.fillEllipse (-24.0f * s, 86.0f * s, 48.0f * s, 9.0f * s);

        // Koerper (unterer Becher): Trapez mit runder Unterkante
        juce::Path body;
        body.startNewSubPath (P (-27, 34));
        body.lineTo (P (27, 34));
        body.lineTo (P (19, 86));
        body.quadraticTo (P (0, 91), P (-19, 86));
        body.closeSubPath();
        g.setGradientFill (juce::ColourGradient (white, P (-12, 0), shade, P (26, 0), false));
        g.fillPath (body);
        // Glanzstreifen
        juce::Path shine;
        shine.startNewSubPath (P (-18, 40)); shine.lineTo (P (-13.5f, 80));
        g.setColour (juce::Colours::white.withAlpha (0.95f));
        g.strokePath (shine, juce::PathStrokeType (4.0f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (ink); g.strokePath (body, juce::PathStrokeType (ow, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Rand des unteren Bechers (zweiter Becher steckt darin) - breiter Ring
        juce::Path band;
        band.addRoundedRectangle (-30.0f * s, 25.0f * s, 60.0f * s, 11.0f * s, 4.0f * s);
        g.setGradientFill (juce::ColourGradient (white, P (-10, 0), shade, P (30, 0), false));
        g.fillPath (band);
        g.setColour (ink); g.strokePath (band, juce::PathStrokeType (ow));

        // oberer Becher
        juce::Path top;
        top.startNewSubPath (P (-28, 12)); top.lineTo (P (28, 12)); top.lineTo (P (27, 25)); top.lineTo (P (-27, 25)); top.closeSubPath();
        g.setGradientFill (juce::ColourGradient (white, P (-10, 0), shade, P (28, 0), false));
        g.fillPath (top);
        g.setColour (ink); g.strokePath (top, juce::PathStrokeType (ow, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Oeffnung mit lila Fuellung
        juce::Rectangle<float> rim (-28.0f * s, 6.0f * s, 56.0f * s, 13.0f * s);
        g.setColour (white); g.fillEllipse (rim);
        auto liquid = rim.reduced (4.0f * s, 2.6f * s);
        g.setGradientFill (juce::ColourGradient (purple, liquid.getTopLeft(), purpleDark, liquid.getBottomRight(), false));
        g.fillEllipse (liquid);
        // Eiswuerfel
        for (auto [x, y, w, a] : { std::tuple<float, float, float, float> { -16, 8.6f, 9, -0.25f }, { 9, 8.8f, 8, 0.3f } })
        {
            juce::Path cube;
            cube.addRoundedRectangle (-w * 0.5f * s, -w * 0.35f * s, w * s, w * 0.7f * s, 1.8f * s);
            cube.applyTransform (juce::AffineTransform::rotation (a).translated (x * s + w * 0.5f * s, y * s + 2.0f * s));
            g.setColour (purpleLight.withAlpha (0.9f)); g.fillPath (cube);
            g.setColour (purpleDark); g.strokePath (cube, juce::PathStrokeType (1.2f * s));
        }
        // Glanz auf der Fluessigkeit
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.fillEllipse (liquid.getX() + liquid.getWidth() * 0.55f, liquid.getY() + 1.0f * s, liquid.getWidth() * 0.22f, 2.2f * s);
        g.setColour (ink); g.drawEllipse (rim, ow);

        // Strohhalm-Schlaufe (die Kette laeuft hindurch)
        juce::Path loop;
        loop.startNewSubPath (P (-6, 12));
        loop.cubicTo (P (-7, 2), P (-4, -3), P (0, -3));
        loop.cubicTo (P (4, -3), P (7, 2), P (6, 12));
        g.setColour (ink);         g.strokePath (loop, juce::PathStrokeType (6.4f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (purple);      g.strokePath (loop, juce::PathStrokeType (3.8f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (purpleLight); g.strokePath (loop, juce::PathStrokeType (1.2f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Biegering aus Metall (verbindet die vorhandene Kette mit dem eigenen Motiv)
    inline void drawRing (juce::Graphics& g, juce::Point<float> c, float r, float s)
    {
        g.setColour (juce::Colour (0xff121214));
        g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 3.0f * s);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f2f6), c.x - r, c.y - r, juce::Colour (0xff6e6e7a), c.x + r, c.y + r, false));
        g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 1.7f * s);
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        juce::Path hi; hi.addCentredArc (c.x, c.y, r, r, 0.0f, -2.2f, -1.0f, true);
        g.strokePath (hi, juce::PathStrokeType (0.8f * s));
    }

    // eigenes Motiv als Anhaenger (lokale Koordinaten wie beim Becher: Kette kommt oben bei 0/0 an)
    inline void drawPendant (juce::Graphics& g, float s, const CharmImage::Pendant& pd)
    {
        const float u = s / CharmImage::Pendant::pxPerUnit;           // art-Pixel -> Bildschirm
        const juce::Point<float> ringC (0.0f, 3.0f * s);
        const float ringR = 4.6f * s;
        const float hookY = pd.hole ? ringC.y + ringR : ringC.y + ringR + 5.0f * s;   // Loch: Ring laeuft hindurch; Oese: Kappe dazwischen
        auto place = juce::AffineTransform::translation (-pd.hook.x, -pd.hook.y).scaled (u).translated (0.0f, hookY);
        {   // weicher Schatten etwas versetzt
            juce::Graphics::ScopedSaveState ss (g);
            g.setOpacity (0.30f);
            g.drawImageTransformed (pd.shadow, place.translated (2.5f * s, 4.0f * s));
        }
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImageTransformed (pd.art, place);
        if (pd.hole)
        {   // gebohrtes Loch mit heller Unterkante
            const float rh = 2.2f * s;
            const juce::Point<float> hc (0.0f, hookY);
            g.setColour (juce::Colour (0xff0b0b0e).withAlpha (0.85f)); g.fillEllipse (hc.x - rh, hc.y - rh, rh * 2, rh * 2);
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            juce::Path lip; lip.addCentredArc (hc.x, hc.y, rh, rh, 0.0f, 1.9f, 4.4f, true);
            g.strokePath (lip, juce::PathStrokeType (0.8f * s));
        }
        else
        {   // Metall-Oese (Kappe) auf der Oberkante, mit kleinem Auge fuer den Ring
            const float topY = hookY;                                  // hier beginnt das Motiv
            juce::Path cap; cap.addRoundedRectangle (-4.0f * s, topY - 3.2f * s, 8.0f * s, 6.4f * s, 2.0f * s);
            g.setColour (juce::Colour (0xff121214)); g.strokePath (cap, juce::PathStrokeType (2.2f * s));
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f2f6), -4.0f * s, topY - 3.0f * s, juce::Colour (0xff6e6e7a), 4.0f * s, topY + 3.0f * s, false));
            g.fillPath (cap);
            g.setColour (juce::Colours::white.withAlpha (0.7f)); g.fillRoundedRectangle (-2.8f * s, topY - 2.6f * s, 2.2f * s, 4.8f * s, 1.0f * s);
            const juce::Point<float> eye (0.0f, topY - 4.6f * s);
            g.setColour (juce::Colour (0xff121214)); g.drawEllipse (eye.x - 2.0f * s, eye.y - 2.0f * s, 4.0f * s, 4.0f * s, 2.4f * s);
            g.setColour (juce::Colour (0xffc8c8d0)); g.drawEllipse (eye.x - 2.0f * s, eye.y - 2.0f * s, 4.0f * s, 4.0f * s, 1.2f * s);
        }
        drawRing (g, ringC, ringR, s);
    }

    // Ganzer Anhaenger: Oese bei pivot, Kette um theta gedreht, Becher (oder eigenes Motiv) um phi
    inline void draw (juce::Graphics& g, juce::Point<float> pivot, float theta, float phi, float s = 1.0f, const CharmImage::Pendant* custom = nullptr)
    {
        juce::Graphics::ScopedSaveState ss (g);
        auto chainRot = juce::AffineTransform::rotation (-theta).translated (pivot);    // theta > 0 = Becher schwingt nach rechts
        auto cupAt = juce::Point<float> (0.0f, chainLength * s).transformedBy (chainRot);
        {
            juce::Graphics::ScopedSaveState s2 (g);
            g.addTransform (juce::AffineTransform::rotation (-phi).translated (cupAt));
            if (custom != nullptr && custom->isValid()) drawPendant (g, s, *custom);
            else drawCup (g, s);
        }
        {
            juce::Graphics::ScopedSaveState s2 (g);
            g.addTransform (chainRot);
            drawChain (g, s);
        }
        {
            juce::Graphics::ScopedSaveState s2 (g);
            g.addTransform (juce::AffineTransform::translation (pivot));
            drawClip (g, s);
        }
    }

    // ---------------------------------------------------------------- Fenster
    // Haengt oben im Fenster "owner" (innen). side: 0 aus, 1 links, 2 rechts (wird laufend aus getSide() gelesen).
    // Anhaenger INNERHALB des Programmfensters: haengt oben am Rand (links oder rechts) und schwingt,
    // wenn das Fenster bewegt wird. Eigene Kind-Komponente ganz oben, laesst alle Mausklicks durch.
    class Window : public juce::Component, private juce::Timer
    {
    public:
        static constexpr int W = 320, H = 240, pivotY = 0, inset = 90;
        static constexpr float scale = 1.25f;                            // Groesse des Anhaengers

        Window (juce::Component& ownerWindow, std::function<int()> side, std::function<juce::File()> image = {},
                std::function<CharmFx::Settings()> effects = {})
            : owner (ownerWindow), getSide (std::move (side)), getImage (std::move (image)), getFx (std::move (effects))
        {
            fxLayer.sys = &fx;
            owner.addChildComponent (fxLayer);
            setOpaque (false);
            setInterceptsMouseClicks (false, false);
            setWantsKeyboardFocus (false);
            setSize (W, H);
            owner.addChildComponent (this);
            startTimerHz (30);
        }
        ~Window() override
        {
            stopTimer();
            if (auto* p = fxLayer.getParentComponent()) p->removeChildComponent (&fxLayer);
            if (auto* p = getParentComponent()) p->removeChildComponent (this);
        }

        void paint (juce::Graphics& g) override
        {
            draw (g, { (float) W * 0.5f, (float) pivotY + 1.0f }, phys.theta, phys.phi, scale, pendant.isValid() ? &pendant : nullptr);
        }

        // Aufhaengepunkt im Fenster (oberer Rand innen), in Fenster-Koordinaten
        static juce::Point<int> anchorFor (juce::Rectangle<int> ownerLocal, int side)
        {
            int x = side == 1 ? ownerLocal.getX() + inset : ownerLocal.getRight() - inset;
            return { x, ownerLocal.getY() };
        }
        Physics phys;                                    // fuer Tests sichtbar
        const CharmImage::Pendant& currentPendant() const { return pendant; }
        const CharmFx::System& effects() const { return fx; }
        const juce::Component& effectsLayer() const { return fxLayer; }
        // Mitte des Anhaengers im Fenster (lokal) fuer die Partikel
        static juce::Point<float> pendantCentre (juce::Point<int> anchor, float theta, float phi)
        {
            auto chainEnd = juce::Point<float> (0.0f, chainLength * scale).transformedBy (juce::AffineTransform::rotation (-theta));
            auto body = juce::Point<float> (0.0f, 42.0f * scale).transformedBy (juce::AffineTransform::rotation (-phi));
            return anchor.toFloat() + chainEnd + body;
        }
        void tickForTest (float dt) { tick (dt); }
        bool assumeShowingForTest = false;                // Tests ohne echtes Fenster

    private:
        bool ownerVisible() const
        {
            if (assumeShowingForTest) return true;
            auto* dw = dynamic_cast<const juce::DocumentWindow*> (&owner);
            return owner.isShowing() && ! (dw != nullptr && dw->isMinimised());
        }

        void timerCallback() override { tick (juce::jlimit (0.005f, 0.1f, (float) getTimerInterval() / 1000.0f)); }

        void tick (float dt)
        {
            int side = getSide ? getSide() : 0;
            if (side == 0 || ! ownerVisible() || owner.getWidth() < inset * 2 + 40)
            {
                if (isVisible()) setVisible (false);
                if (fxLayer.isVisible()) { fx.clear(); fxLayer.setVisible (false); }
                tracker.has = false; phys.reset();
                if (getTimerInterval() < 100) startTimer (250);          // ruhend: selten nachsehen
                return;
            }
            refreshImage();
            auto local = anchorFor (owner.getLocalBounds(), side);
            // Bewegung des Fensters auf dem Bildschirm treibt das Pendel an
            auto screenAnchor = owner.getScreenPosition() + local;
            auto a = tracker.update (screenAnchor.toFloat(), dt);
            phys.step (a.x, a.y, dt);
            juce::Rectangle<int> b (local.x - W / 2, local.y - pivotY, W, H);
            if (getBounds() != b) setBounds (b);
            if (owner.getIndexOfChildComponent (this) != owner.getNumChildComponents() - 1) toFront (false);   // immer ueber dem Inhalt
            if (! isVisible()) setVisible (true);
            // Partikel: fliegen bei Bewegung vom Anhaenger durch das ganze Fenster
            const auto fxs = getFx ? getFx() : CharmFx::Settings { 0 };
            const auto pc = pendantCentre (local, phys.theta, phys.phi);
            const auto pv = hadPendant ? (pc - lastPendant) / dt : juce::Point<float>();
            lastPendant = pc; hadPendant = true;
            if (fxs.any() || ! fx.idle())
            {
                if (fxLayer.getBounds() != owner.getLocalBounds()) fxLayer.setBounds (owner.getLocalBounds());
                fx.update (dt, owner.getLocalBounds().toFloat(), pc, pv, a, tracker.vel.getDistanceFromOrigin(), fxs);
                if (! fxLayer.isVisible()) fxLayer.setVisible (true);
                const int myIndex = owner.getIndexOfChildComponent (this);
                if (owner.getIndexOfChildComponent (&fxLayer) != myIndex - 1) { fxLayer.toFront (false); toFront (false); }   // Partikel ueber dem Inhalt, unter dem Anhaenger
                auto now = fx.visibleArea().getSmallestIntegerContainer();
                auto dirty = lastFxArea.isEmpty() ? now : (now.isEmpty() ? lastFxArea : now.getUnion (lastFxArea));
                if (! dirty.isEmpty()) fxLayer.repaint (dirty.expanded (2));
                lastFxArea = now;
            }
            else if (fxLayer.isVisible()) fxLayer.setVisible (false);

            bool moving = ! phys.resting() || a.getDistanceFromOrigin() > 1.0f || ! fx.idle();
            if (moving || std::abs (phys.theta - drawnTheta) > 0.0005f || std::abs (phys.phi - drawnPhi) > 0.0005f)
            {
                drawnTheta = phys.theta; drawnPhi = phys.phi;
                repaint();
            }
            int want = moving ? 16 : 40;                                 // ~60 Bilder/s beim Schwingen, sonst 25/s
            if (getTimerInterval() != want) startTimer (want);
        }

        // eigenes Motiv: neu laden, wenn sich die Datei (Pfad oder Stand) aendert; leer = Original-Becher
        void refreshImage()
        {
            auto f = getImage ? getImage() : juce::File();
            const auto stamp = f.existsAsFile() ? f.getLastModificationTime().toMilliseconds() : 0;
            if (f == loadedFile && stamp == loadedStamp) return;
            loadedFile = f; loadedStamp = stamp;
            pendant = f.existsAsFile() ? CharmImage::loadPendant (f) : CharmImage::Pendant {};
            repaint();
        }
        juce::Component& owner;
        std::function<int()> getSide;
        std::function<juce::File()> getImage;
        std::function<CharmFx::Settings()> getFx;
        CharmFx::System fx;
        CharmFx::Layer fxLayer;
        juce::Point<float> lastPendant; bool hadPendant = false;
        juce::Rectangle<int> lastFxArea;
        CharmImage::Pendant pendant;
        juce::File loadedFile; juce::int64 loadedStamp = -1;
        Tracker tracker;
        float drawnTheta = 1.0f, drawnPhi = 1.0f;
    };
}
