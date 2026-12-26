#pragma once
#include <JuceHeader.h>
#include "NanoConfig.h"
#include "Theme.h"
#include "Text.h"

// Der nanoKONTROL2 als Foto des echten Geraets (Fallback: Vektorgrafik). Die LEDs zeigen live, was die
// NanoKonfig macht: den Modus der Taste, die du bearbeitest, oder Lauflicht / Laufschrift / Intro.
class NanoDevice : public juce::Component, private juce::Timer
{
public:
    enum class View { chase, button, intro, text, outro, studio };

    explicit NanoDevice (Nano::Settings& s) : settings (s) { startTimerHz (60); }

    // index 0-7 S, 8-15 M, 16-23 R, 24-29 CYCLE, REW, FF, STOP, PLAY, REC
    void showButton (int index)  { view = View::button; focusIndex = index; }
    const float* hardwareLevels() const { return hwLevel; }      // ungedimmt, fuer das echte Geraet
    void select (int index)      { selectedIndex = index; showButton (index); }
    int getSelected() const      { return selectedIndex; }
    std::function<void (int)> onSelect;

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (auto& [index, area] : hitAreas)
            if (area.contains (e.position))
            {
                pressTime[index] = clockSeconds;
                if (view == View::studio)                    // Lichtstudio: LED an-/abwaehlen statt Taste bearbeiten
                {
                    if (index < 30 && onStudioClick) onStudioClick (index);
                    return;
                }
                select (index);
                if (onSelect) onSelect (index);
                return;
            }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        bool overButton = false;
        for (auto& [index, area] : hitAreas) overButton = overButton || area.contains (e.position);
        setMouseCursor (overButton ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }
    void showChase()             { view = View::chase; focusIndex = -1; }
    // Lichtstudio: scene laufen lassen (editFrame < 0) oder ein Bild des eigenen Musters still zeigen
    void showStudio (const Nano::Studio::Scene* scene, int editFrame = -1, bool animate = true)
    {
        view = View::studio; focusIndex = -1; studioScene = scene; studioFrame = editFrame; studioAnimate = animate; studioStart = clockSeconds;
        externalMask = nullptr;
    }
    bool isStudio() const        { return view == View::studio; }
    // Sequencer: die Seite liefert das Bild selbst (eigene Uhr mit Start/Pause/Stop)
    void showExternal (std::function<Nano::Studio::Mask()> source)
    {
        view = View::studio; focusIndex = -1; studioScene = nullptr; externalMask = std::move (source);
    }
    std::function<void (int)> onStudioClick;            // LED angeklickt (nur im Lichtstudio)
    std::function<bool (int)> studioMarked;             // LED ist ausgewaehlt (Rahmen)
    juce::String studioCaption;
    void showIntro()             { view = View::intro; focusIndex = -1; introStart = clockSeconds; }
    void showText()              { view = View::text; focusIndex = -1; }
    void showOutro()             { view = View::outro; focusIndex = -1; outroStart = clockSeconds; }
    std::function<juce::String (int)> functionText;     // "was macht die Taste" (setzt die Seite)
    void textChanged()           { textShift = 0.0; }

    static juce::String showName (const juce::String& mode, bool opening)
    {
        if (mode == "MITTE") return opening ? de ("von der Mitte nach außen an") : de ("von außen zur Mitte aus");
        if (mode == "DIMMEN") return de ("Welle von links nach rechts");
        if (mode == "FUNKELN") return opening ? de ("einzeln zufällig an") : de ("einzeln zufällig aus");
        return mode;
    }

    juce::String caption() const
    {
        if (view == View::studio) return studioCaption;
        if (view == View::intro && settings.introMode != "TEXT") return de ("Beim Start von FL: ") + showName (settings.introMode, true);
        if (view == View::outro && settings.outroMode != "TV") return de ("Beim Schließen von FL: ") + showName (settings.outroMode, false);
        if (view == View::intro) return "Intro: " + Nano::cleanText (settings.introText);
        if (view == View::text) return "Laufschrift: \"" + Nano::cleanText (settings.text) + "\"";
        if (view == View::outro) return Lang::tr (de ("Beim Schließen von FL: wie ein alter Fernseher"));
        auto what = functionText ? functionText (focusIndex) : juce::String();
        if (view == View::button && focusIndex >= 30) return buttonName (focusIndex) + ": " + what;
        if (view == View::button && focusIndex >= 0) return buttonName (focusIndex) + ": " + what + juce::String::fromUTF8 ("   ·   ")
                                                        + Lang::tr ("Licht") + ": " + Lang::tr (modeText (modeOf (focusIndex)));
        auto c = settings.chase.toUpperCase();
        if (c == "GAMING") return "Lauflicht: Gaming (Regen, Sternschnuppen, Wellen, Snake, Auge)";
        if (c == "TEXT" || c == "BWK") return "Lauflicht: Laufschrift \"" + Nano::cleanText (settings.text) + "\"";
        if (c == "LICHT") return de ("Lauflicht: Lichtsäule");
        if (c == "STUDIO") return de ("Lauflicht: Lichtstudio");
        if (c == "SEQ") return de ("Lauflicht: Sequencer");
        if (c == "AUDIO") return de ("Lauflicht: Audio-reaktiv");
        if (Nano::Fx::isMix (c)) return Nano::Fx::label (c) + (fxNow != nullptr ? ": " + de (fxNow->label) : juce::String());
        if (Nano::Fx::isCode (c)) return de ("Lichtshow: ") + Nano::Fx::label (c);
        return "Lauflicht aus";
    }

    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat();
        auto cap = area.removeFromBottom (20.0f);

        // Geraet im Seitenverhaeltnis des Originals (ca. 3,9 : 1)
        auto& img = photo();
        float aspect = img.isValid() ? (float) img.getWidth() / (float) img.getHeight() : 3.9f;
        // Effekte, die ueber den Rand hinausgehen: Geraet etwas kleiner, das Licht draussen ist angedeutet
        const bool outside = view == View::chase && settings.chase.isNotEmpty() && fxNow != nullptr && fxNow->wide && Nano::Fx::isCode (settings.chase);
        bodyScale += ((outside || (view == View::chase && settings.chase.equalsIgnoreCase ("MIXWIDE")) ? 0.76f : 1.0f) - bodyScale) * 0.18f;
        float w = juce::jmin (area.getWidth(), area.getHeight() * aspect) * bodyScale;
        auto body = area.withSizeKeepingCentre (w, w / aspect);
        if (img.isValid()) drawPhoto (g, body, img);
        else drawBody (g, body);
        if (outside && bodyScale < 0.95f) drawOutside (g, area, body);

        g.setColour (Theme::chrome);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (Lang::tr (caption()), cap, juce::Justification::centred, true);
    }

private:
    // Was der Effekt gerade neben, ueber und unter dem Geraet macht (dort sind keine LEDs)
    void drawOutside (juce::Graphics& g, juce::Rectangle<float> area, juce::Rectangle<float> b)
    {
        auto lit = fxNow->make (fxTime, Nano::Fx::width);
        const float col = 221.7f / 2600.0f * b.getWidth(), row = 122.5f / 664.0f * b.getHeight(), size = 74.0f / 2600.0f * b.getWidth();
        const float x5 = b.getX() + 807.0f / 2600.0f * b.getWidth(), y0 = b.getY() + 292.0f / 664.0f * b.getHeight();
        for (int x = -4; x < Nano::Fx::width + 4; ++x)
            for (int y = -1; y <= 3; ++y)
            {
                const bool side = x < 0 || x >= Nano::Fx::width;
                if ((! side && y >= 0 && y <= 2) || ! lit (y, x)) continue;
                const float cx = x < 0 ? b.getX() + col * ((float) x + 0.45f) : x < 5 ? b.getX() + (130.0f + 125.0f * (float) x) / 2600.0f * b.getWidth() : x < 13 ? x5 + col * (float) (x - 5) : b.getRight() + col * ((float) (x - 13) + 0.55f);
                const float cy = y < 0 ? b.getY() - size * 0.6f : y > 2 ? b.getBottom() + size * 0.6f : y0 + row * (float) y;
                auto r = juce::Rectangle<float> (size, size).withCentre ({ cx, cy }); if (! area.contains (r)) continue;
                const float a = side ? 0.75f - 0.14f * (float) (x < 0 ? -1 - x : x - 13) : 0.6f; const auto red = juce::Colour (0xffff2020);
                g.setColour (red.withAlpha (0.14f * a)); g.fillRoundedRectangle (r.expanded (size * 0.25f), size * 0.4f); g.setColour (red.withAlpha (0.6f * a)); g.fillRoundedRectangle (r, size * 0.22f);
            }
    }

    // ------------------------------------------------------------------ Zeichnen
    void drawBody (juce::Graphics& g, juce::Rectangle<float> b)
    {
        float u = b.getHeight() / 83.0f;           // 1 mm im Massstab (Geraet ca. 325 x 83 mm)

        // Schatten + Gehaeuse
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (b.translated (0, 3 * u), 4 * u);
        juce::ColourGradient body (juce::Colour (0xff26262a), b.getX(), b.getY(), juce::Colour (0xff0d0d0f), b.getX(), b.getBottom(), false);
        g.setGradientFill (body);
        g.fillRoundedRectangle (b, 4 * u);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawRoundedRectangle (b.reduced (0.5f), 4 * u, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillRect (b.reduced (4 * u, 0).withHeight (1.0f).translated (0, 1.5f));

        computeLeds();
        if (view != View::button) copyToHardware();
        drawVectorParts (g, b, u);
    }

    // ------------------------------------------------------------------ Foto des echten Geraets
    static const juce::Image& photo()
    {
        static juce::Image img = juce::ImageCache::getFromMemory (BinaryData::nano_photo_png, BinaryData::nano_photo_pngSize);
        return img;
    }

    // Lage jeder LED-Taste im Foto (Anteile von Breite/Hoehe, vermessen am Originalfoto 2600 x 664)
    static juce::Rectangle<float> photoButton (int i)
    {
        constexpr float W = 2600.0f, H = 664.0f;
        if (i < 24)
        {
            const float rowY[] = { 257.0f, 379.0f, 502.0f };
            return { (770.0f + (float) (i % 8) * 221.7f) / W, rowY[i / 8] / H, 74.0f / W, 71.0f / H };
        }
        if (i == 24) return { 83.0f / W, 397.0f / H, 97.0f / W, 40.0f / H };          // CYCLE
        if (i >= 30)                                                                    // ohne LED
        {
            const float bx[] = { 86.0f, 211.0f, 336.0f, 461.0f, 586.0f };              // TRACK< TRACK> SET MARKER< MARKER>
            const float by[] = { 294.0f, 294.0f, 392.0f, 392.0f, 392.0f };
            return { bx[i - 30] / W, by[i - 30] / H, 98.0f / W, 40.0f / H };
        }
        const float tx[] = { 83.0f, 208.0f, 333.0f, 458.0f, 583.0f };                  // REW FF STOP PLAY REC
        return { tx[i - 25] / W, 491.0f / H, 95.0f / W, 87.0f / H };
    }

    void drawPhoto (juce::Graphics& g, juce::Rectangle<float> b, const juce::Image& img)
    {
        computeLeds();
        if (view != View::button) copyToHardware();

        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (b.translated (0, b.getHeight() * 0.02f).expanded (2.0f), b.getHeight() * 0.06f);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (img, b, juce::RectanglePlacement::stretchToFit);

        hitAreas.clear();
        for (int i = 0; i < 35; ++i)
        {
            auto n = photoButton (i);
            auto r = juce::Rectangle<float> (b.getX() + n.getX() * b.getWidth(), b.getY() + n.getY() * b.getHeight(),
                                             n.getWidth() * b.getWidth(), n.getHeight() * b.getHeight());
            hitAreas[i] = r.expanded (r.getHeight() * 0.15f);
            drawPhotoLed (g, r, i < 30 ? ledLevel[i] : 0.0f, i);
        }
    }

    void drawPhotoLed (juce::Graphics& g, juce::Rectangle<float> r, float led, int index)
    {
        float corner = r.getHeight() * 0.2f;

        // Druck-Animation: Taste wird kurz dunkler und minimal kleiner
        float press = (float) juce::jlimit (0.0, 1.0, 1.0 - (clockSeconds - pressTime[index]) / 0.18);
        if (press > 0.0f)
        {
            g.setColour (juce::Colours::black.withAlpha (0.35f * press));
            g.fillRoundedRectangle (r, corner);
            r = r.reduced (r.getWidth() * 0.04f * press);
        }

        if (led > 0.01f)
        {
            auto red = juce::Colour (0xffff2020);
            // weiches Leuchten um die Taste
            for (int k = 3; k >= 1; --k)
            {
                g.setColour (red.withAlpha (0.07f * led * (float) (4 - k)));
                g.fillRoundedRectangle (r.expanded (r.getHeight() * 0.12f * (float) k), corner * (1.0f + 0.5f * (float) k));
            }
            // die Taste selbst leuchtet rot durch (wie die echte Hintergrundbeleuchtung)
            g.setColour (red.withAlpha (0.55f * led));
            g.fillRoundedRectangle (r.reduced (r.getHeight() * 0.06f), corner);
            g.setColour (juce::Colour (0xffff8a8a).withAlpha (0.35f * led));
            g.fillRoundedRectangle (r.reduced (r.getWidth() * 0.22f, r.getHeight() * 0.22f), corner);
        }

        if (view == View::studio)
        {
            if (index < 30 && studioMarked && studioMarked (index))
            {
                g.setColour (juce::Colour (0xffb36bff).withAlpha (0.9f));
                g.drawRoundedRectangle (r.expanded (r.getHeight() * 0.16f), corner * 1.6f, 1.6f);
            }
            return;
        }
        if (index == selectedIndex || index == focusIndex)
        {
            float a = 0.5f + 0.5f * std::sin ((float) clockSeconds * 6.0f);
            g.setColour (juce::Colours::white.withAlpha (0.35f + 0.5f * a));
            g.drawRoundedRectangle (r.expanded (r.getHeight() * 0.18f), corner * 1.6f, 1.6f);
        }
    }

    void drawVectorParts (juce::Graphics& g, juce::Rectangle<float> b, float u)
    {
        // ---- linker Teil: Transport
        auto left = juce::Rectangle<float> (b.getX() + 6 * u, b.getY() + 8 * u, 70 * u, b.getHeight() - 14 * u);
        auto smallBtn = [&] (float x, float y, float bw, float bh, const juce::String& label, int idx)
        {
            auto r = juce::Rectangle<float> (left.getX() + x * u, left.getY() + y * u, bw * u, bh * u);
            drawButton (g, r, label, idx >= 0 && idx < 30 ? ledLevel[idx] : 0.0f, idx >= 0 && idx == focusIndex, u, idx);
        };
        textLabel (g, { left.getX(), left.getY() - 1 * u, 30 * u, 4 * u }, "TRACK", u);
        smallBtn (0, 4, 9, 5, "<", 30);
        smallBtn (11, 4, 9, 5, ">", 31);
        smallBtn (0, 15, 12, 6, "CYCLE", 24);
        textLabel (g, { left.getX() + 24 * u, left.getY() + 11 * u, 40 * u, 4 * u }, "MARKER", u);
        smallBtn (24, 15, 10, 5, "SET", 32);
        smallBtn (36, 15, 9, 5, "<", 33);
        smallBtn (47, 15, 9, 5, ">", 34);
        const char* tlabels[] = { "<<", ">>", "STOP", "PLAY", "REC" };
        for (int i = 0; i < 5; ++i)
            smallBtn (i * 13.0f, 32, 11, 9, tlabels[i], 25 + i);

        // ---- 8 Kanaele
        float x0 = b.getX() + 84 * u, stripW = (b.getRight() - 6 * u - x0) / 8.0f;
        for (int ch = 0; ch < 8; ++ch)
        {
            float sx = x0 + ch * stripW;
            // Drehregler
            auto knob = juce::Rectangle<float> (sx + stripW * 0.5f - 4.5f * u, b.getY() + 4 * u, 9 * u, 9 * u);
            drawKnob (g, knob, 0.25f + 0.07f * ch);
            // S M R
            const char* letters[] = { "S", "M", "R" };
            for (int row = 0; row < 3; ++row)
            {
                auto r = juce::Rectangle<float> (sx + 2 * u, b.getY() + (19 + row * 16) * u, 9 * u, 9 * u);
                int idx = row * 8 + ch;
                drawButton (g, r, letters[row], ledLevel[idx], idx == focusIndex, u, idx);
            }
            // Fader
            auto slot = juce::Rectangle<float> (sx + stripW * 0.62f - 1 * u, b.getY() + 18 * u, 2 * u, 56 * u);
            g.setColour (juce::Colour (0xff050506));
            g.fillRoundedRectangle (slot, 1 * u);
            float pos = 0.35f + 0.4f * std::abs (std::sin (ch * 0.9f + 0.3f));
            auto cap = juce::Rectangle<float> (slot.getCentreX() - 3.5f * u, slot.getBottom() - pos * slot.getHeight() - 5 * u, 7 * u, 10 * u);
            juce::ColourGradient cg (juce::Colour (0xffd8dce3), cap.getX(), cap.getY(), juce::Colour (0xff6a6e76), cap.getX(), cap.getBottom(), false);
            g.setGradientFill (cg);
            g.fillRoundedRectangle (cap, 1.2f * u);
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.fillRect (cap.withSizeKeepingCentre (cap.getWidth() * 0.8f, 0.6f * u));
        }
    }

    void textLabel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t, float u)
    {
        g.setColour (juce::Colour (0xffb8bcc4).withAlpha (0.75f));
        g.setFont (juce::FontOptions (juce::jmax (7.0f, 2.8f * u), juce::Font::bold));
        g.drawText (t, r, juce::Justification::centredLeft, false);
    }

    void drawKnob (juce::Graphics& g, juce::Rectangle<float> r, float value)
    {
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillEllipse (r.translated (0, r.getHeight() * 0.08f));
        juce::ColourGradient cg (juce::Colour (0xff3a3c42), r.getCentreX(), r.getY(), juce::Colour (0xff101012), r.getCentreX(), r.getBottom(), false);
        g.setGradientFill (cg);
        g.fillEllipse (r);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawEllipse (r.reduced (0.5f), 1.0f);
        float ang = juce::MathConstants<float>::pi * (-0.75f + 1.5f * value);
        auto c = r.getCentre();
        g.setColour (juce::Colour (0xffe8e8ea));
        g.drawLine (c.x + std::sin (ang) * r.getWidth() * 0.15f, c.y - std::cos (ang) * r.getWidth() * 0.15f,
                    c.x + std::sin (ang) * r.getWidth() * 0.42f, c.y - std::cos (ang) * r.getWidth() * 0.42f, juce::jmax (1.0f, r.getWidth() * 0.08f));
    }

    void drawButton (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& label, float led, bool focused, float u, int index = -1)
    {
        if (index >= 0) hitAreas[index] = r.expanded (2.0f * u);
        focused = focused || index == selectedIndex;
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.fillRoundedRectangle (r.translated (0, 0.6f * u), 1.2f * u);
        juce::ColourGradient cg (juce::Colour (0xff2e2f34), r.getX(), r.getY(), juce::Colour (0xff17181b), r.getX(), r.getBottom(), false);
        g.setGradientFill (cg);
        g.fillRoundedRectangle (r, 1.2f * u);

        if (led > 0.01f)
        {
            auto red = juce::Colour (0xffff2a2a);
            g.setColour (red.withAlpha (0.25f * led));
            g.fillRoundedRectangle (r.expanded (2.2f * u), 2.4f * u);          // Leuchten nach aussen
            g.setColour (red.withAlpha (0.85f * led));
            g.fillRoundedRectangle (r.reduced (0.4f * u), 1.0f * u);
            g.setColour (juce::Colour (0xffffb0b0).withAlpha (0.6f * led));
            g.fillRoundedRectangle (r.reduced (r.getWidth() * 0.3f, r.getHeight() * 0.3f), 1.0f * u);
        }
        else
        {
            g.setColour (juce::Colour (0xff3a0c0e));
            g.drawRoundedRectangle (r.reduced (0.6f * u), 1.0f * u, 0.8f * u);
        }

        g.setColour (led > 0.5f ? juce::Colours::white : juce::Colour (0xffd8a0a0).withAlpha (0.8f));
        g.setFont (juce::FontOptions (juce::jmax (6.5f, juce::jmin (r.getHeight() * 0.55f, 3.6f * u)), juce::Font::bold));
        g.drawText (label, r, juce::Justification::centred, false);

        if (focused)
        {
            float a = 0.5f + 0.5f * std::sin ((float) clockSeconds * 8.0f);
            g.setColour (juce::Colours::white.withAlpha (0.35f + 0.55f * a));
            g.drawRoundedRectangle (r.expanded (2.8f * u), 2.6f * u, 1.6f);
        }
    }

    // ------------------------------------------------------------------ Simulation
public:
    static juce::String buttonName (int i)
    {
        const char* t[] = { "CYCLE", "REW", "FF", "STOP", "PLAY", "RECORD", "TRACK <", "TRACK >", "SET", "MARKER <", "MARKER >" };
        if (i >= 24) return t[juce::jlimit (0, 10, i - 24)];
        const char* rows[] = { "S", "M", "R" };
        return juce::String (rows[i / 8]) + juce::String (i % 8 + 1);
    }

    juce::String modeOf (int i) const
    {
        if (i < 8) return settings.solo[i];
        if (i < 16) return settings.mute[i - 8];
        if (i < 24) return settings.rec[i - 16];
        auto& s = const_cast<Nano::Settings&> (settings);
        return *s.transport (i - 24);
    }

    static juce::String modeText (const juce::String& m)
    {
        auto code = m.upToFirstOccurrenceOf (":", false, false).toUpperCase();
        auto div = m.containsChar (':') ? m.fromFirstOccurrenceOf (":", false, false) : juce::String ("1/4");
        if (code == "S") return de ("Sample – blinkt auf den Steps des verknüpften Samples (hier: Beispiel-Pattern)");
        if (code == "A") return de ("Toggle – an, bis du nochmal drückst");
        if (code == "B") return "Beat Blink " + div;
        if (code == "C") return "Dauerlicht";
        if (code == "D") return "Beat-Pulse " + div + " (kurzer Blitz)";
        if (code == "E") return "Aus";
        if (code == "F") return "Fade (langsam heller und dunkler)";
        if (code == "W") return "Welle";
        if (code == "L") return "Schleife (Fade und Welle abwechselnd)";
        if (code == "T") return de ("Transport – leuchtet, während FL spielt / aufnimmt");
        return m;
    }

    static std::pair<double, double> division (const juce::String& m)
    {
        auto d = m.fromFirstOccurrenceOf (":", false, false).trim();
        if (d == "1/1") return { 4.0, 2.0 };
        if (d == "1/2") return { 2.0, 1.0 };
        if (d == "1/8") return { 0.5, 0.25 };
        if (d == "1/16") return { 0.25, 0.125 };
        if (d == "2x1/4") return { 2.0, 0.5 };
        if (d.isNotEmpty() && d.getDoubleValue() > 0.0) return { d.getDoubleValue(), d.getDoubleValue() / 2.0 };
        return { 1.0, 0.5 };
    }

    float levelFor (int i, double beats) const
    {
        auto m = modeOf (i);
        auto code = m.upToFirstOccurrenceOf (":", false, false).toUpperCase();
        auto [period, lit] = division (m);
        double fade = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * beats / juce::jmax (1, settings.fadeBeats));
        if (code == "A" || code == "C") return 1.0f;
        if (code == "E") return 0.0f;
        if (code == "B") return std::fmod (beats + 1e-6, period) < lit ? 1.0f : 0.0f;
        if (code == "D") return std::fmod (beats + 1e-6, period) < juce::jmin (0.2, period / 2) ? 1.0f : 0.0f;
        if (code == "F") return (float) fade;
        if (code == "W") return std::fmod (beats, 1.0) < fade ? 1.0f : 0.0f;
        if (code == "L") return ((int) (beats / juce::jmax (1, settings.fadeBeats)) % 2) ? (std::fmod (beats, 1.0) < fade ? 1.0f : 0.0f) : (float) fade;
        if (code == "T") return 1.0f;
        // S: Beispiel-Pattern je Kanal (Kick, Bass, Clap, Hat ...)
        static const int patterns[8][4] = { { 0, 4, 8, 12 }, { 2, 6, 10, 14 }, { 4, 12, -1, -1 }, { 1, 3, 5, 7 },
                                            { 0, 3, 6, 10 }, { 2, 10, -1, -1 }, { 0, 6, 11, -1 }, { 7, 15, -1, -1 } };
        double step = std::fmod (beats * 4.0, 16.0);
        for (int p : patterns[i % 8])
            if (p >= 0 && step >= p && step < p + 0.9) return 1.0f;
        return 0.0f;
    }

    // 13 x 3 Feld wie im Skript: Spalte 0-4 Transport (nur unten + CYCLE), 5-12 = S/M/R
    int fieldIndex (int row, int col) const
    {
        if (col >= 5) return row * 8 + (col - 5);
        if (row == 1 && col == 0) return 24;                 // CYCLE
        if (row == 2) return 25 + col;                       // REW FF STOP PLAY REC
        return -1;
    }

    void setField (int row, int col, float v)
    {
        int i = fieldIndex (row, col);
        if (i >= 0) ledLevel[i] = juce::jmax (ledLevel[i], v);
    }

    void drawText (const juce::StringArray& rows, double shift)
    {
        int whole = (int) std::floor (shift);
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 8; ++col)
            {
                int at = col - 8 + whole;
                if (at >= 0 && at < rows[row].length() && rows[row][at] == '#') setField (row, 5 + col, 1.0f);
            }
    }

    void computeLeds()
    {
        std::fill (std::begin (ledLevel), std::end (ledLevel), 0.0f);
        double beats = clockSeconds * 150.0 / 60.0;          // Vorschau bei 150 BPM

        if (view == View::button)
        {
            for (int i = 0; i < 30; ++i)
            {
                hwLevel[i] = levelFor (i, beats);
                ledLevel[i] = hwLevel[i] * (i == focusIndex ? 1.0f : 0.55f);
            }
            return;
        }

        if (view == View::studio)
        {
            if (externalMask) { auto e = externalMask(); for (int i = 0; i < 30; ++i) ledLevel[i] = Nano::Studio::has (e, i) ? 1.0f : 0.0f; return; }
            if (studioScene == nullptr) return;
            Nano::Studio::Mask m = 0;
            if (studioFrame >= 0) m = studioFrame < (int) studioScene->frames.size() ? studioScene->frames[(size_t) studioFrame] : 0;
            else if (studioAnimate) m = Nano::Studio::mask (*studioScene, (clockSeconds - studioStart) * 150.0 / 60.0);
            for (int i = 0; i < 30; ++i) ledLevel[i] = Nano::Studio::has (m, i) ? 1.0f : 0.0f;
            return;
        }

        if ((view == View::outro && settings.outroMode != "TV") || (view == View::intro && settings.introMode != "TEXT"))
        {
            bool opening = view == View::intro;
            double dur = opening ? settings.introSeconds : settings.outroSeconds;
            double t = std::fmod (clockSeconds - (opening ? introStart : outroStart), dur + 1.2);
            float x = (float) juce::jlimit (0.0, 1.0, t / dur);
            for (int row = 0; row < 3; ++row)
                for (int col = 0; col < 13; ++col)
                    setField (row, col, Nano::showLevel (opening ? settings.introMode : settings.outroMode, opening, row, col, x));
            return;
        }

        if (view == View::outro)
        {
            // Alter Roehrenfernseher: Aufblitzen, Linie in der Mitte, Punkt, langsam aus (wie im FL-Skript)
            double t = std::fmod (clockSeconds - outroStart, 3.2);
            const float centre = 5.0f + 3.5f;
            if (t < 0.12)
                for (int row = 0; row < 3; ++row) for (int col = 0; col < 13; ++col) setField (row, col, 1.0f);
            else if (t < 0.32)
                for (int col = 5; col < 13; ++col) setField (1, col, 1.0f);
            else if (t < 0.80)
            {
                float half = 3.5f - (float) (int) ((t - 0.32) / 0.12);
                for (int col = 5; col < 13; ++col) if (std::abs ((float) col - centre) <= half) setField (1, col, 1.0f);
            }
            else if (t < 2.3)
            {
                float v = std::pow (1.0f - (float) ((t - 0.8) / 1.5), 1.6f);
                setField (1, 8, v);
                setField (1, 9, v);
            }
            return;
        }

        if (view == View::intro)
        {
            auto rows = Nano::textRows (settings.introText);
            double scroll = (rows[0].length() + 8) * 0.12, t = clockSeconds - introStart;
            double total = 1.4 + scroll + 0.8 + 1.0;
            t = std::fmod (t, total);
            if (t < 1.4)
            {
                for (int row = 0; row < 3; ++row)
                    for (int col = 0; col < 13; ++col)
                        if (t < 1.2 && t / 0.9 * 14 - col > 0.5) setField (row, col, 1.0f);
            }
            else if (t < 1.4 + scroll) drawText (rows, (t - 1.4) / 0.12);
            else if (t < 1.4 + scroll + 0.8)
            {
                float v = 1.0f - (float) std::fmod (t - 1.4 - scroll, 0.4) / 0.36f;
                for (int i = 0; i < 30; ++i) ledLevel[i] = juce::jlimit (0.0f, 1.0f, v) > 0.5f ? 1.0f : 0.0f;
            }
            return;
        }

        auto c = view == View::text ? juce::String ("TEXT") : settings.chase.toUpperCase();
        double perCol = juce::jmax (0.1, settings.chaseBeats);
        if (c == "TEXT" || c == "BWK")
        {
            auto rows = Nano::textRows (settings.text);
            double len = rows[0].length() + 11;
            drawText (rows, std::fmod (beats / perCol, len));
        }
        else if (c == "SEQ")
        {
            auto m = Nano::Seq::mask (settings.seq, beats);
            for (int i = 0; i < 30; ++i) ledLevel[i] = Nano::Studio::has (m, i) ? 1.0f : 0.0f;
        }
        else if (c == "AUDIO")
        {
            auto m = audioMask ? audioMask() : (Nano::Studio::Mask) 0;
            for (int i = 0; i < 30; ++i) ledLevel[i] = Nano::Studio::has (m, i) ? 1.0f : 0.0f;
        }
        else if (c == "STUDIO")
        {
            auto m = Nano::Studio::mask (settings.studio, beats);
            for (int i = 0; i < 30; ++i) ledLevel[i] = Nano::Studio::has (m, i) ? 1.0f : 0.0f;
        }
        else if (Nano::Fx::isCode (c))
        {
            fxNow = Nano::Fx::playing (c, beats, juce::jmax (1, settings.gamingBeats), settings.fxSpeed, fxTime);
            const auto m = fxNow != nullptr ? Nano::Fx::mask (*fxNow, fxTime) : (Nano::Studio::Mask) 0;
            for (int i = 0; i < 30; ++i) ledLevel[i] = Nano::Studio::has (m, i) ? 1.0f : 0.0f;
        }
        else if (c == "LICHT")
        {
            double p = std::fmod (beats / perCol, 24.0);
            double x = p < 12 ? p : 24 - p;
            for (int row = 0; row < 3; ++row)
                for (int col = 0; col < 13; ++col)
                    if (std::abs (col - x) < 0.8) setField (row, col, 1.0f);
        }
        else if (c == "GAMING")
        {
            // Regen: Tropfen fallen von S ueber M nach R
            for (int d = 0; d < 7; ++d)
            {
                double speed = 2.4 + (d * 37 % 10) / 8.0;
                double t = std::fmod (beats * speed / 4.0 + d * 0.37, 1.6) * 3.2 - 1.0;
                int col = (d * 5 + (int) (beats / 6.0 + d)) % 13;
                for (int row = 0; row < 3; ++row)
                    if (t - row >= 0 && t - row < 0.7) setField (row, col, 1.0f);
            }
        }
    }

    void timerCallback() override
    {
        clockSeconds += 1.0 / 60.0;
        repaint();
    }

    void copyToHardware() { std::copy (std::begin (ledLevel), std::end (ledLevel), std::begin (hwLevel)); }

    Nano::Settings& settings;
    View view = View::chase;
    int focusIndex = -1, selectedIndex = 0;
    std::map<int, juce::Rectangle<float>> hitAreas;
    double pressTime[35] { -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10, -10 };
    const Nano::Studio::Scene* studioScene = nullptr;
    std::function<Nano::Studio::Mask()> externalMask;
public:
    std::function<Nano::Studio::Mask()> audioMask;      // CHASE = "AUDIO": liefert die Seite aus dem Audio-Eingang
private:
    int studioFrame = -1;
    const Nano::Fx::Info* fxNow = nullptr;              // laeuft gerade (grosse Lichtshow)
    double fxTime = 0.0;
    float bodyScale = 1.0f;
    bool studioAnimate = true;
    double studioStart = 0.0;
    double clockSeconds = 0.0, introStart = 0.0, outroStart = 0.0, textShift = 0.0;
    float ledLevel[30] {}, hwLevel[30] {};
};
