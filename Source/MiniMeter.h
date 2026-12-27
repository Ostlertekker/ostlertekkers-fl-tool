#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <cmath>
#include "AppSettings.h"
#include "FLAudio.h"
#include "Platform.h"
#include "Theme.h"
#include "Text.h"

// Mini-Meter: kleines Fenster ueber FL, das auf die Musik aus FL reagiert (Pegel, Spektrum oder Wellenform, Stereobild, Lautheit)
namespace MiniMeter
{
    // Lautheit nach ITU-R BS.1770: Vorfilter (Hochregal + Hochpass), Koeffizienten fuer jede Abtastrate gerechnet
    struct KWeight
    {
        struct Biquad { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
                        double run (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; } };
        Biquad shelf, high;
        void prepare (double sr)
        {
            const double pi = juce::MathConstants<double>::pi;
            { const double f = 1681.974450955533, g = 3.999843853973347, q = 0.7071752369554196, k = std::tan (pi * f / sr), vh = std::pow (10.0, g / 20.0), vb = std::pow (vh, 0.4996667741545416), a0 = 1 + k / q + k * k;
              shelf = { (vh + vb * k / q + k * k) / a0, 2 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0 }; }
            { const double f = 38.13547087602444, q = 0.5003270373238773, k = std::tan (pi * f / sr), a0 = 1 + k / q + k * k;
              high = { 1, -2, 1, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0 }; }
        }
        double run (double x) { return high.run (shelf.run (x)); }
    };

    // Audio-Thread schreibt, Oberflaeche liest: nur Atomics, nichts wartet
    class Engine
    {
    public:
        static constexpr int ringSize = 1 << 15, fftOrder = 12, fftSize = 1 << fftOrder, bandCount = 72;
        void push (const float* l, const float* r, int n, int step, double sr)
        {
            if (std::abs (sr - rate.load()) > 0.5 || ! ready) { rate = sr; for (auto& k : weight) k.prepare (sr); blockLen = juce::jmax (1, (int) (sr * 0.1)); blockFill = 0; blockSum = 0; ready = true; }
            auto w = writePos.load (std::memory_order_relaxed);
            float pl = 0, pr = 0;
            for (int i = 0; i < n; ++i)
            {
                float a = l[i * step], b = r[i * step];
                if (! std::isfinite (a)) a = 0; if (! std::isfinite (b)) b = 0;
                ringL[(size_t) (w & (ringSize - 1))].store (a, std::memory_order_relaxed); ringR[(size_t) (w & (ringSize - 1))].store (b, std::memory_order_relaxed); ++w;
                pl = juce::jmax (pl, std::abs (a)); pr = juce::jmax (pr, std::abs (b));
                const double ka = weight[0].run (a), kb = weight[1].run (b); blockSum += ka * ka + kb * kb;
                if (++blockFill == blockLen)
                {
                    blocks[(size_t) (blockPos % 30)].store ((float) (blockSum / blockLen)); ++blockPos; blockFill = 0; blockSum = 0;
                    auto mean = [this] (int count) { double s = 0; for (int k = 0; k < count; ++k) s += k < blockPos ? blocks[(size_t) ((blockPos - 1 - k) % 30)].load() : 0.0f; return s / juce::jmax (1, juce::jmin (count, blockPos)); };
                    auto lufs = [] (double p) { return p > 1e-10 ? (float) (-0.691 + 10.0 * std::log10 (p)) : -100.0f; };
                    momentary = lufs (mean (4)); shortTerm = lufs (mean (30));
                }
            }
            writePos.store (w, std::memory_order_release);
            // Spitzen bis zum naechsten Lesen sammeln
            for (auto [slot, v] : { std::pair<std::atomic<float>*, float> { &peakL, pl }, { &peakR, pr } }) { float old = slot->load(); while (v > old && ! slot->compare_exchange_weak (old, v)) {} }
        }
        std::pair<float, float> takePeaks() { return { peakL.exchange (0.0f), peakR.exchange (0.0f) }; }
        // Die letzten n Werte (aelteste zuerst)
        void latest (float* l, float* r, int n) const
        {
            const auto w = writePos.load (std::memory_order_acquire);
            for (int i = 0; i < n; ++i) { const auto k = (size_t) ((w - (juce::uint32) n + (juce::uint32) i) & (ringSize - 1)); l[i] = ringL[k].load (std::memory_order_relaxed); r[i] = ringR[k].load (std::memory_order_relaxed); }
        }
        juce::uint32 position() const { return writePos.load(); }
        double sampleRate() const { return rate.load(); }
        float lufsMomentary() const { return momentary.load(); }
        float lufsShort() const { return shortTerm.load(); }
        static float bandFrequency (float x) { return 25.0f * std::pow (18000.0f / 25.0f, x); }        // x 0..1

        // Spektrum in dB (0 dB = Sinus mit Vollausschlag), logarithmisch verteilte Baender
        void spectrum (std::array<float, bandCount>& out)
        {
            latest (tmpL.data(), tmpR.data(), fftSize);
            std::fill (work.begin(), work.end(), 0.0f);
            for (int i = 0; i < fftSize; ++i) work[(size_t) i] = 0.5f * (tmpL[(size_t) i] + tmpR[(size_t) i]) * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (fftSize - 1)));
            fft.performFrequencyOnlyForwardTransform (work.data(), true);
            const double hz = rate.load() / fftSize;
            for (int b = 0; b < bandCount; ++b)
            {
                const double f0 = bandFrequency ((float) b / bandCount) / hz, f1 = bandFrequency ((float) (b + 1) / bandCount) / hz; float m = 0;
                if (f1 - f0 < 1.5) { const double x = (f0 + f1) * 0.5; const int k = juce::jlimit (0, fftSize / 2 - 2, (int) x); m = juce::jmap ((float) (x - k), work[(size_t) k], work[(size_t) k + 1]); }     // Tiefen: zwischen den Punkten
                else for (int k = juce::jmax (1, (int) f0); k <= juce::jmin (fftSize / 2 - 1, (int) f1); ++k) m = juce::jmax (m, work[(size_t) k]);
                out[(size_t) b] = juce::Decibels::gainToDecibels (m / (fftSize * 0.25f), -100.0f);
            }
        }
        // -1 = gegenphasig, 0 = unabhaengig, 1 = mono
        static float correlation (const float* l, const float* r, int n)
        {
            double a = 0, b = 0, c = 0; for (int i = 0; i < n; ++i) { a += l[i] * r[i]; b += l[i] * l[i]; c += r[i] * r[i]; }
            return b * c > 1e-12 ? (float) (a / std::sqrt (b * c)) : 0.0f;
        }
    private:
        std::array<std::atomic<float>, ringSize> ringL {}, ringR {}; std::atomic<juce::uint32> writePos { 0 };
        std::atomic<double> rate { 48000.0 }; std::atomic<float> peakL { 0 }, peakR { 0 }, momentary { -100 }, shortTerm { -100 };
        std::array<std::atomic<float>, 30> blocks {}; int blockPos = 0, blockFill = 0, blockLen = 4800; double blockSum = 0; KWeight weight[2]; bool ready = false;
        juce::dsp::FFT fft { fftOrder }; std::array<float, fftSize> tmpL {}, tmpR {}; std::array<float, fftSize * 2> work {};
    };

    class View : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        explicit View (AppSettings& s, bool listen = true) : settings (s)
        {
            setOpaque (true); setWantsKeyboardFocus (false); setMouseClickGrabsKeyboardFocus (false);
            setTitle ("Mini-Meter");
            addAndMakeVisible (closeBtn); closeBtn.setTitle (de ("Mini-Meter ausblenden"));
            closeBtn.onClick = [this] { if (onHide) onHide(); };
            limits.setSizeLimits (260, 84, 1600, 420);
            corner = std::make_unique<juce::ResizableCornerComponent> (this, &limits); addAndMakeVisible (*corner); corner->setAlpha (0.35f);
            if (listen) source = FLAudio::listen ([this] (const float* l, const float* r, int n, int step, double hz) { engine.push (l, r, n, step, hz); });
            bands.fill (-100.0f); lastSound = juce::Time::getMillisecondCounter();
            startTimerHz (40);
        }
        ~View() override { stopTimer(); source.reset(); }
        std::function<void()> onHide, onMoved;
        Engine& getEngine() { return engine; }
        juce::String hint() const
        {
            if (source == nullptr) return {};
            switch (source->state())
            {
                case FLAudio::State::waitingForFL: return de ("Warte auf FL Studio …");
                case FLAudio::State::starting:     return de ("Verbinde mit FL Studio …");
                case FLAudio::State::unsupported:  return de ("Braucht macOS 14.2 oder neuer");
                case FLAudio::State::failed:       return
                   #if JUCE_MAC
                    de ("Kein Zugriff: Systemeinstellungen → Datenschutz → Systemaudio erlauben");
                   #else
                    de ("Kein Zugriff auf den Ton von FL");
                   #endif
                default: break;
            }
            if (juce::Time::getMillisecondCounter() - lastSound < 8000) return {};
           #if JUCE_MAC
            return de ("Kein Ton. In FL Play drücken – sonst Systemaudio in den Mac-Einstellungen unter Datenschutz erlauben");
           #else
            return de ("Kein Ton. In FL Play drücken – sonst in FL „FL Studio ASIO“ statt des Treibers der Soundkarte wählen");
           #endif
        }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (juce::Colour (0xff0b0b0d));
            auto r = getLocalBounds().reduced (10, 8); r.removeFromTop (2);
            const auto accent = Theme::red; const int w = getWidth();
            auto label = [&g] (juce::Rectangle<int> a, const juce::String& t, float size, juce::Colour c, juce::Justification j = juce::Justification::centred, bool bold = false)
            { g.setColour (c); g.setFont (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)); g.drawText (t, a, j, false); };
            auto db = [] (float v) { return v <= -99.0f ? juce::String::fromUTF8 ("–∞") : juce::String (v, 1); };
            // Pegel links/rechts
            auto lv = r.removeFromLeft (54); auto text = lv.removeFromBottom (14); label (text, db (holdMax), 11.0f, holdMax > -0.1f ? juce::Colour (0xffff453a) : Theme::dim);
            for (int c = 0; c < 2; ++c)
            {
                auto bar = lv.withTrimmedLeft (c * 27 + 4).withWidth (20).toFloat();
                g.setColour (juce::Colour (0xff1b1b1f)); g.fillRoundedRectangle (bar, 3.0f);
                auto y = [&bar] (float d) { return bar.getBottom() - bar.getHeight() * juce::jlimit (0.0f, 1.0f, (d + 54.0f) / 54.0f); };
                juce::ColourGradient cg (juce::Colour (0xffff453a), 0, bar.getY(), accent.darker (0.35f), 0, bar.getBottom(), false); cg.addColour (0.12, juce::Colour (0xffffb340)); cg.addColour (0.3, accent);
                g.setGradientFill (cg); const float top = y (level[c]); if (bar.getBottom() - top > 1) g.fillRoundedRectangle (bar.withTop (top), 3.0f);
                g.setColour (hold[c] > -0.1f ? juce::Colour (0xffff453a) : juce::Colours::white.withAlpha (0.85f)); if (hold[c] > -54.0f) g.fillRect (bar.getX(), y (hold[c]), bar.getWidth(), 1.5f);
            }
            r.removeFromLeft (10);
            // Lautheit und Stereobild nur, wenn Platz ist
            if (w >= 400) { auto n = r.removeFromRight (64); const int h = n.getHeight() / 2;
                for (int i = 0; i < 2; ++i) { auto b = n.removeFromTop (h); label (b.removeFromTop (13), i ? "LUFS 3 s" : "LUFS", 9.5f, Theme::dim); label (b, db (i ? engine.lufsShort() : engine.lufsMomentary()), 17.0f, Theme::chrome, juce::Justification::centredTop, true); }
                r.removeFromRight (8); }
            if (w >= 520)
            {
                auto s = r.removeFromRight (juce::jmin (r.getHeight() + 6, 150)); r.removeFromRight (10); auto cb = s.removeFromBottom (10).reduced (4, 2).toFloat();
                g.setColour (juce::Colour (0xff1b1b1f)); g.fillRoundedRectangle (cb, 3.0f);
                g.setColour (corr < 0 ? juce::Colour (0xffff453a) : Theme::ok); g.fillEllipse (juce::Rectangle<float> (6, 6).withCentre ({ cb.getX() + 3 + (cb.getWidth() - 6) * (corr + 1) * 0.5f, cb.getCentreY() }));
                auto box = s.toFloat().reduced (2); const auto mid = box.getCentre(); const float rad = juce::jmin (box.getWidth(), box.getHeight()) * 0.5f;
                g.setColour (juce::Colour (0xff1b1b1f)); juce::Path d; d.addQuadrilateral (mid.x, mid.y - rad, mid.x + rad, mid.y, mid.x, mid.y + rad, mid.x - rad, mid.y); g.fillPath (d);
                g.setColour (accent.withAlpha (0.75f));
                for (int i = 0; i < scope; i += 2) { const float a = sl[(size_t) i], b = sr[(size_t) i], x = (b - a) * 0.5f, y = (a + b) * 0.5f; g.fillRect (mid.x + juce::jlimit (-1.0f, 1.0f, x) * rad - 0.7f, mid.y - juce::jlimit (-1.0f, 1.0f, y) * rad - 0.7f, 1.4f, 1.4f); }
            }
            // Mitte: Spektrum oder Wellenform
            auto m = r.toFloat();
            g.setColour (juce::Colour (0xff141417)); g.fillRoundedRectangle (m, 5.0f);
            if (settings.meterWave)
            {
                const float cy = m.getCentreY(), hh = m.getHeight() * 0.48f; const int n = juce::jmin ((int) m.getWidth() / 2, (int) wave.size());
                for (int i = 0; i < n; ++i)
                {
                    const auto& c = wave[(size_t) ((wavePos - 1 - i + 2 * (int) wave.size()) % (int) wave.size())]; const float x = m.getRight() - 2.0f * (float) (i + 1);
                    g.setColour (accent.interpolatedWith (juce::Colour (0xff64d2ff), c.high).withAlpha (0.9f)); const float a = juce::jmin (1.0f, c.top) * hh, b = juce::jmin (1.0f, -c.bottom) * hh; g.fillRect (x, cy - a, 1.6f, juce::jmax (1.0f, a + b));
                }
            }
            else
            {
                juce::Path p; const float bw = m.getWidth() / Engine::bandCount;
                auto yOf = [&m] (float d, float f) { const float tilt = 3.0f * std::log2 (f / 1000.0f); return m.getBottom() - m.getHeight() * juce::jlimit (0.0f, 1.0f, (d + tilt + 72.0f) / 72.0f); };   // 3 dB je Oktave, wie das Ohr Musik empfindet
                p.startNewSubPath (m.getX(), m.getBottom());
                for (int b = 0; b < Engine::bandCount; ++b) p.lineTo (m.getX() + bw * ((float) b + 0.5f), yOf (bands[(size_t) b], Engine::bandFrequency (((float) b + 0.5f) / Engine::bandCount)));
                p.lineTo (m.getRight(), m.getBottom()); p.closeSubPath();
                juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (r);
                for (float f : { 100.0f, 1000.0f, 10000.0f }) { const float x = m.getX() + m.getWidth() * std::log (f / 25.0f) / std::log (18000.0f / 25.0f); g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRect (x, m.getY(), 1.0f, m.getHeight());
                    label (juce::Rectangle<int> ((int) x + 3, (int) m.getY() + 1, 30, 11), f < 1000 ? "100" : f < 5000 ? "1k" : "10k", 9.0f, Theme::dim.withAlpha (0.7f), juce::Justification::centredLeft); }
                juce::ColourGradient cg (accent.withAlpha (0.85f), 0, m.getY(), accent.withAlpha (0.12f), 0, m.getBottom(), false); g.setGradientFill (cg); g.fillPath (p);
                g.setColour (accent.brighter (0.3f)); g.strokePath (p, juce::PathStrokeType (1.2f));
            }
            if (auto h = hint(); h.isNotEmpty()) { g.setColour (juce::Colour (0xcc0b0b0d)); g.fillRoundedRectangle (m, 5.0f); g.setColour (Theme::chrome); g.setFont (juce::FontOptions (12.5f)); g.drawFittedText (h, r.reduced (8, 2), juce::Justification::centred, 4, 0.8f); }
            g.setColour (juce::Colours::white.withAlpha (0.10f)); g.drawRect (getLocalBounds());
        }
        void resized() override { closeBtn.setBounds (getWidth() - 20, 3, 16, 16); corner->setBounds (getWidth() - 14, getHeight() - 14, 14, 14); }
        void moved() override { if (onMoved) onMoved(); }
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) { menu(); return; } dragger.startDraggingComponent (this, e); }
        void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) dragger.dragComponent (this, e, &limits); }
        void mouseUp (const juce::MouseEvent& e) override { if (onMoved) onMoved(); if (e.mouseWasClicked() && ! e.mods.isPopupMenu()) { holdMax = -100.0f; } }
        void mouseDoubleClick (const juce::MouseEvent&) override { setWave (! settings.meterWave); }
        void setWave (bool on) { settings.meterWave = on; settings.save(); repaint(); }
        void tick() { timerCallback(); }                             // fuer Tests
    private:
        void menu()
        {
            juce::PopupMenu m; m.addItem (1, "Spektrum", true, ! settings.meterWave); m.addItem (2, "Wellenform", true, settings.meterWave); m.addSeparator(); m.addItem (3, de ("Ausblenden"));
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe = SafePointer<View> (this)] (int id) { if (safe == nullptr) return; if (id == 1 || id == 2) safe->setWave (id == 2); else if (id == 3 && safe->onHide) safe->onHide(); });
        }
        void timerCallback() override
        {
            const auto now = juce::Time::getMillisecondCounter(); const auto pos = engine.position(); const bool fresh = pos != lastPos;
            const auto [pl, pr] = engine.takePeaks();
            for (int c = 0; c < 2; ++c)
            {
                const float d = juce::Decibels::gainToDecibels (c ? pr : pl, -100.0f);
                level[c] = juce::jmax (d, level[c] - 1.6f); if (level[c] < -99) level[c] = -100;
                if (d >= hold[c]) { hold[c] = d; holdAt[c] = now; } else if (now - holdAt[c] > 1200) hold[c] = juce::jmax (-100.0f, hold[c] - 1.0f);
                holdMax = juce::jmax (holdMax, d); if (d > -80.0f) lastSound = now;
            }
            if (fresh) { engine.spectrum (target); engine.latest (sl.data(), sr.data(), scope); corr += (Engine::correlation (sl.data(), sr.data(), scope) - corr) * 0.25f; }
            else { target.fill (-100.0f); sl.fill (0); sr.fill (0); corr *= 0.9f; }
            for (size_t b = 0; b < bands.size(); ++b) bands[b] = target[b] > bands[b] ? bands[b] + (target[b] - bands[b]) * 0.75f : juce::jmax (target[b], bands[b] - 2.2f);
            // Wellenform: ein Strich je 12 ms, Farbe nach Hoehenanteil
            const int len = juce::jmax (64, (int) (engine.sampleRate() * 0.0125)); if (juce::uint32 behind = pos - wavePosition; behind > (juce::uint32) Engine::ringSize / 2) wavePosition = pos - (juce::uint32) len;
            while (fresh && pos - wavePosition >= (juce::uint32) len)
            {
                const int back = (int) (pos - wavePosition); auto& a = columnL; auto& b = columnR; engine.latest (a.data(), b.data(), back);
                Column c; double all = 1e-9, diff = 0; float last = 0; for (int i = 0; i < len; ++i) { const float v = 0.5f * (a[(size_t) i] + b[(size_t) i]); c.top = juce::jmax (c.top, v); c.bottom = juce::jmin (c.bottom, v); all += v * v; diff += (v - last) * (v - last); last = v; }
                c.high = juce::jlimit (0.0f, 1.0f, (float) std::sqrt (diff / all) * 1.2f - 0.1f); wave[(size_t) wavePos] = c; wavePos = (wavePos + 1) % (int) wave.size(); wavePosition += (juce::uint32) len;
            }
            lastPos = pos; repaint();
        }
        struct Close : juce::Button
        {
            Close() : juce::Button ("x") { setWantsKeyboardFocus (false); setMouseClickGrabsKeyboardFocus (false); }
            void paintButton (juce::Graphics& g, bool over, bool) override { auto r = getLocalBounds().toFloat().reduced (1); if (over) { g.setColour (juce::Colour (0xff3a3a40)); g.fillEllipse (r); }
                g.setColour (juce::Colours::white.withAlpha (over ? 0.95f : 0.4f)); r = r.reduced (4.2f); g.drawLine (r.getX(), r.getY(), r.getRight(), r.getBottom(), 1.3f); g.drawLine (r.getRight(), r.getY(), r.getX(), r.getBottom(), 1.3f); }
        };
        static constexpr int scope = 1024;
        struct Column { float top = 0, bottom = 0, high = 0; };
        AppSettings& settings; Engine engine; Close closeBtn; juce::ComponentDragger dragger; juce::ComponentBoundsConstrainer limits; std::unique_ptr<juce::ResizableCornerComponent> corner;
        float level[2] { -100, -100 }, hold[2] { -100, -100 }, holdMax = -100, corr = 0; juce::uint32 holdAt[2] { 0, 0 }, lastSound = 0, lastPos = 0, wavePosition = 0;
        std::array<float, Engine::bandCount> bands {}, target {}; std::array<float, scope> sl {}, sr {}; std::array<Column, 900> wave {}; int wavePos = 0; std::vector<float> columnL = std::vector<float> (Engine::ringSize / 2 + 1), columnR = columnL;
        std::unique_ptr<FLAudio::Listener> source;                  // zuletzt: endet vor allem, was er fuellt
    };

    // Fenster zeigen/verstecken und Platz merken
    class Controller
    {
    public:
        explicit Controller (AppSettings& s) : settings (s) {}
        ~Controller() { view.reset(); }
        std::function<void()> onChanged;
        bool visible() const { return view != nullptr; }
        void setVisible (bool on)
        {
            settings.meterOn = on; settings.save();
            if (on && view == nullptr)
            {
                view = std::make_unique<View> (settings);
                view->onHide = [this] { juce::MessageManager::callAsync ([alive = std::weak_ptr<int> (token), this] { if (! alive.expired()) setVisible (false); }); };
                view->setBounds (startBounds());
                view->addToDesktop (juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowHasDropShadow);
                view->setAlwaysOnTop (true); view->setVisible (true); Platform::setPinned (*view, true);
                view->onMoved = [this] { if (view != nullptr) { settings.meterBounds = view->getBounds().toString(); } };
            }
            else if (! on && view != nullptr) { settings.meterBounds = view->getBounds().toString(); settings.save(); view.reset(); }
            if (onChanged) onChanged();
        }
        View* getView() { return view.get(); }
    private:
        juce::Rectangle<int> startBounds() const
        {
            const auto& displays = juce::Desktop::getInstance().getDisplays();
            auto b = juce::Rectangle<int>::fromString (settings.meterBounds);
            if (b.getWidth() >= 260 && b.getHeight() >= 84) for (auto& d : displays.displays) if (d.userArea.getIntersection (b).getWidth() > 100 && d.userArea.contains (b.getCentre())) return b.constrainedWithin (d.userArea);
            juce::Rectangle<int> area (0, 0, 1280, 800); if (auto* d = displays.getPrimaryDisplay()) area = d->userArea;
            return juce::Rectangle<int> (640, 130).withPosition (area.getCentreX() - 320, area.getBottom() - 170);
        }
        AppSettings& settings; std::unique_ptr<View> view; std::shared_ptr<int> token = std::make_shared<int> (0);
    };
}
