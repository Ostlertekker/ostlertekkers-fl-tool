#pragma once
#include <JuceHeader.h>
#include <map>

// Bewegungen der Oberflaeche an einer Stelle: Schalter (Squash), Reiter (Glide), Menues (wachsen aus dem Knopf) und
// Lautstaerke-Regler (Neigung). Gerechnet wird beim Zeichnen nach der vergangenen Zeit; ist alles am Ziel, laeuft nichts mehr.
namespace Motion
{
    inline bool& off() { static bool b = false; return b; }                // Standbilder oder "Bewegung reduzieren" im System
    inline bool still (const juce::Component& c) { return off() || ! c.isShowing(); }

    // Takt: ein Schritt je Bild des Bildschirms (60, 120 ... Hz), alle Bewegungen eines Bildes rechnen mit derselben Zeit.
    // Ein eigener Timer verpasst regelmaessig das naechste Bild, das sieht man als Ruckeln.
    inline double& frameTime() { static double t = 0; return t; }
    inline double now() { const double real = juce::Time::getMillisecondCounterHiRes(); return std::abs (real - frameTime()) < 30.0 ? frameTime() : real; }
    constexpr double longestStep = 25.0;                                   // haengt das Programm kurz, geht es weiter statt zu springen

    // Laeuft an einer Komponente mit, bis step false liefert. Raeumt sich selbst weg, auch wenn die Komponente verschwindet
    class Runner : private juce::ComponentListener, private juce::Timer
    {
    public:
        using Step = std::function<bool (double ms)>;                      // ms seit dem letzten Bild
        static void start (juce::Component& c, Step step) { new Runner (c, std::move (step)); }
    private:
        Runner (juce::Component& c, Step st) : owner (&c), step (std::move (st))
        {
            c.addComponentListener (this);
            sync = std::make_unique<juce::VBlankAttachment> (&c, [this] (double seconds) { frame (seconds * 1000.0); });
            startTimer (120);
        }
        ~Runner() override { sync = nullptr; if (owner != nullptr) owner->removeComponentListener (this); }
        void frame (double stamp)
        {
            if (ended) return;
            const double real = juce::Time::getMillisecondCounterHiRes(); heard = real;
            double& shift = clockShift();                                  // Bildschirm-Uhr auf die Programm-Uhr umrechnen
            if (std::abs (stamp + shift - real) > 25.0) shift = real - stamp;
            frameTime() = juce::jmax (frameTime(), stamp + shift);
            if (std::abs (frameTime() - real) > 30.0) frameTime() = real;
            const double ms = last > 0 ? juce::jlimit (0.0, longestStep, stamp - last) : 8.0; last = stamp;
            if (step (ms)) return;
            ended = true; stopTimer(); juce::MessageManager::callAsync ([alive = std::weak_ptr<int> (token), this] { if (! alive.expired()) delete this; });   // nicht mitten im eigenen Aufruf
        }
        // kommt vom Bildschirm kein Takt (Fenster auf keinem Bildschirm): trotzdem zu Ende bringen, nichts bleibt halb stehen
        void timerCallback() override { if (const double real = juce::Time::getMillisecondCounterHiRes(); real - heard > 100.0) frame (real - clockShift()); }
        static double& clockShift() { static double d = 0; return d; }
        void componentBeingDeleted (juce::Component& c) override { c.removeComponentListener (this); sync = nullptr; owner = nullptr; delete this; }
        juce::Component* owner; Step step; std::unique_ptr<juce::VBlankAttachment> sync; double last = 0, heard = juce::Time::getMillisecondCounterHiRes(); bool ended = false;
        std::shared_ptr<int> token = std::make_shared<int> (0);
    };

    // Im naechsten Bild noch einmal zeichnen (aus paint() heraus). Ohne neue Bitte hoert es nach ein paar Bildern auf
    struct Repaints { juce::Rectangle<int> area; bool all = false; int idle = 0; };
    inline std::map<juce::Component*, std::shared_ptr<Repaints>>& repaints() { static std::map<juce::Component*, std::shared_ptr<Repaints>> m; return m; }
    inline void again (juce::Component& c, juce::Rectangle<int> area = {})
    {
        struct Gone { juce::Component* c; std::shared_ptr<Repaints> r; ~Gone() { auto it = repaints().find (c); if (it != repaints().end() && it->second == r) repaints().erase (it); } };
        auto& r = repaints()[&c];
        const bool fresh = r == nullptr; if (fresh) r = std::make_shared<Repaints>();
        r->idle = 0; if (area.isEmpty()) r->all = true; else r->area = r->area.isEmpty() ? area : r->area.getUnion (area);
        if (! fresh) return;
        Runner::start (c, [gone = std::make_shared<Gone> (Gone { &c, r })] (double)
        {
            auto& q = *gone->r;
            if (q.all) gone->c->repaint(); else if (! q.area.isEmpty()) gone->c->repaint (q.area);
            q.all = false; q.area = {};
            if (++q.idle < 8) return true;
            repaints().erase (gone->c); return false;                      // ab hier darf eine neue Bitte neu starten
        });
    }
    inline float number (const juce::Component& c, const juce::Identifier& k, float fallback) { return (float) (double) c.getProperties().getWithDefault (k, fallback); }

    // ------------------------------------------------ Schalter: federt ans Ziel, streckt sich unterwegs, staucht sich am Anschlag
    struct Switch { float at = 0, speed = 0, press = 0; };
    inline void advance (Switch& s, float want, float pressed, double ms)
    {
        for (double left = juce::jlimit (0.0, 2 * longestStep, ms); left > 0; left -= 4.0)
        {
            const float dt = (float) juce::jmin (4.0, left) * 0.001f;
            s.speed += (430.0f * (want - s.at) - 26.0f * s.speed) * dt;
            s.at += s.speed * dt;
            s.press += (pressed - s.press) * juce::jmin (1.0f, dt * 26.0f);
        }
    }
    inline Switch toggle (juce::Component& b, bool on, bool down)
    {
        static const juce::Identifier kAt ("mAt"), kSpeed ("mSpeed"), kPress ("mPress"), kTime ("mTime");
        const float want = on ? 1.0f : 0.0f, pressed = down ? 1.0f : 0.0f;
        Switch s { number (b, kAt, want), number (b, kSpeed, 0.0f), number (b, kPress, 0.0f) };
        const bool rest = std::abs (want - s.at) < 0.004f && std::abs (s.speed) < 0.05f && std::abs (pressed - s.press) < 0.02f;
        auto& p = b.getProperties(); const double t = now(), last = (double) p.getWithDefault (kTime, 0.0);
        if (still (b) || rest) { s = { want, 0.0f, still (b) ? 0.0f : pressed }; p.set (kTime, 0.0); }
        else { advance (s, want, pressed, last > 0 ? juce::jmin (longestStep, t - last) : 8.0); p.set (kTime, t); again (b); }
        p.set (kAt, s.at); p.set (kSpeed, s.speed); p.set (kPress, s.press);
        return s;
    }
    // Knopf des Schalters: immer ganz innerhalb der Schiene
    inline juce::Rectangle<float> knob (juce::Rectangle<float> track, float inset, float width, const Switch& s)
    {
        const float h = track.getHeight() - 2 * inset, at = juce::jlimit (0.0f, 1.0f, s.at), past = std::abs (s.at - at);
        const float stretch = juce::jmin (0.34f, std::abs (s.speed) * 0.036f) + 0.16f * s.press;
        const float w = width * (1.0f + stretch - juce::jmin (0.2f, past * 2.4f));
        const float tall = juce::jmin (track.getHeight() - 1.0f, h * (1.0f - 0.42f * stretch + juce::jmin (0.12f, past * 1.6f)));
        const float centre = track.getX() + inset + width * 0.5f + (track.getWidth() - 2 * inset - width) * at;
        float x = s.at > 1.0f ? track.getRight() - inset - w : s.at < 0.0f ? track.getX() + inset : centre - w * 0.5f;
        x = juce::jlimit (track.getX() + inset, juce::jmax (track.getX() + inset, track.getRight() - inset - w), x);
        return { x, track.getCentreY() - tall * 0.5f, w, tall };
    }

    // ------------------------------------------------ Knoepfe: hellen beim Zeigen weich auf und geben beim Druecken etwas nach
    struct Touch
    {
        float glow = 0, press = 0;
        // Schrumpft hoechstens 4 %, breite Knoepfe nur um wenige Pixel
        float scale (float width) const { return 1.0f - press * juce::jmin (0.04f, 5.0f / juce::jmax (1.0f, width)); }
        bool settled (float g, float p) const { return std::abs (g - glow) < 0.01f && std::abs (p - press) < 0.01f; }
        void advance (float g, float p, double ms)
        {
            const float dt = (float) juce::jlimit (0.0, longestStep, ms) * 0.001f;
            glow += (g - glow) * (1.0f - std::exp (-dt * (g > glow ? 28.0f : 14.0f)));
            press += (p - press) * (1.0f - std::exp (-dt * (p > press ? 40.0f : 15.0f)));      // schnell hinein, weich zurueck
        }
    };
    inline Touch touch (juce::Component& b, bool over, bool down)
    {
        static const juce::Identifier kGlow ("bGlow"), kPress ("bPress"), kTime ("bTime");
        const float g = b.isEnabled() && (over || down) ? 1.0f : 0.0f, p = b.isEnabled() && down ? 1.0f : 0.0f;
        Touch s { number (b, kGlow, g), number (b, kPress, p) };
        auto& q = b.getProperties(); const double t = now(), last = (double) q.getWithDefault (kTime, 0.0);
        if (still (b)) { s = { g, 0.0f }; q.set (kTime, 0.0); }
        else if (s.settled (g, p)) { s = { g, p }; q.set (kTime, 0.0); }
        else
        {
            again (b);
            if (last > 0 && t - last < 1.0) return s;                      // Flaeche und Schrift desselben Bildes: gleicher Stand
            s.advance (g, p, last > 0 ? t - last : 8.0); q.set (kTime, t);
        }
        q.set (kGlow, s.glow); q.set (kPress, s.press);
        return s;
    }
    inline void shrink (juce::Graphics& g, const juce::Component& b, const Touch& s)
    {
        if (s.press <= 0.0f) return;
        const auto c = b.getLocalBounds().toFloat().getCentre(); const float k = s.scale ((float) b.getWidth());
        g.addTransform (juce::AffineTransform::scale (k, k, c.x, c.y));
    }

    // ------------------------------------------------ Auswahl-Kapsel: die vordere Kante eilt voraus, die hintere zieht nach
    struct Glide
    {
        float lo = 0, hi = 0, vLo = 0, vHi = 0; int id = -1; double last = 0; bool moving = false, forward = true;
        void reset() { id = -1; moving = false; vLo = vHi = 0; }
        // Feder ohne Ueberschwingen: faehrt weich an und bremst weich ab (genau geloest, haengt nicht von der Bildrate ab)
        static void spring (float& x, float& v, float want, float speed, float dt)
        {
            const float d = x - want, k = v + speed * d, e = std::exp (-speed * dt);
            x = want + (d + k * dt) * e; v = (v - speed * k * dt) * e;
        }
        void advance (float wantLo, float wantHi, double ms)
        {
            const float dt = (float) juce::jlimit (0.0, longestStep, ms) * 0.001f;
            spring (lo, vLo, wantLo, forward ? 19.0f : 29.0f, dt);
            spring (hi, vHi, wantHi, forward ? 29.0f : 19.0f, dt);
            if (std::abs (wantLo - lo) < 0.25f && std::abs (wantHi - hi) < 0.25f && std::abs (vLo) + std::abs (vHi) < 12.0f) { lo = wantLo; hi = wantHi; vLo = vHi = 0; moving = false; }
        }
        // selected: Nummer der Auswahl. Aendert sich nur die Groesse des Fensters, springt die Kapsel mit
        void step (juce::Component& host, int selected, float wantLo, float wantHi, juce::Rectangle<int> area = {})
        {
            const double t = now();
            if (still (host) || id < 0) { lo = wantLo; hi = wantHi; vLo = vHi = 0; moving = false; }
            else if (selected != id) { if (! moving) last = t - 8.0; moving = true; forward = wantLo + wantHi > lo + hi; }
            id = selected;
            if (! moving) { lo = wantLo; hi = wantHi; return; }
            advance (wantLo, wantHi, t - last); last = t;
            if (moving) again (host, area);
        }
    };

    // ------------------------------------------------ Lautstaerke-Regler neigen sich je nach Geschwindigkeit
    inline void asVolume (juce::Component& c, bool yes = true) { c.getProperties().set ("volume", yes); }
    inline bool isVolume (const juce::Component& c) { return c.getProperties()["volume"]; }
    constexpr float maxTilt = 0.34f;                                       // rund 20 Grad
    // Die Maus meldet sich nicht in jedem Bild: erst die Geschwindigkeit glaetten, dann den Winkel weich nachziehen
    struct Lean
    {
        float pace = 0, angle = 0, turn = 0;
        bool rest() const { return angle == 0.0f && pace == 0.0f && turn == 0.0f; }
        void advance (float pixels, double ms, bool held)
        {
            const float dt = (float) juce::jlimit (1.0, 2 * longestStep, ms);
            pace += ((held ? pixels / dt : 0.0f) - pace) * (1.0f - std::exp (-dt / 55.0f));
            Glide::spring (angle, turn, juce::jlimit (-maxTilt, maxTilt, pace * 0.42f), 24.0f, dt * 0.001f);
            if (std::abs (angle) < 0.003f && std::abs (pace) < 0.006f && std::abs (turn) < 0.06f) { angle = turn = 0; if (pixels == 0.0f) pace = 0; }
        }
    };
    inline float tilt (juce::Slider& s, float position)                    // position in Pixeln entlang des Weges
    {
        static const juce::Identifier kPos ("tPos"), kTime ("tTime"), kPace ("tPace"), kLean ("tLean"), kTurn ("tTurn");
        if (! isVolume (s)) return 0.0f;
        auto& p = s.getProperties(); const double t = now(), last = (double) p.getWithDefault (kTime, 0.0);
        const float moved = position - number (s, kPos, position);
        Lean l { number (s, kPace, 0), number (s, kLean, 0), number (s, kTurn, 0) };
        if (still (s)) l = {};
        else
        {
            if (l.rest() && moved == 0.0f) { p.set (kPos, position); p.set (kTime, t); return 0.0f; }
            if (! l.rest() && t - last < 1.0) { again (s); return l.angle; }        // zweimal im selben Bild gezeichnet
            l.advance (moved, l.rest() ? 16.0 : t - last, s.isMouseButtonDown (true) || s.isMouseOver (true));
            if (! l.rest()) again (s);
        }
        p.set (kPos, position); p.set (kTime, t); p.set (kPace, l.pace); p.set (kLean, l.angle); p.set (kTurn, l.turn);
        return l.angle;
    }

    // ------------------------------------------------ Menues wachsen aus der Stelle, an der sie geoeffnet wurden
    inline float soft (float t) { const float u = juce::jlimit (0.0f, 1.0f, t); return u * u * (3.0f - 2.0f * u); }
    inline float menuScale (float t, float depth = 0.5f) { const float u = 1.0f - juce::jlimit (0.0f, 1.0f, t); return 1.0f - depth * u * u * u; }
    class MenuGrow : private juce::ImageEffectFilter, private juce::ComponentListener, private juce::Timer
    {
    public:
        static constexpr double length = 230.0;
        static void attach (juce::Component& menu)
        {
            if (off() || menu.isOpaque() || menu.getLocalBounds().isEmpty()) return;      // ohne durchsichtige Fenster gaebe es schwarze Ecken
            auto r = menu.getScreenBounds().toFloat();
            auto p = r.getConstrainedPoint (juce::Desktop::getMousePosition().toFloat()) - r.getPosition();
            new MenuGrow (menu, { p.x / r.getWidth(), p.y / r.getHeight() }, 0.5f);       // loescht sich am Ende selbst
        }
        // Dialoge kommen aus ihrer Mitte, nur ein kleines Stueck. Vor dem Anzeigen aufrufen
        static void pop (juce::Component& dialog)
        {
            if (juce::Desktop::canUseSemiTransparentWindows()) dialog.setOpaque (false);  // runde Ecken, auch ohne Bewegung
            if (off() || dialog.isOpaque() || dialog.getLocalBounds().isEmpty()) return;
            new MenuGrow (dialog, { 0.5f, 0.5f }, 0.08f);
        }
    private:
        MenuGrow (juce::Component& c, juce::Point<float> from, float deep) : menu (c), origin (from), depth (deep)
        {
            menu.addComponentListener (this); menu.setComponentEffect (this); startTimer (1500);      // spaetestens dann ist das Menue fertig
            Runner::start (menu, [alive = std::weak_ptr<int> (token), this] (double ms)
            {
                if (alive.expired()) return false;
                if (drawn) passed += ms;
                if (passed >= length) { finish(); return false; }
                menu.repaint(); return true;
            });
        }
        void applyEffect (juce::Image& src, juce::Graphics& g, float, float alpha) override
        {
            drawn = true;
            const float t = (float) (passed / length), k = menuScale (t, depth);
            g.addTransform (juce::AffineTransform::scale (k, k, origin.x * (float) src.getWidth(), origin.y * (float) src.getHeight()));
            g.setOpacity (alpha * soft (t * 2.2f));
            g.drawImageAt (src, 0, 0);
        }
        void timerCallback() override { finish(); }
        void finish() { stopTimer(); menu.removeComponentListener (this); menu.setComponentEffect (nullptr); delete this; }
        void componentBeingDeleted (juce::Component&) override { stopTimer(); menu.removeComponentListener (this); delete this; }
        juce::Component& menu; juce::Point<float> origin; float depth; double passed = 0; bool drawn = false; std::shared_ptr<int> token = std::make_shared<int> (0);
    };

    // ------------------------------------------------ Seite blendet ein: einmal als Bild festhalten, sonst wuerde sie in jedem Bild neu gezeichnet
    inline void fadeIn (juce::Component& page, double length = 170.0)
    {
        if (still (page)) { page.setAlpha (1.0f); return; }
        page.setAlpha (0.0f); page.setBufferedToImage (true);
        const int run = (int) page.getProperties().getWithDefault ("fade", 0) + 1; page.getProperties().set ("fade", run);
        Runner::start (page, [&page, run, length, passed = 0.0] (double ms) mutable
        {
            if ((int) page.getProperties()["fade"] != run) return false;
            passed += ms; page.setAlpha (soft ((float) (passed / length)));
            if (passed < length && page.isVisible()) return true;
            page.setAlpha (1.0f); page.setBufferedToImage (false); return false;
        });
    }
}
