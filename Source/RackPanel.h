#pragma once
#include "RackBackground.h"
#include "Theme.h"
#include "Text.h"
#include "Ui.h"
#include "FLTheme.h"

// Vorschau in FL-Design: ein nachgezeichnetes Channel Rack, das Bild wird mit genau derselben Rechnung eingesetzt wie in FL
class RackPreview : public juce::Component
{
public:
    explicit RackPreview (AppSettings& s) : settings (s) { setInterceptsMouseClicks (false, false); }

    static juce::Image sampleRack (int w, int h, const FLTheme& t, float k)
    {
        juce::Image im (juce::Image::ARGB, juce::jmax (1, w), juce::jmax (1, h), true);
        juce::Graphics g (im);
        const juce::Colour bg (0xff101013);
        g.fillAll (bg);
        g.addTransform (juce::AffineTransform::scale (k));
        const float W = w / k;
        g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (12.0f));
        g.drawText ("Channel rack", 200, 6, 120, 18, juce::Justification::centredLeft);
        g.drawText ("All", 66, 6, 60, 18, juce::Justification::centredLeft);
        static const char* names[] = { "Kick", "Bassline", "Hat", "Snare", "Synth", "Vocal", "Crash", "Tom", "Ride", "Perc" };
        const int rows = juce::jlimit (1, 10, (int) ((h / k - 40) / 30));
        for (int r = 0; r < rows; ++r)
        {
            const float y = 34.0f + r * 30.0f;
            g.setColour (juce::Colours::white.withAlpha (0.5f)); g.drawEllipse (14, y + 5, 9, 9, 1.0f);
            g.setColour (juce::Colour (0xff34343a)); g.fillEllipse (30, y + 3, 13, 13); g.fillEllipse (47, y + 3, 13, 13);
            g.setColour (r % 3 == 1 ? t.selected.withMultipliedBrightness (0.7f) : juce::Colour (0xff3a3a40)); g.fillRoundedRectangle (66, y - 1, 124, 21, 2);
            g.setColour (juce::Colours::white); g.drawText (names[r], 66, (int) y - 1, 124, 21, juce::Justification::centred);
            for (int i = 0; 204 + i * 16 + 11 < W - 14; ++i)
            {
                const bool on = (i + r * 3) % 4 == 0;
                auto c = (i / 4) % 2 ? juce::Colour (0xffb03038) : juce::Colour (0xff8a8a90);
                g.setColour (on ? c.brighter (0.7f) : c.darker (0.5f)); g.fillRoundedRectangle (204.0f + i * 16, y, 11, 18, 2);
            }
        }
        return im;
    }

    void refresh()
    {
        const auto& s = settings.rackBackground;
        if (file != s.image) { file = s.image; picture = s.image.existsAsFile() ? juce::ImageFileFormat::loadFrom (s.image) : juce::Image(); }
        const int w = getWidth() * 2, h = getHeight() * 2;
        if (w < 200 || h < 100) return;
        rack = sampleRack (w, h, settings.theme, 2.0f);
        layer = {};
        if (picture.isValid())
        {
            juce::Image::BitmapData d (rack, juce::Image::BitmapData::readOnly);
            RackBg::Rack r; r.found = true; r.area = { 0, 0, w, h };
            const auto* p = d.getPixelPointer (2, 2); r.b = p[0]; r.g = p[1]; r.r = p[2];
            std::vector<juce::uint8> mask;
            RackBg::makeMask ({ d.data, w, h, d.lineStride }, r, mask);
            layer = RackBg::compose (RackBg::renderArt (picture, w, h, s), mask, 1.0f - s.transparency);
        }
        repaint();
    }
    void resized() override { refresh(); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        juce::Path clip; clip.addRoundedRectangle (r, 10.0f); g.reduceClipRegion (clip);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        if (rack.isValid()) g.drawImage (rack, r);
        if (layer.isValid()) g.drawImage (layer, r);
    }
    bool hasPicture() const { return picture.isValid(); }
private:
    AppSettings& settings;
    juce::File file;
    juce::Image picture, rack, layer;
};

// Bedienung: Bild auswaehlen/entfernen, an/aus, Transparenz, Groesse, Position. Haengt sich als Abschnitt in FL-Design ein.
class RackPanel : private juce::Timer
{
public:
    RackPanel (AppSettings& s, juce::Component& ownerPage) : settings (s), owner (ownerPage), preview (s) {}
    ~RackPanel() override { stopTimer(); }

    std::function<void()> onLayoutChanged;

    void addTo (Ui::Form& form)
    {
        auto& c = form.section ("Channel Rack Background", de ("Eigenes Bild hinter den Elementen des Channel Racks"));
        card = &c;
        c.addCustom (&preview, 210);
        pair (imageButtons, pick, remove); pair (onButtons, on, off);
        pick.setButtonText (de ("Bild auswählen")); remove.setButtonText (de ("Bild entfernen"));
        on.setButtonText (de ("Aktivieren")); off.setButtonText (de ("Deaktivieren"));
        imageRow = c.add (de ("Bild"), {}, &imageButtons, 330);
        stateRow = c.add (de ("Hintergrund"), de ("Aus"), &onButtons, 330);
        allow.setButtonText (de ("Freigabe öffnen"));
        allowRow = c.add (de ("Freigabe nötig"), de ("Das FL Tool muss das FL-Fenster sehen, um Tasten und Namen auszusparen. Unter „Bildschirmaufnahme“ das FL Tool einschalten, dann das FL Tool neu starten. Die Aufnahme bleibt auf deinem Mac und wird nicht gespeichert."), &allow, 150);
        slider (transparency, 0, 100); slider (size, 25, 300); slider (posX, 0, 100); slider (posY, 0, 100);
        c.add (de ("Transparenz"), de ("0 % = Bild voll sichtbar, 100 % = unsichtbar"), &transparency, 260);
        c.add (de ("Bildgröße"), de ("100 % füllt das Rack ohne Verzerrung"), &size, 260);
        c.add (de ("Horizontale Position"), {}, &posX, 260);
        c.add (de ("Vertikale Position"), {}, &posY, 260);
        c.add (de ("Gut zu wissen"), de ("Das FL Tool legt das Bild über FL und muss dafür laufen. Beim Scrollen und Verschieben zieht das Bild kurz nach."), nullptr, 0);

        pick.onClick = [this] { choose(); };
        remove.onClick = [this] { RackBg::removeImage (settings.rackBackground); changed(); };
        on.onClick = [this]
        {
            if (! settings.rackBackground.image.existsAsFile()) { choose (true); return; }
            activate();
        };
        off.onClick = [this] { settings.rackBackground.on = false; changed(); };
        allow.onClick = [] { Platform::openScreenCaptureSettings(); };
        transparency.onValueChange = [this] { settings.rackBackground.transparency = (float) transparency.getValue() / 100.0f; changed(); };
        size.onValueChange = [this] { settings.rackBackground.size = (float) size.getValue() / 100.0f; changed(); };
        posX.onValueChange = [this] { settings.rackBackground.posX = (float) posX.getValue() / 100.0f; changed(); };
        posY.onValueChange = [this] { settings.rackBackground.posY = (float) posY.getValue() / 100.0f; changed(); };
        c.setVisible (Platform::windowCaptureSupported() || showForTests());
        refresh();
        startTimer (500);
    }

    static bool& showForTests() { static bool b = false; return b; }

    void refresh()
    {
        const auto& s = settings.rackBackground;
        const bool has = s.image.existsAsFile();
        transparency.setValue (s.transparency * 100.0f, juce::dontSendNotification);
        size.setValue (s.size * 100.0f, juce::dontSendNotification);
        posX.setValue (s.posX * 100.0f, juce::dontSendNotification);
        posY.setValue (s.posY * 100.0f, juce::dontSendNotification);
        imageRow->setDescription (has ? s.imageName : de ("Kein Bild"));
        remove.setEnabled (has); on.setEnabled (! s.on); off.setEnabled (s.on);
        preview.refresh();
        updateState();
    }
    bool useImage (const juce::File& f, bool activateAfter = false)
    {
        if (! RackBg::importImage (f, settings.rackBackground)) { imageRow->setDescription (de ("Dieses Bild kann nicht gelesen werden.")); return false; }
        if (activateAfter) activate(); else changed();
        return true;
    }

    juce::TextButton pick, remove, on, off, allow;
    juce::Slider transparency, size, posX, posY;
    RackPreview& getPreview() { return preview; }
    juce::String stateText (RackBg::State st) const
    {
        switch (st)
        {
            case RackBg::State::off:             return de ("Aus");
            case RackBg::State::noImage:         return de ("Kein Bild");
            case RackBg::State::needsPermission: return de ("An – wartet auf die Freigabe");
            case RackBg::State::waitingForFL:    return de ("An – wartet auf FL Studio");
            case RackBg::State::rackNotVisible:  return de ("An – Channel Rack gerade nicht sichtbar");
            case RackBg::State::active:          return de ("An – im Channel Rack sichtbar");
            case RackBg::State::unsupported:     break;
        }
        return de ("Braucht macOS 12.3 oder neuer");
    }

private:
    struct Pair : juce::Component
    {
        juce::Component *a = nullptr, *b = nullptr;
        void resized() override { auto r = getLocalBounds(); const int w = (r.getWidth() - 8) / 2; a->setBounds (r.removeFromLeft (w)); b->setBounds (r.removeFromRight (w)); }
    };
    static void pair (Pair& p, juce::Component& a, juce::Component& b) { p.a = &a; p.b = &b; p.addAndMakeVisible (a); p.addAndMakeVisible (b); p.setSize (330, 30); }
    static void slider (juce::Slider& s, double lo, double hi)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 20);
        s.setRange (lo, hi, 1.0);
        s.setTextValueSuffix (" %");
    }
    void activate()
    {
        settings.rackBackground.on = true;
        changed();
        if (Platform::windowCaptureSupported() && ! Platform::screenCaptureAllowed()) Platform::requestScreenCapture();   // zeigt die Mac-Abfrage
    }
    void changed()
    {
        settings.save();
        if (settings.onRackBackgroundChanged) settings.onRackBackgroundChanged();
        refresh();
    }
    void choose (bool activateAfter = false)
    {
        chooser = std::make_unique<juce::FileChooser> (de ("Bild auswählen"), juce::File::getSpecialLocation (juce::File::userPicturesDirectory), "*.png;*.jpg;*.jpeg");
        juce::Component::SafePointer<juce::Component> safe (&owner);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, safe, activateAfter] (const juce::FileChooser& fc)
        {
            if (safe != nullptr && fc.getResult().existsAsFile()) useImage (fc.getResult(), activateAfter);
        });
    }
    void timerCallback() override { if (owner.isShowing()) updateState(); }
    void updateState()
    {
        const auto st = settings.rackBackgroundState ? (RackBg::State) settings.rackBackgroundState()
                                                     : settings.rackBackground.on ? RackBg::State::waitingForFL : RackBg::State::off;
        stateRow->setDescription (stateText (st));
        const bool ask = st == RackBg::State::needsPermission;
        if (allowRow->isVisible() != ask) { allowRow->setVisible (ask); if (onLayoutChanged) onLayoutChanged(); }
    }

    AppSettings& settings;
    juce::Component& owner;
    RackPreview preview;
    Pair imageButtons, onButtons;
    Ui::Card* card = nullptr;
    Ui::Row *imageRow = nullptr, *stateRow = nullptr, *allowRow = nullptr;
    std::unique_ptr<juce::FileChooser> chooser;
};
