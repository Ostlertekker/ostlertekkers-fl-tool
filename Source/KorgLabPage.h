#pragma once
#include <JuceHeader.h>
#include "Theme.h"
#include "Text.h"
#include "Ui.h"
#include "NanoWidgets.h"
#include "ElectribePage.h"
#include "KorgCore.h"
#include <optional>

// KORG CUSTOM LAB - Seite im FL Tool: echtes Geraet oben (Foto), darunter nur, was bei diesem Geraet wirklich geht.
// Reiter je Geraet aus den Funktionen im Profil (offers): Firmware laden, Update-Anleitung, Sichern, Datei pruefen, Hilfe.
namespace KorgUi
{
    // Liste von Eintraegen mit Status-Plakette und Quelle (klickbar)
    class FactList : public juce::Component
    {
    public:
        struct Item { juce::String heading, text, source, sourceTitle; Korg::Status status = Korg::Status::unknown; bool showStatus = true; };
        void setItems (std::vector<Item> it) { items = std::move (it); layoutCache = -1; repaint(); }
        int count() const { return (int) items.size(); }
        int idealHeight (int w) const
        {
            int h = 0;
            for (auto& it : items) h += itemHeight (it, w);
            return juce::jmax (24, h);
        }
        void paint (juce::Graphics& g) override
        {
            int y = 0;
            links.clear();
            if (items.empty())
            {
                g.setColour (Theme::dim); g.setFont (juce::FontOptions (12.5f));
                g.drawText (de ("Keine Einträge."), 0, 0, getWidth(), 24, juce::Justification::centredLeft);
            }
            for (auto& it : items)
            {
                int h = itemHeight (it, getWidth());
                auto r = juce::Rectangle<int> (0, y, getWidth(), h).reduced (0, 5);
                if (it.showStatus)
                {
                    auto lbl = Korg::statusLabel (it.status);
                    juce::GlyphArrangement ga; ga.addLineOfText (juce::FontOptions (10.5f, juce::Font::bold), lbl, 0, 0);
                    float pw = ga.getBoundingBox (0, -1, true).getWidth() + 16;
                    auto pill = juce::Rectangle<float> ((float) r.getRight() - pw, (float) r.getY(), pw, 18.0f);
                    g.setColour (Korg::statusColour (it.status).withAlpha (0.18f)); g.fillRoundedRectangle (pill, 9.0f);
                    g.setColour (Korg::statusColour (it.status)); g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
                    g.drawText (lbl, pill, juce::Justification::centred);
                }
                auto tr = r.withTrimmedRight (it.showStatus ? 130 : 0);
                if (it.heading.isNotEmpty())
                {
                    g.setColour (Theme::chrome); g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
                    g.drawText (it.heading, tr.removeFromTop (18), juce::Justification::centredLeft, true);
                }
                g.setColour (it.heading.isNotEmpty() ? Theme::dim : Theme::chrome); g.setFont (juce::FontOptions (12.5f));
                int th = textHeight (it.text, tr.getWidth());
                g.drawFittedText (it.text, tr.removeFromTop (th), juce::Justification::topLeft, 20, 1.0f);
                if (it.source.isNotEmpty())
                {
                    auto lr = tr.removeFromTop (17);
                    g.setColour (juce::Colour (0xff0a84ff)); g.setFont (juce::FontOptions (11.5f));
                    auto t = de ("Quelle: ") + (it.sourceTitle.isNotEmpty() ? it.sourceTitle : it.source);
                    g.drawText (t, lr, juce::Justification::centredLeft, true);
                    links.push_back ({ lr.withWidth (juce::jmin (lr.getWidth(), (int) (t.length() * 6.6f) + 10)), it.source });
                }
                y += h;
            }
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            for (auto& [r, url] : links)
                if (r.contains (e.getPosition()) && url.startsWith ("https://")) { juce::URL (url).launchInDefaultBrowser(); return; }
        }
        void mouseMove (const juce::MouseEvent& e) override
        {
            bool over = false; for (auto& l : links) over |= l.first.contains (e.getPosition());
            setMouseCursor (over ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        }
        const std::vector<Item>& getItems() const { return items; }
    private:
        static int textHeight (const juce::String& t, int w)
        {
            if (t.isEmpty()) return 0;
            juce::AttributedString as; as.append (t, juce::FontOptions (12.5f), Theme::chrome); as.setWordWrap (juce::AttributedString::byWord);
            juce::TextLayout tl; tl.createLayout (as, (float) juce::jmax (100, w));
            return (int) std::ceil (tl.getHeight()) + 2;
        }
        int itemHeight (const Item& it, int w) const
        {
            int tw = w - (it.showStatus ? 130 : 0);
            return 10 + (it.heading.isNotEmpty() ? 18 : 0) + textHeight (it.text, tw) + (it.source.isNotEmpty() ? 17 : 0);
        }
        std::vector<Item> items;
        std::vector<std::pair<juce::Rectangle<int>, juce::String>> links;
        int layoutCache = -1;
    };

    // Einfache Auswahlliste
    class SimpleList : public juce::Component, private juce::ListBoxModel
    {
    public:
        SimpleList() { box.setModel (this); box.setRowHeight (30); lookAndFeelChanged(); addAndMakeVisible (box); }
        void lookAndFeelChanged() override { box.setColour (juce::ListBox::backgroundColourId, Theme::panel); }      // Erscheinungsbild gewechselt
        void setRows (juce::StringArray main, juce::StringArray sub = {}) { a = std::move (main); b = std::move (sub); box.updateContent(); box.repaint(); }
        int selected() const { return box.getSelectedRow(); }
        void select (int r) { box.selectRow (r); }
        std::function<void (int)> onSelect, onDouble;
        void resized() override { box.setBounds (getLocalBounds()); }
        int getNumRows() override { return a.size(); }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool sel) override
        {
            if (sel) { g.setColour (Theme::red); g.fillRoundedRectangle (0.0f, (float) h * 0.5f - 7.0f, 3.0f, 14.0f, 1.5f); }
            g.setColour (sel ? juce::Colours::white : Theme::chrome.withAlpha (0.85f)); g.setFont (juce::FontOptions (13.0f, sel ? juce::Font::bold : juce::Font::plain));
            g.drawText (a[row], 10, 0, w / 2, h, juce::Justification::centredLeft, true);
            g.setColour (Theme::dim); g.setFont (juce::FontOptions (11.5f));
            g.drawText (b[row], w / 2, 0, w / 2 - 10, h, juce::Justification::centredRight, true);
        }
        void selectedRowsChanged (int r) override { if (onSelect) onSelect (r); }
        void listBoxItemDoubleClicked (int r, const juce::MouseEvent&) override { if (onDouble) onDouble (r); }
        juce::ListBox box;
    private:
        juce::StringArray a, b;
    };

    // Abweichungs-Karte eines Dateivergleichs
    class DiffMap : public juce::Component
    {
    public:
        std::vector<float> map;
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat();
            g.setColour (Theme::control.darker (0.3f)); g.fillRoundedRectangle (r, 5.0f);
            if (map.empty()) return;
            float w = r.getWidth() / (float) map.size();
            for (size_t i = 0; i < map.size(); ++i)
                if (map[i] > 0)
                {
                    g.setColour (juce::Colour (0xffff9f0a).withAlpha (0.25f + 0.75f * map[i]));
                    g.fillRect (r.getX() + w * (float) i, r.getY() + 2, juce::jmax (1.0f, w), r.getHeight() - 4);
                }
        }
    };
}

// ====================================================================== Geraete-Fotos
// Echte Fotos (Wikimedia Commons, freie Lizenz, im Tool genannt). Eigenes Foto des Nutzers hat Vorrang.
namespace KorgPhoto
{
    struct Info { const char* resource; const char* author; const char* license; const char* source; const char* note; };
    inline Info info (const juce::String& id)
    {
        static const char* esx = "https://commons.wikimedia.org/wiki/File:Korg_Electribe_SX_(ESX-1).jpg";
        static const char* emx = "https://commons.wikimedia.org/wiki/File:Korg_Electribe_MX.jpg";
        static const char* e2  = "https://commons.wikimedia.org/wiki/File:Korg_Electribe_EMX2_Music_Production_Station_%2B_ESX2_Sampler_Music_Production_Station,_along_with_Taktile_USB_Controller_Keyboard_-_2015_NAMM_Show.jpg";
        if (id == "esx1_sm") return { "device_esx1_jpg", "Annie Roi", "CC BY 2.0", esx, "" };
        if (id == "esx1_sd") return { "device_esx1_jpg", "Annie Roi", "CC BY 2.0", esx, "Foto zeigt die SmartMedia-Version. Die SD-Version sieht außen gleich aus – nur mit SD-Kartenschacht." };
        if (id == "emx1_sm") return { "device_emx1_jpg", "Kirby Urner", "CC BY 2.0", emx, "" };
        if (id == "emx1_sd") return { "device_emx1_jpg", "Kirby Urner", "CC BY 2.0", emx, "Foto zeigt die SmartMedia-Version. Die SD-Version sieht außen gleich aus – nur mit SD-Kartenschacht." };
        if (id == "electribe2") return { "device_e2_jpg", "Pete Brown", "CC BY 2.0", e2, "" };
        return { "device_es2_jpg", "Pete Brown", "CC BY 2.0", e2, "Foto vom electribe – gleiches Gehäuse; Farbe an den schwarzen sampler angepasst." };
    }
    inline juce::File customFile (const juce::String& id)
    {
        for (auto ext : { ".jpg", ".png" }) { auto f = Korg::dir ("Fotos").getChildFile (id + ext); if (f.existsAsFile()) return f; }
        return {};
    }
    inline juce::Image builtIn (const juce::String& id)
    {
        static std::map<juce::String, juce::Image> cache;
        auto res = juce::String (info (id).resource);
        if (auto it = cache.find (res); it != cache.end()) return it->second;
        int size = 0;
        auto* data = BinaryData::getNamedResource (res.toRawUTF8(), size);
        auto img = data != nullptr ? juce::ImageFileFormat::loadFrom (data, (size_t) size) : juce::Image();
        cache[res] = img;
        return img;
    }
    inline juce::Image load (const juce::String& id)
    {
        // eigenes Foto nur neu laden, wenn sich die Datei geaendert hat (grosse Fotos nicht bei jedem Klick dekodieren)
        struct Cached { juce::File file; juce::Time time; juce::int64 size = 0; juce::Image img; };
        static std::map<juce::String, Cached> cache;
        if (auto f = customFile (id); f.existsAsFile())
        {
            auto& c = cache[id];
            if (c.file != f || c.time != f.getLastModificationTime() || c.size != f.getSize() || ! c.img.isValid())
            {
                c.file = f; c.time = f.getLastModificationTime(); c.size = f.getSize();
                c.img = juce::ImageFileFormat::loadFrom (f);
                // fuer die Anzeige reicht eine handliche Groesse
                if (c.img.isValid() && c.img.getWidth() > 1600)
                    c.img = c.img.rescaled (1600, juce::roundToInt (1600.0 * c.img.getHeight() / c.img.getWidth()), juce::Graphics::highResamplingQuality);
            }
            if (c.img.isValid()) return c.img;
        }
        return builtIn (id);
    }
    // kleines Vorschaubild fuer die Geraete-Leiste (einmal berechnet, solange das Foto gleich bleibt)
    inline juce::Image thumbnail (const juce::String& id)
    {
        struct T { juce::Image src, img; };
        static std::map<juce::String, T> cache;
        auto full = load (id);
        auto& t = cache[id];
        if (t.src != full || ! t.img.isValid())
        {
            t.src = full;
            t.img = full.isValid() ? full.rescaled (300, juce::jmax (1, juce::roundToInt (300.0 * full.getHeight() / full.getWidth())), juce::Graphics::highResamplingQuality) : juce::Image();
        }
        return t.img;
    }
    // Eigenes Foto uebernehmen (Kopie im Lab-Ordner; JPEG/PNG, hoechstens 25 MB)
    inline juce::String setCustom (const juce::String& id, const juce::File& src)
    {
        if (! src.existsAsFile()) return "Datei nicht gefunden";
        if (src.getSize() > 25 * 1024 * 1024) return Korg::u8 ("Foto ist größer als 25 MB");
        auto img = juce::ImageFileFormat::loadFrom (src);
        if (! img.isValid()) return Korg::u8 ("Kein lesbares Foto (JPG oder PNG wählen)");
        auto ext = src.hasFileExtension ("png") ? juce::String (".png") : juce::String (".jpg");
        auto old = customFile (id);
        if (old == src) return {};                                  // dieselbe Datei nochmal gewaehlt
        if (old.existsAsFile()) old.deleteFile();
        auto dst = Korg::dir ("Fotos").getChildFile (id + ext);
        if (ext == ".png" || src.hasFileExtension ("jpg;jpeg")) { if (! src.copyFileTo (dst)) return Korg::u8 ("Speichern nicht möglich"); }
        else { juce::FileOutputStream o (dst); juce::JPEGImageFormat jp; jp.setQuality (0.9f); if (! o.openedOk() || ! jp.writeImageToStream (img, o)) return Korg::u8 ("Speichern nicht möglich"); }
        return {};
    }
    inline void removeCustom (const juce::String& id) { if (auto f = customFile (id); f.existsAsFile()) f.deleteFile(); }

    // Kurze, verstaendliche Angaben je Geraet
    inline juce::String shortName (const juce::String& id)
    {
        if (id == "esx1_sm") return "ESX-1";
        if (id == "esx1_sd") return "ESX-1 SD";
        if (id == "emx1_sm") return "EMX-1";
        if (id == "emx1_sd") return "EMX-1 SD";
        if (id == "electribe2") return "electribe";
        return "electribe sampler";
    }
    inline juce::String tagline (const juce::String& id)
    {
        if (id == "esx1_sm") return Korg::u8 ("Sampler mit Röhren  ·  2003  ·  SmartMedia-Karte");
        if (id == "esx1_sd") return Korg::u8 ("Sampler mit Röhren  ·  2010  ·  SD-Karte");
        if (id == "emx1_sm") return Korg::u8 ("Synthesizer & Drums mit Röhren  ·  2003  ·  SmartMedia-Karte");
        if (id == "emx1_sd") return Korg::u8 ("Synthesizer & Drums mit Röhren  ·  2010  ·  SD-Karte");
        if (id == "electribe2") return Korg::u8 ("Synthesizer & Groovebox  ·  2014  ·  SD-Karte");
        return Korg::u8 ("Sampler & Groovebox  ·  2014  ·  SD-Karte");
    }
}

namespace KorgUi
{
    // Kopf der Seite: Geraete-Leiste (Fotos), grosses Foto des gewaehlten Geraets, was geht, Reiter
    class DeviceHeader : public juce::Component
    {
    public:
        struct Action { juce::String label; int tab; };
        DeviceHeader()
        {
            for (auto* b : { &ownPhoto, &originalPhoto }) { addChildComponent (*b); }
            ownPhoto.setButtonText (de ("Eigenes Foto …"));
            originalPhoto.setButtonText (de ("Original-Foto"));
            addAndMakeVisible (tabs);
            tabs.onChange = [this] (int i) { if (onTab) onTab (i); };
        }
        std::function<void (int)> onDevice, onTab, onAction;
        juce::TextButton ownPhoto, originalPhoto;
        NanoUi::SegmentBar tabs { juce::StringArray { "-" } };

        void setDevice (int index, std::vector<Action> acts)
        {
            selected = index;
            actions = std::move (acts);
            auto id = Korg::profiles()[(size_t) index].id;
            photo = KorgPhoto::load (id);
            custom = KorgPhoto::customFile (id).existsAsFile();
            thumbs.clear();
            for (auto& p : Korg::profiles()) thumbs.push_back (KorgPhoto::thumbnail (p.id));
            ownPhoto.setVisible (true);
            originalPhoto.setVisible (custom);
            resized(); repaint();
        }
        bool showsCustomPhoto() const { return custom; }
        int idealHeight (int w) const { return stripH + 14 + photoH (w) + 14 + 32; }

        void paint (juce::Graphics& g) override
        {
            // Geraete-Leiste
            auto& ps = Korg::profiles();
            for (int i = 0; i < (int) ps.size(); ++i)
            {
                auto r = tile (i).toFloat();
                auto img = r.withHeight (r.getHeight() - 22);
                juce::Path clip; clip.addRoundedRectangle (img, 8.0f);
                {
                    juce::Graphics::ScopedSaveState s (g);
                    g.reduceClipRegion (clip);
                    g.setColour (Theme::control); g.fillRect (img);
                    if (i < (int) thumbs.size() && thumbs[(size_t) i].isValid())
                        g.drawImage (thumbs[(size_t) i], img, juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);
                    if (i != selected) { g.setColour (juce::Colours::black.withAlpha (hover == i ? 0.15f : 0.38f)); g.fillRect (img); }
                }
                if (i == selected) { g.setColour (Theme::red); g.drawRoundedRectangle (img.expanded (1.5f), 9.5f, 2.5f); }
                g.setColour (i == selected ? Theme::chrome : Theme::dim);
                g.setFont (juce::FontOptions (12.0f, i == selected ? juce::Font::bold : juce::Font::plain));
                g.drawText (KorgPhoto::shortName (ps[(size_t) i].id), r.removeFromBottom (18), juce::Justification::centred, true);
            }
            // grosses Foto
            auto pr = photoRect().toFloat();
            juce::Path clip; clip.addRoundedRectangle (pr, 14.0f);
            {
                juce::Graphics::ScopedSaveState s (g);
                g.reduceClipRegion (clip);
                g.setColour (Theme::control); g.fillRect (pr);
                if (photo.isValid()) g.drawImage (photo, pr, juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);
            }
            g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawRoundedRectangle (pr.reduced (0.5f), 14.0f, 1.0f);

            // Text rechts
            auto t = infoRect();
            auto& p = ps[(size_t) selected];
            g.setColour (Theme::chrome); g.setFont (juce::FontOptions (26.0f).withStyle ("Heavy"));
            g.drawText (KorgPhoto::shortName (p.id), t.removeFromTop (34), juce::Justification::centredLeft, true);
            g.setColour (Theme::dim); g.setFont (juce::FontOptions (12.5f));
            g.drawFittedText (KorgPhoto::tagline (p.id), t.removeFromTop (34), juce::Justification::topLeft, 2, 1.0f);
            t.removeFromTop (10);
            g.setColour (Theme::chrome); g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText (de ("Das kannst du hier machen"), t.removeFromTop (22), juce::Justification::centredLeft);
            actionRects.clear();
            for (int i = 0; i < (int) actions.size(); ++i)
            {
                auto r = t.removeFromTop (30);
                auto pill = r.reduced (0, 3).toFloat();
                if (hoverAction == i) { g.setColour (juce::Colours::white.withAlpha (0.22f)); g.drawRoundedRectangle (pill.reduced (0.5f), 8.0f, 1.0f); }
                g.setColour (Theme::ok); g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
                g.drawText (juce::String::fromUTF8 ("✓"), pill.removeFromLeft (28), juce::Justification::centred);
                g.setColour (Theme::chrome); g.setFont (juce::FontOptions (12.5f));
                g.drawText (actions[(size_t) i].label, pill.withTrimmedRight (24), juce::Justification::centredLeft, true);
                g.setColour (Theme::dim);
                g.drawText (juce::String::fromUTF8 ("›"), pill.removeFromRight (22), juce::Justification::centred);
                actionRects.push_back (r);
            }
            // Foto-Angabe unter dem Foto
            auto c = creditRect();
            auto inf = KorgPhoto::info (p.id);
            juce::String credit = custom ? de ("Dein eigenes Foto") : de ("Foto: ") + inf.author + Korg::u8 ("  ·  ") + inf.license + de ("  ·  Wikimedia Commons");
            if (! custom && juce::String::fromUTF8 (inf.note).isNotEmpty()) credit << "\n" << juce::String::fromUTF8 (inf.note);
            g.setColour (Theme::dim.withAlpha (0.85f)); g.setFont (juce::FontOptions (10.5f));
            g.drawFittedText (credit, c, juce::Justification::topLeft, 3, 1.0f);
        }
        void resized() override
        {
            auto c = creditRect();
            auto b = infoRect().removeFromBottom (30);
            if (custom) { originalPhoto.setBounds (b.removeFromRight (120)); b.removeFromRight (8); }
            ownPhoto.setBounds (b.removeFromRight (130));
            juce::ignoreUnused (c);
            tabs.setBounds (0, getHeight() - 32, getWidth(), 32);
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            for (int i = 0; i < (int) Korg::profiles().size(); ++i)
                if (tile (i).contains (e.getPosition())) { if (onDevice) onDevice (i); return; }
            for (int i = 0; i < (int) actionRects.size(); ++i)
                if (actionRects[(size_t) i].contains (e.getPosition())) { if (onAction) onAction (actions[(size_t) i].tab); return; }
            if (! custom && creditRect().contains (e.getPosition()))
                juce::URL (KorgPhoto::info (Korg::profiles()[(size_t) selected].id).source).launchInDefaultBrowser();
        }
        void mouseMove (const juce::MouseEvent& e) override
        {
            int h = -1, a = -1;
            for (int i = 0; i < (int) Korg::profiles().size(); ++i) if (tile (i).contains (e.getPosition())) h = i;
            for (int i = 0; i < (int) actionRects.size(); ++i) if (actionRects[(size_t) i].contains (e.getPosition())) a = i;
            bool link = ! custom && creditRect().contains (e.getPosition());
            setMouseCursor (h >= 0 || a >= 0 || link ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            if (h != hover || a != hoverAction) { hover = h; hoverAction = a; repaint(); }
        }
        void mouseExit (const juce::MouseEvent&) override { hover = hoverAction = -1; repaint(); }
        juce::Rectangle<int> tile (int i) const
        {
            int n = (int) Korg::profiles().size();
            int w = (getWidth() - 10 * (n - 1)) / juce::jmax (1, n);
            return { i * (w + 10), 0, w, stripH };
        }
        juce::Rectangle<int> photoRect() const
        {
            int w = (int) (getWidth() * 0.58f);
            return { 0, stripH + 14, w, photoH (getWidth()) - 34 };
        }
        juce::Rectangle<int> creditRect() const { auto p = photoRect(); return { p.getX() + 2, p.getBottom() + 4, p.getWidth() - 4, 30 }; }
        juce::Rectangle<int> infoRect() const
        {
            auto p = photoRect();
            return { p.getRight() + 22, p.getY(), getWidth() - p.getRight() - 22, photoH (getWidth()) };
        }
        const std::vector<Action>& getActions() const { return actions; }
    private:
        static constexpr int stripH = 92;
        // Fotohoehe aus dem Seitenverhaeltnis des Fotos: das ganze Geraet bleibt sichtbar
        int photoH (int w) const
        {
            float aspect = photo.isValid() ? (float) photo.getWidth() / (float) juce::jmax (1, photo.getHeight()) : 1.5f;
            return juce::jlimit (240, 520, (int) (w * 0.58f / aspect)) + 34;
        }
        int selected = 0, hover = -1, hoverAction = -1;
        bool custom = false;
        juce::Image photo;
        std::vector<juce::Image> thumbs;
        std::vector<Action> actions;
        std::vector<juce::Rectangle<int>> actionRects;
    };
}

class KorgLabPage : public Ui::Page
{
public:
    KorgLabPage()
        : Ui::Page ("KORG Custom Lab", de ("Wähle dein Gerät. Du siehst nur, was bei genau diesem Gerät wirklich funktioniert."))
    {
        header.onDevice = [this] (int i) { setDevice (i); };
        header.onTab = [this] (int i) { if (i >= 0 && i < (int) tabIds.size()) showTab (tabIds[(size_t) i]); };
        header.onAction = [this] (int t) { showTab (t); };
        header.ownPhoto.onClick = [this] { chooseFile (de ("Foto von deinem Gerät wählen"), "*.jpg;*.jpeg;*.png", [this] (juce::File f) { setOwnPhoto (f); }); };
        header.originalPhoto.onClick = [this] { KorgPhoto::removeCustom (device().id); refreshHeader(); };
        auto& h = form.section (de ("Dein Gerät"));
        headerHolder.owner = this;
        headerHolder.addAndMakeVisible (header);
        h.addCustom (&headerHolder, 400);
        loadState();
        buildFirmware(); buildInstall(); buildBackup(); buildAnalysis(); buildBoot(); buildHelp();
        updateTabs();
        refreshAll();
        showTab (tabIds.front());
        // Zwei Bereiche: Geraete (wie bisher) und Electribe Manager
        addAndMakeVisible (areas); areas.onChange = [this] (int i) { showArea (i); };
        addChildComponent (manager); manager.photo = [] (const juce::String& id) { return KorgPhoto::thumbnail (id); }; manager.refreshMap();
    }
    enum Area { areaDevices, areaManager };
    void showArea (int i)
    {
        areas.setSelected (i, false); viewport.setVisible (i == areaDevices); manager.setVisible (i == areaManager);
        subtitle = i == areaManager ? de ("ESX-1- und electribe-Projekte öffnen, bearbeiten, speichern und exportieren.") : de ("Wähle dein Gerät. Du siehst nur, was bei genau diesem Gerät wirklich funktioniert.");
        if (i == areaManager && ! manager.isEditing()) manager.refreshMap(); repaint();
    }
    TribeUi::Manager& getManager() { return manager; }
    ~KorgLabPage() override { poll.stopTimer(); for (auto* d : downloads) d->cancel(); downloads.clear(); }

    enum { tabFirmware, tabInstall, tabBackup, tabAnalysis, tabBoot, tabHelp };
    static juce::String tabName (int t)
    {
        static const char* n[] = { "Firmware laden", "Update-Anleitung", "Sichern", "Datei prüfen", "Boot-Name", "Hilfe" };
        return juce::String::fromUTF8 (n[t]);
    }
    // Reiter nur fuer das, was dieses Geraet wirklich kann (Profil: offers)
    bool tabWorks (int t) const
    {
        auto& d = device();
        switch (t)
        {
            case tabFirmware: return d.offers ("download") && hasDownload();
            case tabInstall:  return d.offers ("install_guide") && ! d.updateSteps.empty();
            case tabBackup:   return d.offers ("backup");
            case tabAnalysis: return d.offers ("analyse") && ! Korg::firmwareFor (d.id).empty();   // nur wo es echte KORG-Firmware zum Erkennen gibt
            case tabBoot:     return d.offers ("boot_name");
            default:          return true;
        }
    }
    void showTab (int t)
    {
        updateTabs();
        if (std::find (tabIds.begin(), tabIds.end(), t) == tabIds.end()) t = tabIds.front();
        current = t;
        header.tabs.setSelected ((int) (std::find (tabIds.begin(), tabIds.end(), t) - tabIds.begin()), false);
        for (auto& [card, tab] : cardTab) card->setVisible (tab == t);
        refreshAll();
        relayout();
    }
    int currentTab() const { return current; }
    bool tabAvailable (int t) const { return std::find (tabIds.begin(), tabIds.end(), t) != tabIds.end(); }
    juce::StringArray tabNames() const { juce::StringArray n; for (int t : tabIds) n.add (tabName (t)); return n; }

    // ------------------------------------------------ fuer Tests und Schnellaktionen
    bool autoConfirm = false;                                  // Tests: Rueckfragen als bestaetigt behandeln
    const Korg::Profile& device() const { return Korg::profiles()[(size_t) deviceIndex]; }
    void setDevice (int i)
    {
        deviceIndex = juce::jlimit (0, (int) Korg::profiles().size() - 1, i);
        saveState();
        showTab (current);
    }
    juce::StringArray actionLabels() const { juce::StringArray a; for (auto& x : header.getActions()) a.add (x.label); return a; }
    KorgUi::DeviceHeader& getHeader() { return header; }
    juce::String setOwnPhoto (const juce::File& f)
    {
        auto err = KorgPhoto::setCustom (device().id, f);
        lastMessage = err.isEmpty() ? de ("Eigenes Foto übernommen") : err;
        refreshHeader();
        return err;
    }
    void importFirmwareFile (const juce::File& f)
    {
        Korg::ArchiveItem it;
        auto err = Korg::importFirmware (f, device(), &it);
        lastMessage = err.isEmpty() ? de ("Hinzugefügt: ") + f.getFileName() : err;
        if (err.isEmpty()) analyseFile (it.file, false);
        refreshAll(); relayout();
    }
    void analyseFile (const juce::File& f, bool jump = true)
    {
        analysedFile = f;
        analysis = Korg::analyse (f, device().id);
        hexOffset = 0;
        compareInfo.clear(); diffMap.map.clear(); diffMap.repaint();
        refreshAnalysis();
        if (jump && tabWorks (tabAnalysis) && currentTab() != tabAnalysis) showTab (tabAnalysis);
    }
    // Ergebnis in einfachen Worten
    juce::String plainResult() const
    {
        if (! analysedFile.existsAsFile()) return de ("Noch keine Datei gewählt.");
        juce::String s;
        if (analysis.match != nullptr)
        {
            auto* p = Korg::profile (analysis.match->device);
            s << juce::String::fromUTF8 ("✓  ") << de ("Offizielle KORG-Firmware ") << analysis.match->version << de (" für ") << (p ? KorgPhoto::shortName (p->id) : analysis.match->device);
            if (analysis.match->device != device().id) s << de ("\n⚠  Achtung: Diese Datei gehört NICHT zu deinem gewählten Gerät (") << KorgPhoto::shortName (device().id) << ").";
        }
        else s << de ("Keine bekannte KORG-Firmware. Art der Datei: ") << analysis.kind;
        s << "\n" << analysis.fileName << Korg::u8 ("  ·  ") << juce::String ((double) analysis.size / 1024.0, 1) << " KB";
        if (analysis.kind == "ZIP-Archiv") s << Korg::u8 ("  ·  ") << juce::String ((int) analysis.zip.size()) << de (" Datei(en) im Archiv");
        return s;
    }
    void compareWith (const juce::File& other)
    {
        if (! analysedFile.existsAsFile()) return;
        auto c = Korg::compareFiles (analysedFile, other);
        diffMap.map = c.map; diffMap.repaint();
        compareInfo = ! c.readable ? de ("Nicht verglichen: Eine Datei ist größer als 64 MB oder nicht lesbar.")
                    : c.identical() ? de ("Identisch mit ") + other.getFileName()
                    : juce::String (c.differing) + de (" von ") + juce::String (c.compared) + de (" Bytes unterschiedlich (")
                      + juce::String (100.0 * (double) c.differing / (double) juce::jmax ((juce::int64) 1, c.compared), 2) + Korg::u8 (" %)");
        compareLabel.setText (compareInfo, juce::dontSendNotification);
        relayout();
    }
    void backupFolderNow (const juce::File& folder)
    {
        Korg::Backup b;
        auto err = Korg::backupFolder (folder, KorgPhoto::shortName (device().id) + " " + folder.getFileName(), &b);
        lastMessage = err.isEmpty() ? de ("Gesichert: ") + juce::String (b.files) + de (" Dateien. Auf der Karte wurde nichts verändert.") : de ("Sichern: ") + err;
        refreshAll(); relayout();
    }
    void toggleStep (int i)
    {
        auto& items = installSteps.getItems();
        if (i < 0 || i >= (int) items.size()) return;
        auto key = device().id + ":" + items[(size_t) i].heading;
        if (checked.contains (key)) checked.removeString (key); else checked.add (key);
        saveState();
        refreshInstall();
    }
    bool stepChecked (int i) const
    {
        auto& items = installSteps.getItems();
        return i >= 0 && i < (int) items.size() && checked.contains (device().id + ":" + items[(size_t) i].heading);
    }
    juce::String reportText() const { return plainResult() + "\n\n" + reportBox.getText(); }
    const KorgUi::FactList& installList() const { return installSteps; }
    const KorgUi::FactList& docsList() const { return docsFacts; }
    void setDocSearch (const juce::String& s) { docSearch.setText (s, juce::dontSendNotification); refreshDocs(); relayout(); }
    bool installPrepAllowed() const { return device().updateStatus == Korg::Status::verifiedOfficial && ! Korg::firmwareFor (device().id).empty(); }
    juce::String getLastMessage() const { return lastMessage; }
    void setDetails (bool on) { details = on; detailsBtn.setButtonText (on ? de ("Technische Details ausblenden") : de ("Technische Details zeigen")); refreshAll(); relayout(); }

    void resized() override
    {
        Ui::Page::resized(); relayout(); areas.setBounds (getWidth() - 22 - 320, 24, 320, 32);
        manager.setBounds (getLocalBounds().withTrimmedTop (84).withTrimmedLeft (36).withTrimmedRight (22).withTrimmedBottom (26));
    }

private:
    juce::Rectangle<int> contentArea() const override
    {
        auto r = getLocalBounds().withTrimmedTop (88).withTrimmedLeft (36).withTrimmedRight (22).withTrimmedBottom (30);
        return r.withWidth (juce::jmin (r.getWidth(), 860));
    }
    bool hasDownload() const
    {
        for (auto& f : Korg::firmwareFor (device().id)) if (f.url.isNotEmpty()) return true;
        return false;
    }
    void updateTabs()
    {
        std::vector<int> ids;
        for (int t = tabFirmware; t <= tabHelp; ++t) if (tabWorks (t)) ids.push_back (t);
        if (ids == tabIds) return;
        tabIds = ids;
        header.tabs.setItems (tabNames());
    }
    void refreshHeader()
    {
        static const std::pair<int, const char*> acts[] = {
            { tabFirmware, "Neueste Firmware direkt von KORG laden" }, { tabInstall, "Schritt für Schritt updaten" },
            { tabBackup, "Speicherkarte sichern" }, { tabAnalysis, "Firmware-Datei prüfen" },
            { tabBoot, "Eigenen Namen beim Start zeigen" }, { tabHelp, "Anleitungen und Hilfe" } };
        std::vector<KorgUi::DeviceHeader::Action> a;
        for (auto& [t, l] : acts) if (tabWorks (t)) a.push_back ({ de (l), t });
        header.setDevice (deviceIndex, a);
        relayout();
    }

    // ------------------------------------------------ Dialoge
    void confirm (const juce::String& title, const juce::String& text, std::function<void()> yes)
    {
        if (autoConfirm) { yes(); return; }
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, title, text, "OK", de ("Abbrechen"), this,
                                            juce::ModalCallbackFunction::create ([yes] (int r) { if (r == 1) yes(); }));
    }
    void chooseFile (const juce::String& title, const juce::String& pattern, std::function<void (juce::File)> done, bool folder = false)
    {
        chooser = std::make_unique<juce::FileChooser> (title, juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads"), pattern);
        int flags = juce::FileBrowserComponent::openMode | (folder ? juce::FileBrowserComponent::canSelectDirectories : juce::FileBrowserComponent::canSelectFiles);
        chooser->launchAsync (flags, [done, folder] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (folder ? f.isDirectory() : f.existsAsFile()) done (f);
        });
    }
    juce::TextButton* button (const char* text, std::function<void()> click, bool hot = false)
    {
        auto* b = buttons.add (new juce::TextButton (de (text)));
        b->onClick = std::move (click);
        if (hot) b->getProperties().set ("hot", true);
        return b;
    }
    struct ButtonRow : juce::Component
    {
        std::vector<juce::Component*> items;
        void add (juce::Component* c) { items.push_back (c); addAndMakeVisible (c); }
        void resized() override
        {
            auto r = getLocalBounds();
            int w = (r.getWidth() - 8 * ((int) items.size() - 1)) / juce::jmax (1, (int) items.size());
            for (auto* c : items) { c->setBounds (r.removeFromLeft (w).withSizeKeepingCentre (w, 32)); r.removeFromLeft (8); }
        }
    };
    ButtonRow* buttonRow (std::initializer_list<juce::Component*> cs) { auto* r = rows.add (new ButtonRow()); for (auto* c : cs) r->add (c); return r; }
    struct FactHolder : juce::Component
    {
        explicit FactHolder (KorgUi::FactList& l) : list (l) { addAndMakeVisible (list); }
        KorgUi::FactList& list;
        void resized() override { list.setBounds (getLocalBounds()); }
    };
    Ui::Card& factCard (const juce::String& title, const juce::String& hint, KorgUi::FactList& list, int tab)
    {
        auto& c = form.section (title, hint);
        auto* h = holders.add (new FactHolder (list));
        c.addCustom (h, 40);
        factCards.push_back ({ &c, &list });
        cardTab[&c] = tab;
        return c;
    }
    Ui::Card& card (const juce::String& title, const juce::String& hint, int tab) { auto& c = form.section (title, hint); cardTab[&c] = tab; return c; }
    struct HeaderHolder : juce::Component
    {
        KorgLabPage* owner = nullptr;
        void resized() override { owner->header.setBounds (getLocalBounds()); }
    };
    // Hoehen, die vom Inhalt abhaengen, neu setzen
    void relayout()
    {
        int w = juce::jmax (300, contentArea().getWidth() - 14) - 32;
        for (auto& [c, list] : factCards)
            if (auto* holder = list->getParentComponent())
                if (auto* row = dynamic_cast<Ui::Row*> (holder->getParentComponent()))
                    row->height = list->idealHeight (w) + 20;
        if (auto* row = dynamic_cast<Ui::Row*> (headerHolder.getParentComponent()))
            row->height = header.idealHeight (w) + 20;
        Ui::Page::relayout();
    }

    // ------------------------------------------------ Firmware laden
    struct FirmwareRow : juce::Component
    {
        FirmwareRow()
        {
            for (auto* b : { &dl, &view, &reveal, &cancel }) addChildComponent (*b);
            dl.getProperties().set ("hot", true);
            addChildComponent (bar);
            cancel.setButtonText (de ("Abbrechen"));
            view.setButtonText (de ("Ansehen"));
            reveal.setButtonText (de ("Im Finder"));
        }
        Korg::FirmwareInfo fw;
        juce::String status;
        bool downloaded = false, running = false, newest = false;
        double progress = 0;
        juce::ProgressBar bar { progress };
        juce::TextButton dl, view, reveal, cancel;
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().reduced (0, 6);
            auto top = r.removeFromTop (22);
            g.setColour (Theme::chrome); g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
            g.drawText ("Version " + fw.version, top, juce::Justification::centredLeft);
            if (newest)
            {
                juce::GlyphArrangement ga; ga.addLineOfText (juce::FontOptions (15.0f, juce::Font::bold), "Version " + fw.version, 0, 0);
                auto x = (float) top.getX() + ga.getBoundingBox (0, -1, true).getWidth() + 10;
                auto pill = juce::Rectangle<float> (x, (float) top.getY() + 3, 62, 17);
                g.setColour (Theme::ok.withAlpha (0.18f)); g.fillRoundedRectangle (pill, 8.5f);
                g.setColour (Theme::ok); g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
                g.drawText (de ("NEUESTE"), pill, juce::Justification::centred);
            }
            g.setColour (Theme::dim); g.setFont (juce::FontOptions (12.0f));
            g.drawText ((fw.date.isNotEmpty() ? fw.date.upToFirstOccurrenceOf (" ", false, false) + Korg::u8 ("  ·  ") : juce::String())
                        + (fw.sizeKB >= 1024 ? juce::String (fw.sizeKB / 1024.0, 1) + " MB" : juce::String (fw.sizeKB, 0) + " KB") + de ("  ·  von KORG"),
                        r.removeFromTop (17), juce::Justification::centredLeft);
            g.setColour (downloaded ? Theme::ok : running ? juce::Colour (0xff0a84ff) : status.startsWith (de ("Fehler")) ? juce::Colour (0xffff453a) : Theme::dim);
            g.drawText (status, r.removeFromTop (17), juce::Justification::centredLeft, true);
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (0, 6);
            int rw = juce::jmin (420, r.getWidth() / 2);
            auto right = r.removeFromRight (rw).withSizeKeepingCentre (rw, 32);
            if (running) { cancel.setBounds (right.removeFromRight (100)); right.removeFromRight (8); bar.setBounds (right.reduced (0, 6)); return; }
            std::vector<juce::Component*> vis;
            for (auto* c : { (juce::Component*) &view, (juce::Component*) &reveal, (juce::Component*) &dl }) if (c->isVisible()) vis.push_back (c);
            int w = vis.empty() ? 0 : (right.getWidth() - 8 * ((int) vis.size() - 1)) / (int) vis.size();
            w = juce::jmin (w, 132); right = right.removeFromRight (w * (int) vis.size() + 8 * juce::jmax (0, (int) vis.size() - 1));      // nicht breiter als noetig
            for (auto* c : vis) { c->setBounds (right.removeFromLeft (w)); right.removeFromLeft (8); }
        }
        void update()
        {
            dl.setVisible (! running);
            dl.setButtonText (downloaded ? de ("Neu laden") : de ("Laden"));
            dl.getProperties().set ("hot", ! downloaded);
            view.setVisible (downloaded && ! running); reveal.setVisible (downloaded && ! running);
            bar.setVisible (running); cancel.setVisible (running);
            resized(); repaint();
        }
    };
    struct DownloadPoll : juce::Timer { KorgLabPage* owner = nullptr; void timerCallback() override { owner->pollDownloads(); } };

    void buildFirmware()
    {
        auto& k = card (de ("Firmware von KORG"), de ("Ein Klick lädt die Datei von der offiziellen KORG-Adresse und prüft sie."), tabFirmware);
        korgCard = &k;
        for (int i = 0; i < 4; ++i)
        {
            auto* r = fwRows.add (new FirmwareRow());
            r->dl.onClick = [this, i] { startDownload (i); };
            r->cancel.onClick = [this, i] { if (auto* d = downloadFor (fwRows[i]->fw)) d->cancel(); };
            r->view.onClick = [this, i] { if (auto a = Korg::archived (device(), fwRows[i]->fw)) analyseFile (a->file); };
            r->reveal.onClick = [this, i] { if (auto a = Korg::archived (device(), fwRows[i]->fw)) a->file.revealToUser(); };
            k.addCustom (r, 78);
        }
        licenseLink.setButtonText (de ("KORG-Lizenz und Download-Seite öffnen"));
        licenseLink.setColour (juce::HyperlinkButton::textColourId, juce::Colour (0xff0a84ff));
        licenseLink.setFont (juce::FontOptions (12.0f), false, juce::Justification::centredLeft);
        k.addCustom (&licenseLink, 28);
        poll.owner = this;

        auto& a = card (de ("Eigene Firmware-Dateien"), de ("Dateien, die du schon hast. Sie werden geschützt abgelegt und nie verändert."), tabFirmware);
        a.addCustom (buttonRow ({ button ("Datei hinzufügen …", [this] { chooseFile (de ("Firmware-Datei wählen"), "*", [this] (juce::File f) { importFirmwareFile (f); }); }),
                                  button ("Ansehen", [this] { auto ar = Korg::archive (device()); int r = archiveList.selected(); if (r >= 0 && r < (int) ar.size()) analyseFile (ar[(size_t) r].file); }),
                                  button ("Entfernen …", [this]
                                  {
                                      auto ar = Korg::archive (device()); int r = archiveList.selected();
                                      if (r < 0 || r >= (int) ar.size()) return;
                                      auto item = ar[(size_t) r];
                                      confirm (de ("Entfernen"), item.original + de (" kommt in den Papierkorb."), [this, item] { Korg::removeFromArchive (item); refreshAll(); relayout(); });
                                  }),
                                  button ("Ordner zeigen", [this] { Korg::firmwareDir (device()).revealToUser(); }) }), 50);
        archiveList.onDouble = [this] (int r) { auto ar = Korg::archive (device()); if (r >= 0 && r < (int) ar.size()) analyseFile (ar[(size_t) r].file); };
        a.addCustom (&archiveList, 150);
        Ui::caption (archiveStatus, 12.0f);
        a.addCustom (&archiveStatus, 30);
    }
    Korg::Download* downloadFor (const Korg::FirmwareInfo& fw)
    {
        for (auto* d : downloads) if (d->firmware().device == fw.device && d->firmware().version == fw.version) return d;
        return nullptr;
    }
    void startDownload (int i)
    {
        auto fw = fwRows[i]->fw;
        auto go = [this, fw]
        {
            if (auto* old = downloadFor (fw)) { if (old->getState() == Korg::Download::State::running) return; downloads.removeObject (old); }
            auto* d = downloads.add (new Korg::Download (fw, device(), testUrlOverride));
            Korg::log ("Download gestartet: " + fw.fileName + " (" + fw.url + ")");
            d->begin();
            poll.startTimerHz (10);
            refreshFirmware(); relayout();
        };
        if (autoConfirm) { go(); return; }
        auto text = de ("Die Datei kommt direkt von KORG und wird bei dir gespeichert.\n\n")
                  + de ("Dafür gilt die KORG-Lizenz: ") + fw.license + "\n" + fw.source + "\n\n"
                  + de ("Mit „Akzeptieren und laden“ bestätigst du, dass du die Lizenz akzeptierst.");
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::InfoIcon, fw.fileName, text, de ("Akzeptieren und laden"), de ("Abbrechen"), this,
                                            juce::ModalCallbackFunction::create ([go] (int r) { if (r == 1) go(); }));
    }
    void pollDownloads()
    {
        bool any = false;
        for (auto* d : downloads)
        {
            if (d->getState() == Korg::Download::State::running) { any = true; continue; }
            if (d->reported) continue;
            d->reported = true;
            lastMessage = d->firmware().fileName + ": " + d->message();
            if (d->getState() == Korg::Download::State::done) { auto it = d->result(); if (it.file.existsAsFile()) analyseFile (it.file, false); }
        }
        if (! any) poll.stopTimer();
        refreshFirmware();
        for (auto* r : fwRows) r->repaint();
        archiveStatus.setText (lastMessage, juce::dontSendNotification);
    }
    void refreshFirmware()
    {
        auto fws = Korg::firmwareFor (device().id);
        std::sort (fws.begin(), fws.end(), [] (auto& a, auto& b) { return Korg::compareVersions (a.version, b.version) > 0; });
        for (int i = 0; i < fwRows.size(); ++i)
        {
            auto* r = fwRows[i];
            bool vis = tabWorks (tabFirmware) && i < (int) fws.size() && fws[(size_t) i].url.isNotEmpty();
            if (auto* row = r->getParentComponent()) row->setVisible (vis);
            if (! vis) continue;
            r->fw = fws[(size_t) i];
            r->newest = i == 0;
            auto a = Korg::archived (device(), r->fw);
            auto* d = downloadFor (r->fw);
            r->running = d != nullptr && d->getState() == Korg::Download::State::running;
            r->downloaded = a.has_value();
            if (r->running) r->status = de ("Lädt … ") + juce::String ((double) d->bytesLoaded() / 1024.0, 0) + " KB";
            else if (a)
            {
                r->status = a->version == r->fw.version ? de ("✓ Geladen und geprüft – passt zu deinem ") + KorgPhoto::shortName (device().id)
                                                        : de ("✓ Geladen");
            }
            else if (d != nullptr && d->getState() != Korg::Download::State::done) r->status = de ("Fehler: ") + d->message();
            else r->status = de ("Noch nicht geladen");
            r->update();
        }
        if (! fws.empty()) licenseLink.setURL (juce::URL (fws.front().source));
        juce::StringArray a, b;
        for (auto& x : Korg::archive (device())) { a.add (x.original); b.add ((x.version.isNotEmpty() ? "Version " + x.version + Korg::u8 ("  ·  ") : juce::String()) + x.imported.formatted ("%d.%m.%Y")); }
        archiveList.setRows (a, b);
    }

    // ------------------------------------------------ Update-Anleitung
    void buildInstall()
    {
        factCard (de ("So updatest du dein Gerät"), de ("Nach der offiziellen KORG-Anleitung. Hake ab, was du erledigt hast."), installSteps, tabInstall);
        auto& ch = card (de ("Erledigt"), {}, tabInstall);
        for (int i = 0; i < 10; ++i)
        {
            auto* t = checks.add (new juce::ToggleButton());
            t->onClick = [this, i] { toggleStep (i); };
            ch.add ({}, {}, t, 0);
        }
        auto& g = card (de ("Wichtig"), {}, tabInstall);
        Ui::caption (prepStatus, 12.5f, Theme::chrome);
        prepStatus.setJustificationType (juce::Justification::topLeft);
        g.addCustom (&prepStatus, 52);
    }
    void refreshInstall()
    {
        auto& d = device();
        std::vector<KorgUi::FactList::Item> it;
        int n = 1;
        it.push_back ({ juce::String (n++) + de (". Daten sichern"), de ("Speichere deine Patterns und Samples und sichere die Speicherkarte im Reiter „Sichern“."), {}, {}, Korg::Status::verifiedOfficial, false });
        for (auto& s : d.updateSteps) it.push_back ({ juce::String (n++) + ". " + s.title, s.text, s.source, s.sourceTitle, s.status, false });
        installSteps.setItems (it);
        for (int i = 0; i < checks.size(); ++i)
        {
            bool vis = i < (int) it.size();
            checks[i]->setButtonText (vis ? it[(size_t) i].heading : juce::String());
            checks[i]->setToggleState (stepChecked (i), juce::dontSendNotification);
            if (auto* row = dynamic_cast<Ui::Row*> (checks[i]->getParentComponent())) row->setVisible (vis);
        }
        prepStatus.setText (de ("Das Lab verändert nichts an deinem Gerät oder deiner Karte. Strom während des Updates nie trennen. ")
                            + de ("Nur Dateien für ") + KorgPhoto::shortName (d.id) + de (" verwenden."), juce::dontSendNotification);
    }

    // ------------------------------------------------ Sichern
    void buildBackup()
    {
        auto& b = card (de ("Speicherkarte sichern"), de ("Karte in den Computer stecken, Ordner der Karte wählen – fertig. Auf der Karte wird nichts verändert."), tabBackup);
        b.addCustom (buttonRow ({ button ("Karte sichern …", [this] { chooseFile (de ("Ordner der Speicherkarte wählen"), {}, [this] (juce::File f) { backupFolderNow (f); }, true); }, true) }), 52);
        auto& l = card (de ("Deine Sicherungen"), {}, tabBackup);
        l.addCustom (&backupList, 150);
        l.addCustom (buttonRow ({ button ("Prüfen", [this]
                                  {
                                      auto bs = Korg::listBackups(); int r = backupList.selected();
                                      if (r < 0 || r >= (int) bs.size()) { backupStatus.setText (de ("Erst eine Sicherung in der Liste anklicken."), juce::dontSendNotification); return; }
                                      int ok = 0; auto err = Korg::verifyBackup (bs[(size_t) r].zip, &ok);
                                      lastMessage = err.isEmpty() ? de ("✓ ") + juce::String (ok) + de (" Dateien geprüft – alles in Ordnung.") : err;
                                      backupStatus.setText (lastMessage, juce::dontSendNotification);
                                  }),
                                  button ("Im Finder zeigen", [] { Korg::dir ("Backups").revealToUser(); }) }), 50);
        Ui::caption (backupStatus, 12.0f);
        l.addCustom (&backupStatus, 30);
        factCard (de ("Zurückspielen"), {}, restoreFacts, tabBackup);
    }
    void refreshBackup()
    {
        juce::StringArray a, b;
        for (auto& x : Korg::listBackups()) { a.add (x.label); b.add (juce::String (x.files) + de (" Dateien  ·  ") + x.time.formatted ("%d.%m.%Y %H:%M")); }
        backupList.setRows (a, b);
        if (lastMessage.isNotEmpty() && current == tabBackup) backupStatus.setText (lastMessage, juce::dontSendNotification);
        restoreFacts.setItems ({
            { de ("Karte wiederherstellen"), de ("Sicherung im Finder öffnen, ZIP entpacken und den Inhalt zurück auf die Karte kopieren. Danach am Gerät laden."), {}, {}, Korg::Status::verifiedOfficial, false } });
    }

    // ------------------------------------------------ Datei pruefen
    void buildAnalysis()
    {
        auto& c = card (de ("Datei prüfen"), de ("Zeigt, ob eine Datei echte KORG-Firmware ist und zu deinem Gerät passt."), tabAnalysis);
        c.addCustom (buttonRow ({ button ("Datei wählen …", [this] { chooseFile (de ("Datei prüfen"), "*", [this] (juce::File f) { analyseFile (f); }); }, true) }), 52);
        resultLabel.setJustificationType (juce::Justification::topLeft);
        resultLabel.setFont (juce::FontOptions (14.0f));
        resultLabel.setColour (juce::Label::textColourId, Theme::chrome);
        c.addCustom (&resultLabel, 70);
        auto& z = card (de ("Inhalt"), de ("Eintrag anklicken. „Kopie öffnen“ öffnet eine Kopie – das Original bleibt unverändert."), tabAnalysis);
        zipCard = &z;
        zipList.onSelect = [this] (int r) { zipPreview.setText (Korg::zipEntryPreview (analysedFile, r), false); };
        z.addCustom (&zipList, 150);
        zipPreview.setMultiLine (true); zipPreview.setReadOnly (true); zipPreview.setScrollbarsShown (true);
        zipPreview.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::plain));
        zipPreview.setColour (juce::TextEditor::backgroundColourId, Theme::bg);
        z.addCustom (&zipPreview, 170);
        z.addCustom (buttonRow ({ button ("Kopie öffnen", [this]
        {
            int r = zipList.selected();
            if (r < 0 || ! analysedFile.existsAsFile()) return;
            auto f = Korg::extractWorkCopy (analysedFile, r, analysis.sha256);
            if (f.existsAsFile()) { if (! testNoAutoOpen) f.startAsProcess(); lastMessage = de ("Kopie: ") + f.getFullPathName(); }
        }) }), 50);

        auto& t = card (de ("Für Profis"), {}, tabAnalysis);
        detailsBtn.onClick = [this] { setDetails (! details); };
        t.addCustom (buttonRow ({ &detailsBtn }), 50);
        detailsCard = &form.section (de ("Technische Details"), de ("Prüfsumme, Hex-Ansicht und Vergleich mit einer zweiten Datei."));
        cardTab[detailsCard] = tabAnalysis;
        for (auto* e : { &reportBox, &hexBox })
        {
            e->setMultiLine (true); e->setReadOnly (true); e->setScrollbarsShown (true);
            e->setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::plain));
            e->setColour (juce::TextEditor::backgroundColourId, Theme::bg); e->setColour (juce::TextEditor::textColourId, Theme::chrome);
            e->setColour (juce::TextEditor::outlineColourId, Theme::line);
        }
        detailsCard->addCustom (&reportBox, 200);
        detailsCard->addCustom (&hexBox, 220);
        detailsCard->addCustom (buttonRow ({ button ("◀", [this] { hexOffset = juce::jmax ((juce::int64) 0, hexOffset - hexPage); refreshHex(); }),
                                             button ("▶", [this] { if (hexOffset + hexPage < analysis.size) hexOffset += hexPage; refreshHex(); }),
                                             button ("Vergleichen mit …", [this] { if (analysedFile.existsAsFile()) chooseFile (de ("Zweite Datei"), "*", [this] (juce::File f) { compareWith (f); }); }) }), 50);
        detailsCard->addCustom (&diffMap, 24);
        Ui::caption (compareLabel, 12.0f);
        detailsCard->addCustom (&compareLabel, 30);
        detailsBtn.setButtonText (de ("Technische Details zeigen"));
    }
    void refreshAnalysis()
    {
        resultLabel.setText (plainResult(), juce::dontSendNotification);
        resultLabel.setColour (juce::Label::textColourId, analysis.match != nullptr && analysis.match->device != device().id && analysedFile.existsAsFile() ? Theme::warn : Theme::chrome);
        juce::StringArray a, b;
        auto ents = analysedFile.existsAsFile() && analysis.kind == "ZIP-Archiv" ? Korg::zipEntries (analysedFile) : std::vector<Korg::ZipView> {};
        for (auto& e : ents) { a.add (e.name); b.add (juce::String ((double) e.size / 1024.0, 1) + " KB" + (e.safe ? juce::String() : de ("  ⚠ unsicherer Pfad"))); }
        zipList.setRows (a, b);
        zipPreview.setText (ents.empty() ? juce::String() : de ("Eintrag anklicken …"), false);
        if (zipCard != nullptr) zipCard->setVisible (current == tabAnalysis && ! ents.empty());
        if (detailsCard != nullptr) detailsCard->setVisible (current == tabAnalysis && details && analysedFile.existsAsFile());
        reportBox.setText (analysedFile.existsAsFile() ? analysis.report() : juce::String(), false);
        refreshHex();
        compareLabel.setText (compareInfo, juce::dontSendNotification);
    }
    void refreshHex()
    {
        if (! analysedFile.existsAsFile()) { hexBox.setText ({}, false); return; }
        juce::FileInputStream in (analysedFile);
        juce::MemoryBlock m;
        if (in.openedOk()) { in.setPosition (hexOffset); in.readIntoMemoryBlock (m, (ssize_t) hexPage); }
        juce::String s;
        for (juce::int64 o = 0; o < (juce::int64) m.getSize(); o += 16)
        {
            auto line = Korg::hexLine (m, o);
            s << juce::String::toHexString (hexOffset + o).paddedLeft ('0', 8).toUpperCase() << line.substring (8) << "\n";
        }
        hexBox.setText (s, false);
    }

    // ------------------------------------------------ Hilfe

    // ------------------------------------------------ Boot-Name (eigener Lauftext beim Einschalten)
    // Nachbau des ESX-1-Displays beim Einschalten (8 x 2 Zeichen, je 5 x 8 Punkte, orange beleuchtet).
    // Ablauf wie in der Firmware 1.02: Zeile 1 die vier grossen KORG-Buchstaben, Zeile 2 alle 300 ms der naechste
    // Lauftext-Schritt (erst leer, dann 17 Bilder, danach endlos die 14 Bilder des Kreises).
    struct LcdPreview : juce::Component, private juce::Timer
    {
        LcdPreview() { startTimer (300); screen = Korg::BootName::Screen::marquee ("ELECTRIBE SX", Korg::BootName::korgGlyphs()); }
        ~LcdPreview() override { stopTimer(); }
        void setScreen (const Korg::BootName::Screen& s) { if (! (s == screen)) { bool framesChanged = s.frame != screen.frame; screen = s; if (framesChanged) tick = 2; repaint(); } }
        void setText (const juce::String& t) { setScreen (Korg::BootName::Screen::marquee (t, screen.glyphs)); }
        // Zeile 2 im aktuellen Schritt; leer waehrend des Einschaltens
        juce::String currentFrame() const
        {
            if (tick < 2) return {};
            int m = tick - 2;
            int idx = m < 20 ? m : 6 + (m - 20) % 14;                 // Tabelle der Firmware: leer, Bild 0..16, Bild 3, Bild 4
            if (idx == 0) return "      ";
            if (idx <= 17) return screen.frameText (idx - 1);
            return screen.frameText (idx == 18 ? 3 : 4);
        }
        void timerCallback() override
        {
            if (! isShowing()) return;
            if (++tick >= 2 + 20 + 14 * 3) tick = 0;                   // nach drei Runden wie neu eingeschaltet
            repaint();
        }
        static const juce::uint8* glyph (juce::juce_wchar c) { return Korg::PixelFont::glyph (c); }
        // Zeichnen mit der Maus: Punkte der vier Zeichen oben an/aus
        bool editable = false;
        std::function<void (const std::array<juce::uint8, 32>&)> onGlyphsEdited;
        void mouseDown (const juce::MouseEvent& e) override { paintAt (e.position, true); }
        void mouseDrag (const juce::MouseEvent& e) override { paintAt (e.position, false); }
        void paintAt (juce::Point<float> pos, bool start)
        {
            if (! editable || pitch <= 0) return;
            float x0 = lcdArea.getX() + pitch * 1.5f, y0 = lcdArea.getY() + pitch * 1.5f;
            int col = (int) std::floor ((pos.x - x0) / (pitch * 6.0f)), px = (int) std::floor ((pos.x - x0 - (float) col * pitch * 6.0f) / pitch);
            int py = (int) std::floor ((pos.y - y0) / pitch);
            if (col < 0 || col > 3 || px < 0 || px > 4 || py < 0 || py > 7) return;
            auto& row = screen.glyphs[(size_t) (col * 8 + py)];
            juce::uint8 bit = (juce::uint8) (1 << (4 - px));
            if (start) drawOn = (row & bit) == 0;
            row = drawOn ? (juce::uint8) (row | bit) : (juce::uint8) (row & ~bit);
            if (tick < 2) tick = 2;
            repaint();
            if (onGlyphsEdited) onGlyphsEdited (screen.glyphs);
        }
        void paint (juce::Graphics& g) override
        {
            // Raster: Punktabstand p; Zelle 5 x 8 Punkte, 1 p zwischen Zellen, 1,5 p zwischen den Zeilen, 1,5 p Rand
            auto r = getLocalBounds().toFloat();
            float p = juce::jmin ((r.getWidth() - 60.0f) / 50.0f, (r.getHeight() - 60.0f) / 20.5f);
            float dot = p * 0.86f;
            auto lcd = r.withSizeKeepingCentre (p * 50.0f, p * 20.5f);
            lcdArea = lcd; pitch = p;
            auto bezel = lcd.expanded (12.0f);
            g.setColour (juce::Colour (0xff141414)); g.fillRoundedRectangle (bezel, 10.0f);
            g.setColour (editable ? Theme::red.withAlpha (0.7f) : juce::Colours::white.withAlpha (0.10f)); g.drawRoundedRectangle (bezel, 10.0f, editable ? 1.5f : 1.0f);
            juce::ColourGradient bg (juce::Colour (0xffffa246), lcd.getCentreX(), lcd.getCentreY(), juce::Colour (0xffd8651a), lcd.getX(), lcd.getY(), true);
            g.setGradientFill (bg); g.fillRoundedRectangle (lcd, 4.0f);
            const bool on = tick >= 2 || editable;
            auto line2 = currentFrame();
            for (int row = 0; row < 2; ++row)
                for (int col = 0; col < 8; ++col)
                {
                    float x = lcd.getX() + p * 1.5f + (float) col * p * 6.0f;
                    float y = lcd.getY() + p * 1.5f + (float) row * p * 9.5f;
                    const juce::uint8* bits = nullptr;
                    if (on && row == 0 && col < 4) bits = screen.glyphs.data() + col * 8;
                    else if (on && row == 1 && col < 6 && col < line2.length())
                    {
                        auto c = line2[col];
                        bits = (c >= 0x0a && c <= 0x0d) ? screen.glyphs.data() + (c - 0x0a) * 8 : glyph (c);
                    }
                    for (int yy = 0; yy < 8; ++yy)
                        for (int xx = 0; xx < 5; ++xx)
                        {
                            bool lit = bits != nullptr && ((bits[yy] >> (4 - xx)) & 1);
                            g.setColour (lit ? juce::Colour (0xff2a1004) : juce::Colour (editable && row == 0 && col < 4 ? 0x40000000 : 0x22000000));
                            g.fillRect (x + (float) xx * p, y + (float) yy * p, dot, dot);
                        }
                }
            g.setColour (Theme::dim); g.setFont (juce::FontOptions (11.0f));
            g.drawText (editable ? juce::String::fromUTF8 ("Oben auf die Punkte klicken oder ziehen, um zu zeichnen")
                                 : juce::String::fromUTF8 ("Nachbau des Displays beim Einschalten · oben deine Zeichen, unten Lauftext oder Animation"),
                        r.withTop (bezel.getBottom() + 4.0f), juce::Justification::centredTop);
        }
        void setTick (int t) { tick = t; repaint(); }       // Tests / Bilder
        Korg::BootName::Screen screen;
        int tick = 2;
        bool drawOn = true;
        juce::Rectangle<float> lcdArea;
        float pitch = 0;
    };

    void buildBoot()
    {
        auto& c = card (de ("Eigener Startbildschirm"),
                        de ("Oben eigene Zeichen statt „KORG“, unten dein Name statt „ELECTRIBE SX“ oder eine Animation. Geändert werden nur diese Stellen in der Update-Datei, sonst nichts."), tabBoot);
        esxBootCard = &c;
        bootFileBtn.setButtonText (de ("Datei wählen …"));
        bootFileBtn.onClick = [this] { chooseFile (isSd() ? de ("ESX-1 SD Firmware wählen (ESX0103N.BSS)") : de ("ESX-1 Firmware wählen (ESX_V102.zip oder ESX0102N.BSS)"), "*.zip;*.BSS;*.bss", [this] (juce::File f) { loadBootFile (f); }); };
        bootArchiveBtn.setButtonText (de ("Aus dem Archiv"));
        bootArchiveBtn.onClick = [this] { loadBootFromArchive(); };
        auto* fileRow = buttonRow ({ &bootFileBtn, &bootArchiveBtn });
        fileRow->setSize (300, 32);
        bootFileRow = c.add (de ("Firmware"), de ("Die KORG-Firmware 1.02 – am einfachsten im Reiter „Firmware laden“ holen."), fileRow, 300);
        bootName.setInputRestrictions (Korg::BootName::maxLen, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_.!?#&+*/:=()'");
        bootName.setTextToShowWhenEmpty ("OSTLERTEKKER", Theme::dim);
        bootName.onTextChange = [this] { bootMessage.clear(); refreshBoot(); };
        bootName.setSize (240, 30);
        // Zeile 2: Lauftext oder Animation
        bottomMode.addItem (de ("Lauftext mit deinem Namen"), 1);
        { int id = 2; for (auto& pr : Korg::BootName::animPresets()) bottomMode.addItem (de ("Animation: ") + pr.name, id++); }
        bottomMode.setSelectedId (1, juce::dontSendNotification);
        bottomMode.onChange = [this] { bootMessage.clear(); refreshBoot(); relayout(); };
        bottomMode.setSize (300, 30);
        c.add (de ("Unten"), de ("Läuft alle 0,3 s weiter – dein Name als Lauftext oder eine Animation."), &bottomMode, 300);
        bootNameRow = c.add (de ("Dein Name"), de ("Bis zu 12 Zeichen: Buchstaben, Zahlen, Leerzeichen und - _ . ! ? # & + * / : = ( ) '"), &bootName, 240);
        // Zeile 1: statt KORG
        topMode.addItem (de ("So lassen, wie es in der Datei ist"), 1);
        { int id = 2; for (auto& pr : Korg::BootName::topPresets()) topMode.addItem (de ("Vorlage: ") + pr.name, id++); }
        topMode.addItem (de ("Eigener Text (4 Zeichen)"), 100);
        topMode.addItem (de ("Selbst zeichnen"), 101);
        topMode.setSelectedId (1, juce::dontSendNotification);
        topMode.onChange = [this]
        {
            if (topMode.getSelectedId() == 101) drawnGlyphs = composeScreen().glyphs;     // vom aktuellen Bild aus weiterzeichnen
            bootMessage.clear(); refreshBoot(); relayout();
        };
        topMode.setSize (300, 30);
        topRow = c.add (de ("Oben (statt KORG)"), de ("Vier Zeichen zu je 5 × 8 Punkten – Buchstaben, Symbole oder ein kleines Pixelbild."), &topMode, 300);
        topText.setInputRestrictions (4, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_.!?#&+*/:=()'<>@$%");
        topText.setTextToShowWhenEmpty ("BWK!", Theme::dim);
        topText.onTextChange = [this] { bootMessage.clear(); refreshBoot(); };
        topBold.setButtonText (de ("Fett"));
        topBold.setToggleState (true, juce::dontSendNotification);
        topBold.onClick = [this] { refreshBoot(); };
        auto* tr = buttonRow ({ &topText, &topBold });
        tr->setSize (300, 32);
        topTextRow = c.add (de ("Dein Text oben"), de ("Bis zu 4 Zeichen, auch Zeichen wie ! ? # & + * < > @ $ %"), tr, 300);
        lcdPreview.onGlyphsEdited = [this] (const std::array<juce::uint8, 32>& g) { drawnGlyphs = g; bootMessage.clear(); refreshBoot(); };
        c.addCustom (&lcdPreview, 200);
        auto* go = button ("Update-Dateien erstellen …", [this]
        {
            chooseFile (isSd() ? de ("Ordner wählen – am besten direkt deine SD-Karte") : de ("Ordner wählen – am besten direkt deine SmartMedia-Karte"), {}, [this] (juce::File d) { writeBootFilesAsk (d); }, true);
        }, true);
        bootGo = go;
        c.addCustom (buttonRow ({ go }), 52);
        Ui::caption (bootStatus, 12.5f, Theme::chrome);
        bootStatus.setJustificationType (juce::Justification::topLeft);
        c.addCustom (&bootStatus, 46);
        esxStepsCard = &factCard (de ("So kommt der Name aufs Gerät"), {}, bootSteps, tabBoot);
        buildSplash();
    }
    bool isSd() const { return device().id == "esx1_sd"; }
    // Startbildschirm aus den Einstellungen zusammensetzen
    Korg::BootName::Screen composeScreen() const
    {
        using namespace Korg::BootName;
        const int b = bottomMode.getSelectedId();
        if (b > 1)
        {
            auto ps = animPresets();
            auto& pr = ps[(size_t) juce::jlimit (0, (int) ps.size() - 1, b - 2)];
            return Screen::animation (pr.glyphs, pr.lead, pr.loop);
        }
        std::array<juce::uint8, 32> g = bootInfo.ok() && bootSource.getSize() > 0 ? bootInfo.screen.glyphs : korgGlyphs();
        const int t = topMode.getSelectedId();
        if (t >= 2 && t < 100) { auto ps = topPresets(); g = ps[(size_t) juce::jlimit (0, (int) ps.size() - 1, t - 2)].glyphs; }
        else if (t == 100) g = glyphsFromText (topText.getText().isEmpty() ? juce::String ("BWK!") : topText.getText(), topBold.getToggleState());
        else if (t == 101) g = drawnGlyphs;
        auto name = bootName.getText().trim();
        juce::String text = name.isNotEmpty() && checkName (name).isEmpty() ? name
                          : (bootInfo.ok() && bootInfo.current.isNotEmpty() ? bootInfo.current : juce::String ("ELECTRIBE SX"));
        // Datei zeigt gerade eine Animation und es wurde kein Name eingegeben: Animation behalten
        if (name.isEmpty() && bootInfo.ok() && bootSource.getSize() > 0 && bootInfo.current.isEmpty())
        { auto s = bootInfo.screen; s.glyphs = g; return s; }
        return Screen::marquee (text, g);
    }
    bool isElectribe() const { return device().id.startsWith ("electribe2"); }
    void refreshBoot()
    {
        const bool onBoot = current == tabBoot, e2 = isElectribe();
        for (auto* c : { esxBootCard, esxStepsCard }) if (c) c->setVisible (onBoot && ! e2);
        for (auto* c : { splashCard, splashStepsCard }) if (c) c->setVisible (onBoot && e2);
        if (e2) { refreshSplash(); return; }
        // Datei passt nicht zum gewaehlten Geraet (SmartMedia/SD)?
        bool wrongDevice = bootInfo.ok() && bootInfo.device.isNotEmpty() && bootInfo.device != device().id;
        auto name = bootName.getText().trim();
        const bool anim = bottomMode.getSelectedId() > 1;
        if (bootNameRow) bootNameRow->setVisible (! anim);
        if (topRow) topRow->setVisible (! anim);                       // Animationen bringen ihre eigenen Zeichen mit
        if (topTextRow) topTextRow->setVisible (! anim && topMode.getSelectedId() == 100);
        lcdPreview.editable = ! anim && topMode.getSelectedId() == 101;
        lcdPreview.setScreen (composeScreen());
        bootArchiveBtn.setEnabled (! Korg::archive (device()).empty());
        auto hint = isSd() ? de ("Die Systemdatei ESX0103N.BSS der ESX-1 SD (01.03.01).")
                           : de ("Die KORG-Firmware 1.02 – am einfachsten im Reiter „Firmware laden“ holen.");
        if (bootFileRow != nullptr)
            bootFileRow->descLabel.setText (bootSource.getSize() == 0 ? hint
                                            : bootInfo.ok() ? bootSourceName + Korg::u8 ("  ·  ") + bootInfo.label + de ("  ·  Lauftext jetzt: „") + bootInfo.current + Korg::u8 ("“")
                                                            : bootSourceName + Korg::u8 ("  ·  ") + bootInfo.error, juce::dontSendNotification);
        auto nameErr = (anim || name.isEmpty()) ? juce::String() : Korg::BootName::checkName (name);
        bool changes = anim || name.isNotEmpty() || topMode.getSelectedId() != 1;
        bool ready = bootSource.getSize() > 0 && bootInfo.ok() && ! wrongDevice && nameErr.isEmpty() && changes;
        if (bootGo != nullptr) bootGo->setEnabled (ready);
        if (bootMessage.isNotEmpty()) bootStatus.setText (bootMessage, juce::dontSendNotification);
        else bootStatus.setText (bootSource.getSize() == 0 ? de ("Erst die Firmware wählen, dann deinen Namen eingeben.")
                                 : ! bootInfo.ok() ? bootInfo.error
                                 : wrongDevice ? (bootInfo.device == "esx1_sd" ? de ("Diese Datei ist für die ESX-1 SD – oben das richtige Gerät wählen.")
                                                                                : de ("Diese Datei ist für die ESX-1 mit SmartMedia – oben das richtige Gerät wählen."))
                                 : ! changes ? de ("Jetzt deinen Namen eingeben, oben eine Vorlage wählen oder unten eine Animation.")
                                 : nameErr.isNotEmpty() ? nameErr
                                 : isSd() ? de ("Bereit. Es wird ESX0103N.BSS mit deinem Startbildschirm erstellt.")
                                          : de ("Bereit. Es werden die drei Update-Dateien erstellt – nur ESX0102N.BSS bekommt deinen Startbildschirm."), juce::dontSendNotification);
        if (isSd())
            bootSteps.setItems ({
                { de ("1. Daten sichern"), de ("Patterns, Songs und Samples sichern (Reiter „Sichern“). Beim Update nie den Strom trennen."), {}, {}, Korg::Status::verifiedOfficial, false },
                { de ("2. Datei auf die Karte"), de ("SD-Karte (FAT16/FAT32). ESX0103N.BSS mit deinem Namen direkt ins Hauptverzeichnis – nur eine .BSS-Datei, keine .BFS-Datei auf die Karte."), {}, {}, Korg::Status::verifiedCommunity, false },
                { de ("3. Update starten"), de ("PATTERN und STEP EDIT gedrückt halten und einschalten („ND VerUp“). Warten, bis „Turn OFF / Please“ erscheint, dann aus- und wieder einschalten."),
                  {}, de ("Newtribe-SX (Community)"), Korg::Status::verifiedCommunity, true },
                { de ("Zurück zum Original"), de ("Genauso mit der unveränderten ESX0103N.BSS."), {}, {}, Korg::Status::verifiedCommunity, false },
                { de ("Hinweis"), de ("Für die ESX-1 SD gibt es kein offizielles Update von KORG – der Ablauf stammt aus der Community. Die Datei wird vor dem Speichern gegengeprüft. Auf einer echten ESX-1 SD noch nicht ausprobiert."), {}, {}, Korg::Status::experimental, true } });
        else
            bootSteps.setItems ({
                { de ("1. Daten sichern"), de ("Patterns und Songs sichern (Reiter „Sichern“). Beim Update nie den Strom trennen."), {}, {}, Korg::Status::verifiedOfficial, false },
                { de ("2. Dateien auf die Karte"), de ("Eine leere, in der ESX-1 formatierte SmartMedia-Karte. ESX0101F.BFS, ESX0102N.BSS (mit deinem Namen) und ESX0102D.BDS direkt ins Hauptverzeichnis, nicht in einen Ordner."), {}, {}, Korg::Status::verifiedOfficial, false },
                { de ("3. Update starten"), de ("ESX-1 ausschalten, Lautstärke ganz runter, Karte rein. [Cursor hoch] und [Cursor runter] gedrückt halten und einschalten. Bei „SysVerUp…Sure?“ die blinkende START/PAUSE-Taste drücken. Die 16 Step-Tasten zeigen den Fortschritt, danach neu starten."), {}, {}, Korg::Status::verifiedOfficial, false },
                { de ("Zurück zum Original"), de ("Genauso mit den unveränderten Dateien aus ESX_V102.zip."), {}, {}, Korg::Status::verifiedOfficial, false },
                { de ("Hinweis"), de ("Die Datei wird vor dem Speichern gegengeprüft (Prüfsumme wie vom Gerät verlangt, nur der Lauftext geändert). Auf einer echten ESX-1 wurde der eigene Name noch nicht ausprobiert."), {}, {}, Korg::Status::experimental, true } });
    }

    // ------------------------------------------------ Startbild electribe / electribe sampler
    // Nachbau des 128 x 64 Displays: einschalten, Startbild erscheint, bleibt kurz stehen
    struct SplashPreview : juce::Component, private juce::Timer
    {
        SplashPreview() { startTimer (100); }
        ~SplashPreview() override { stopTimer(); }
        void setImage (const juce::Image& i) { img = i; tick = 6; repaint(); }
        bool showing() const { return tick >= 5 && img.isValid(); }
        void timerCallback() override { if (! isShowing()) return; if (++tick >= 45) tick = 0; repaint(); }
        void setTick (int t) { tick = t; repaint(); }
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat();
            float p = juce::jmin ((r.getWidth() - 60.0f) / 132.0f, (r.getHeight() - 50.0f) / 68.0f);
            auto lcd = r.withSizeKeepingCentre (p * 132.0f, p * 68.0f).withY (r.getY() + 10.0f);
            auto bezel = lcd.expanded (12.0f);
            g.setColour (juce::Colour (0xff141414)); g.fillRoundedRectangle (bezel, 10.0f);
            g.setColour (juce::Colours::white.withAlpha (0.10f)); g.drawRoundedRectangle (bezel, 10.0f, 1.0f);
            float light = tick < 2 ? 0.0f : juce::jmin (1.0f, (float) (tick - 1) / 3.0f);   // Hintergrundlicht geht an
            g.setColour (juce::Colour (0xff1d2126).interpolatedWith (juce::Colour (0xffc9d6dc), light));
            g.fillRoundedRectangle (lcd, 4.0f);
            if (showing())
            {
                for (int y = 0; y < Korg::Splash::H; ++y)
                    for (int x = 0; x < Korg::Splash::W; ++x)
                        if (img.getPixelAt (x, y).getPerceivedBrightness() < 0.5f)
                        {
                            g.setColour (juce::Colour (0xff16202a));
                            g.fillRect (lcd.getX() + p * (2.0f + (float) x), lcd.getY() + p * (2.0f + (float) y), p * 0.92f, p * 0.92f);
                        }
            }
            g.setColour (Theme::dim); g.setFont (juce::FontOptions (11.0f));
            g.drawText (juce::String::fromUTF8 ("Nachbau des Displays beim Einschalten (128 × 64 Punkte)"), r.withTop (bezel.getBottom() + 4.0f), juce::Justification::centredTop);
        }
        juce::Image img;
        int tick = 6;
    };

    void buildSplash()
    {
        auto& c = card (de ("Eigenes Startbild"),
                        de ("Statt „electribe – MUSIC PRODUCTION STATION“ zeigt dein Gerät beim Einschalten deinen Namen oder dein eigenes Bild. Geändert wird nur das Startbild in der Update-Datei."), tabBoot);
        splashCard = &c;
        splashFileBtn.setButtonText (de ("Datei wählen …"));
        splashFileBtn.onClick = [this] { chooseFile (de ("electribe Firmware 2.02 wählen (ZIP oder SYSTEM.VSB)"), "*.zip;*.VSB;*.vsb", [this] (juce::File f) { loadSplashFile (f); }); };
        splashArchiveBtn.setButtonText (de ("Aus dem Archiv"));
        splashArchiveBtn.onClick = [this] { loadSplashFromArchive(); };
        auto* fileRow = buttonRow ({ &splashFileBtn, &splashArchiveBtn });
        fileRow->setSize (300, 32);
        splashFileRow = c.add (de ("Firmware"), de ("Die KORG-Firmware 2.02 – am einfachsten im Reiter „Firmware laden“ holen."), fileRow, 300);
        splashName.setInputRestrictions (16);
        splashName.setTextToShowWhenEmpty ("OSTLERTEKKER", Theme::dim);
        splashName.onTextChange = [this] { splashMessage.clear(); splashPicture = {}; refreshSplash(); };
        splashName.setSize (240, 30);
        c.add (de ("Dein Name"), de ("Groß in der Mitte, bis zu 16 Zeichen – die Schrift wird automatisch so groß wie möglich."), &splashName, 240);
        splashSub.setInputRestrictions (21, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_.!?#&+*/:=()'");
        splashSub.setTextToShowWhenEmpty ("HARDTEKK", Theme::dim);
        splashSub.onTextChange = [this] { splashMessage.clear(); refreshSplash(); };
        splashSub.setSize (240, 30);
        c.add (de ("Kleine Zeile darunter"), de ("Optional, bis zu 21 Zeichen – wie „MUSIC PRODUCTION STATION“ im Original."), &splashSub, 240);
        splashImageBtn.setButtonText (de ("Eigenes Bild …"));
        splashImageBtn.onClick = [this] { chooseFile (de ("Bild wählen (wird auf 128 × 64 schwarz/weiß gebracht)"), "*.png;*.jpg;*.jpeg;*.bmp;*.gif", [this] (juce::File f) { setSplashPicture (f); }); };
        splashInvert.setButtonText (de ("Umkehren"));
        splashInvert.onClick = [this] { if (splashPictureSource.isValid()) splashPicture = Korg::Splash::fromPicture (splashPictureSource, splashInvert.getToggleState()); refreshSplash(); };
        auto* imgRow = buttonRow ({ &splashImageBtn, &splashInvert });
        imgRow->setSize (300, 32);
        c.add (de ("Oder ein Bild"), de ("PNG oder JPG, am besten 128 × 64 und schwarz/weiß. Ersetzt Name und Zeile."), imgRow, 300);
        c.addCustom (&splashPreview, 250);
        auto* go = button ("Update-Datei erstellen …", [this]
        {
            chooseFile (de ("Speicherkarte (oder einen Ordner) wählen"), {}, [this] (juce::File d) { writeSplashAsk (d); }, true);
        }, true);
        splashGo = go;
        c.addCustom (buttonRow ({ go }), 52);
        Ui::caption (splashStatus, 12.5f, Theme::chrome);
        splashStatus.setJustificationType (juce::Justification::topLeft);
        c.addCustom (&splashStatus, 46);
        splashStepsCard = &factCard (de ("So kommt das Bild aufs Gerät"), de ("Nach der offiziellen KORG-Anleitung zum Update 2.02."), splashSteps, tabBoot);
    }
    juce::Image currentSplashImage() const
    {
        if (splashPicture.isValid()) return splashPicture;
        auto name = splashName.getText().trim();
        if (name.isNotEmpty()) return Korg::Splash::render (name, splashSub.getText());
        if (splashInfo.ok() && splashInfo.image.isValid()) return splashInfo.image;
        return Korg::Splash::render ("electribe", "MUSIC PRODUCTION STATION");
    }
    void refreshSplash()
    {
        auto model = device().id == "electribe2_sampler" ? juce::String ("electribe sampler") : juce::String ("electribe");
        bool wrongDevice = splashInfo.ok() && splashInfo.device != device().id;
        splashPreview.setImage (currentSplashImage());
        splashArchiveBtn.setEnabled (! Korg::archive (device()).empty());
        if (splashFileRow != nullptr)
            splashFileRow->descLabel.setText (splashSource.getSize() == 0 ? de ("Die KORG-Firmware 2.02 – am einfachsten im Reiter „Firmware laden“ holen.")
                                              : splashInfo.ok() ? splashSourceName + Korg::u8 ("  ·  ") + splashInfo.label
                                                                : splashSourceName + Korg::u8 ("  ·  ") + splashInfo.error, juce::dontSendNotification);
        bool hasContent = splashPicture.isValid() || splashName.getText().trim().isNotEmpty();
        bool ready = splashSource.getSize() > 0 && splashInfo.ok() && ! wrongDevice && hasContent;
        if (splashGo != nullptr) splashGo->setEnabled (ready);
        splashInvert.setEnabled (splashPictureSource.isValid());
        if (splashMessage.isNotEmpty()) splashStatus.setText (splashMessage, juce::dontSendNotification);
        else splashStatus.setText (splashSource.getSize() == 0 ? de ("Erst die Firmware wählen, dann Namen eingeben oder ein Bild wählen.")
                                   : ! splashInfo.ok() ? splashInfo.error
                                   : wrongDevice ? (splashInfo.device == "electribe2_sampler" ? de ("Diese Datei ist für den electribe sampler – oben das richtige Gerät wählen.")
                                                                                              : de ("Diese Datei ist für den electribe (Synth) – oben das richtige Gerät wählen."))
                                   : ! hasContent ? de ("Jetzt deinen Namen eingeben oder ein Bild wählen.")
                                   : de ("Bereit. Die Datei landet auf der Karte unter KORG/") + model + de ("/System/SYSTEM.VSB."), juce::dontSendNotification);
        splashSteps.setItems ({
            { de ("1. Daten sichern"), de ("Patterns und Samples sichern (Reiter „Sichern“). Neue Batterien oder Netzteil KA350 verwenden – beim Update nie ausschalten."), {}, {}, Korg::Status::verifiedOfficial, false },
            { de ("2. Vorher auf 2.02"), de ("Das Gerät sollte schon Version 2.02 haben (ältere erst normal mit KORG updaten)."), {}, {}, Korg::Status::verifiedOfficial, false },
            { de ("3. Datei auf die Karte"), de ("Karte im ") + model + de (" formatieren. Hier „Update-Datei erstellen“ und die Karte wählen – SYSTEM.VSB landet in KORG/") + model + de ("/System."), {}, {}, Korg::Status::verifiedOfficial, false },
            { de ("4. Update starten"), de ("Karte bei ausgeschaltetem Gerät einstecken, einschalten. DATA UTILITY → „SOFTWARE UPDATE“, Menu/Enter (alte und neue Version werden gezeigt), Menu/Enter, Rückfrage mit Menu/Enter bestätigen. Danach Power-Knopf lange drücken."),
              {}, de ("KORG Release Note 2.02"), Korg::Status::verifiedOfficial, false },
            { de ("Zurück zum Original"), de ("Genauso mit der unveränderten SYSTEM.VSB aus dem KORG-ZIP."), {}, {}, Korg::Status::verifiedOfficial, false },
            { de ("Hinweis"), de ("Nur das Startbild wird geändert, alles andere bleibt Byte für Byte gleich (wird vor dem Speichern gegengeprüft). Auf einem echten electribe noch nicht ausprobiert – die Community (Hacktribe) spielt geänderte Firmware auf genau diesem Weg ein."), {}, {}, Korg::Status::experimental, true } });
    }
    juce::File archiveSplashItem() const
    {
        for (auto& it : Korg::archive (device()))
        {
            juce::String err; auto m = Korg::Splash::load (it.file, err);
            if (err.isEmpty()) { auto i = Korg::Splash::inspect (m); if (i.ok() && i.device == device().id) return it.file; }
        }
        return {};
    }
public:
    juce::String loadSplashFile (const juce::File& f)
    {
        juce::String err;
        auto m = Korg::Splash::load (f, err);
        splashMessage.clear();
        splashSource = m; splashSourceFile = f; splashSourceName = f.getFileName();
        splashInfo = err.isEmpty() ? Korg::Splash::inspect (m) : Korg::Splash::Info { err };
        if (! splashInfo.ok()) splashSource.reset();
        refreshSplash(); relayout();
        return splashInfo.error;
    }
    juce::String loadSplashFromArchive()
    {
        auto f = archiveSplashItem();
        if (! f.existsAsFile()) { splashMessage = de ("Im Archiv ist noch keine passende Firmware 2.02. Im Reiter „Firmware laden“ holen."); refreshSplash(); return splashMessage; }
        return loadSplashFile (f);
    }
    void setSplashText (const juce::String& name, const juce::String& sub)
    {
        splashName.setText (name, juce::dontSendNotification); splashSub.setText (sub, juce::dontSendNotification);
        splashPicture = {}; splashPictureSource = {}; splashMessage.clear(); refreshSplash();
    }
    juce::String setSplashPicture (const juce::File& f)
    {
        auto pic = juce::ImageFileFormat::loadFrom (f);
        if (! pic.isValid()) { splashMessage = de ("Bild kann nicht gelesen werden"); refreshSplash(); return splashMessage; }
        splashPictureSource = pic;
        splashPicture = Korg::Splash::fromPicture (pic, splashInvert.getToggleState());
        splashMessage.clear(); refreshSplash();
        return {};
    }
    juce::String splashStatusText() const { return splashStatus.getText(); }
    juce::Image splashSnapshot (int tick) { splashPreview.setTick (tick); return splashPreview.createComponentSnapshot (splashPreview.getLocalBounds()); }
    // Schreibt KORG/<Geraet>/System/SYSTEM.VSB unter den gewaehlten Ordner. Leer = erfolgreich.
    juce::String writeSplash (const juce::File& card)
    {
        juce::String err;
        if (splashInfo.ok() && splashInfo.device != device().id) err = de ("Datei passt nicht zum gewählten Gerät");
        auto out = err.isEmpty() ? Korg::Splash::apply (splashSource, currentSplashImage(), err) : juce::MemoryBlock();
        if (err.isNotEmpty()) { splashMessage = err; refreshSplash(); return err; }
        if (! card.isDirectory()) { splashMessage = de ("Ordner nicht gefunden"); refreshSplash(); return splashMessage; }
        auto dir = card.getChildFile ("KORG").getChildFile (splashInfo.folder).getChildFile ("System");
        if (! dir.createDirectory()) { splashMessage = de ("Ordner kann nicht angelegt werden (Karte schreibgeschützt?)"); refreshSplash(); return splashMessage; }
        auto target = dir.getChildFile ("SYSTEM.VSB"), tmp = dir.getChildFile ("SYSTEM.VSB.tmp");
        if (! tmp.replaceWithData (out.getData(), out.getSize()) || ! tmp.moveFileTo (target))
        { tmp.deleteFile(); splashMessage = de ("Speichern nicht möglich (Karte schreibgeschützt?)"); refreshSplash(); return splashMessage; }
        Korg::log ("Startbild: " + device().id + " -> " + target.getFullPathName());
        splashMessage = Korg::u8 ("✓  ") + de ("Fertig: KORG/") + splashInfo.folder + de ("/System/SYSTEM.VSB in „") + card.getFileName() + de ("“. Jetzt am Gerät „SOFTWARE UPDATE“ ausführen.");
        refreshSplash();
        return {};
    }
private:
    void writeSplashAsk (const juce::File& card)
    {
        auto target = card.getChildFile ("KORG").getChildFile (splashInfo.folder).getChildFile ("System").getChildFile ("SYSTEM.VSB");
        if (target.exists()) confirm (de ("Datei ersetzen?"), de ("Auf der Karte liegt schon eine SYSTEM.VSB. Ersetzen?"), [this, card] { writeSplash (card); });
        else writeSplash (card);
    }
    Ui::Card *esxBootCard = nullptr, *esxStepsCard = nullptr, *splashCard = nullptr, *splashStepsCard = nullptr;
    juce::TextEditor splashName, splashSub;
    juce::TextButton splashFileBtn, splashArchiveBtn, splashImageBtn, *splashGo = nullptr;
    juce::ToggleButton splashInvert;
    Ui::Row* splashFileRow = nullptr;
    SplashPreview splashPreview;
    juce::Label splashStatus;
    KorgUi::FactList splashSteps;
    juce::MemoryBlock splashSource;
    juce::File splashSourceFile;
    juce::String splashSourceName, splashMessage;
    Korg::Splash::Info splashInfo;
    juce::Image splashPicture, splashPictureSource;

    // neueste Datei aus dem eigenen Archiv, die eine ESX-1-Systemdatei enthaelt
    juce::File archiveBootItem() const
    {
        juce::File best; juce::String bestVer;
        for (auto& it : Korg::archive (device()))
        {
            juce::String err; auto m = Korg::BootName::load (it.file, err);
            if (err.isEmpty() && Korg::BootName::inspect (m).ok() && (best == juce::File() || Korg::compareVersions (it.version, bestVer) > 0)) { best = it.file; bestVer = it.version; }
        }
        return best;
    }
public:
    juce::String loadBootFile (const juce::File& f)
    {
        juce::String err, inner;
        auto m = Korg::BootName::load (f, err, &inner);
        bootMessage.clear();
        bootSource = m; bootSourceFile = f; bootSourceName = inner;
        bootInfo = err.isEmpty() ? Korg::BootName::inspect (m, inner) : Korg::BootName::Info { err };
        if (! bootInfo.ok()) bootSource.reset();
        refreshBoot(); relayout();
        return bootInfo.error;
    }
    juce::String loadBootFromArchive()
    {
        auto f = archiveBootItem();
        if (! f.existsAsFile()) { bootMessage = de ("Im Archiv ist noch keine ESX-1-Firmware. Im Reiter „Firmware laden“ holen."); refreshBoot(); return bootMessage; }
        return loadBootFile (f);
    }
    void setBootName (const juce::String& n) { bootName.setText (n, juce::dontSendNotification); bootMessage.clear(); refreshBoot(); }
    // Tests / Schnellwahl: Vorlage oben (0 = so lassen, 1.. = Vorlagen, 100 = Text, 101 = zeichnen) und unten (0 = Lauftext, 1.. = Animation)
    void setBootTop (int id, const juce::String& text = {}) { topText.setText (text, juce::dontSendNotification); topMode.setSelectedId (id == 0 ? 1 : (id >= 100 ? id : id + 1), juce::sendNotificationSync); }
    void setBootBottom (int anim) { bottomMode.setSelectedId (anim + 1, juce::sendNotificationSync); }
    Korg::BootName::Screen bootScreen() const { return composeScreen(); }
    juce::String bootStatusText() const { return bootStatus.getText(); }
    juce::String lcdFrame() const { return lcdPreview.currentFrame(); }
    // Bild des Displays in einem bestimmten Schritt (Tests, Vorschau)
    juce::Image lcdSnapshot (int tick) { lcdPreview.setTick (tick); return lcdPreview.createComponentSnapshot (lcdPreview.getLocalBounds()); }
    // Schreibt die Update-Dateien in einen Ordner. Leer = erfolgreich, sonst Grund.
    juce::String writeBootFiles (const juce::File& folder)
    {
        juce::String err;
        if (bootInfo.ok() && bootInfo.device.isNotEmpty() && bootInfo.device != device().id) err = de ("Datei passt nicht zum gewählten Gerät");
        auto nm = bootName.getText().trim();
        if (err.isEmpty() && bottomMode.getSelectedId() == 1 && nm.isNotEmpty()) err = Korg::BootName::checkName (nm);
        auto out = err.isEmpty() ? Korg::BootName::applyScreen (bootSource, composeScreen(), err, bootSourceName) : juce::MemoryBlock();
        if (err.isNotEmpty()) { bootMessage = err; refreshBoot(); return err; }
        if (! folder.isDirectory()) { bootMessage = de ("Ordner nicht gefunden"); refreshBoot(); return bootMessage; }
        auto writeFile = [] (const juce::File& target, const void* data, size_t size) -> bool
        {
            auto tmp = target.getSiblingFile (target.getFileName() + ".tmp");
            if (! tmp.replaceWithData (data, size)) { tmp.deleteFile(); return false; }
            target.setReadOnly (false);
            return tmp.moveFileTo (target);
        };
        auto bssName = bootInfo.fileName.isNotEmpty() ? bootInfo.fileName : juce::String ("ESX0102N.BSS");
        if (! writeFile (folder.getChildFile (bssName), out.getData(), out.getSize())) { bootMessage = de ("Speichern nicht möglich (Karte schreibgeschützt?)"); refreshBoot(); return bootMessage; }
        juce::StringArray written { bssName };
        // die beiden anderen Dateien unveraendert aus der KORG-ZIP dazulegen
        if (bootSourceFile.hasFileExtension ("zip"))
        {
            juce::ZipFile zip (bootSourceFile);
            for (int i = 0; i < zip.getNumEntries(); ++i)
            {
                auto* e = zip.getEntry (i);
                auto n = e->filename.fromLastOccurrenceOf ("/", false, false);
                bool want = n.startsWithIgnoreCase ("ESX") && (n.endsWithIgnoreCase (".BFS") || n.endsWithIgnoreCase (".BDS")) && e->uncompressedSize < 8 * 1024 * 1024;
                if (! want || ! Korg::isSafeArchivePath (n)) continue;
                std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (i));
                juce::MemoryBlock m;
                if (in == nullptr || in->readIntoMemoryBlock (m) != (size_t) e->uncompressedSize || ! writeFile (folder.getChildFile (n), m.getData(), m.getSize()))
                { bootMessage = de ("Konnte ") + n + de (" nicht schreiben"); refreshBoot(); return bootMessage; }
                written.add (n);
            }
        }
        Korg::log ("Boot-Name: " + bootName.getText().trim() + " -> " + folder.getFullPathName());
        bootMessage = Korg::u8 ("✓  ") + de ("Fertig: ") + written.joinIntoString (", ") + de (" in „") + folder.getFileName() + Korg::u8 ("“.")
                      + (written.size() < 3 ? de (" Die anderen beiden Dateien (BFS, BDS) aus ESX_V102.zip dazulegen.") : juce::String());
        refreshBoot();
        return {};
    }
private:
    void writeBootFilesAsk (const juce::File& folder)
    {
        bool exists = folder.getChildFile ("ESX0102N.BSS").exists() || folder.getChildFile ("ESX0103N.BSS").exists()
                   || folder.getChildFile ("ESX0101F.BFS").exists() || folder.getChildFile ("ESX0102D.BDS").exists();
        if (exists) confirm (de ("Dateien ersetzen?"), de ("In diesem Ordner liegen schon Update-Dateien der ESX-1. Ersetzen?"), [this, folder] { writeBootFiles (folder); });
        else writeBootFiles (folder);
    }
    juce::TextEditor bootName, topText;
    juce::ComboBox topMode, bottomMode;
    juce::ToggleButton topBold;
    Ui::Row *bootNameRow = nullptr, *topRow = nullptr, *topTextRow = nullptr;
    std::array<juce::uint8, 32> drawnGlyphs = Korg::BootName::korgGlyphs();
    juce::TextButton bootFileBtn, bootArchiveBtn, *bootGo = nullptr;
    Ui::Row* bootFileRow = nullptr;
    LcdPreview lcdPreview;
    juce::Label bootStatus;
    KorgUi::FactList bootSteps;
    juce::MemoryBlock bootSource;
    juce::File bootSourceFile;
    juce::String bootSourceName, bootMessage;
    Korg::BootName::Info bootInfo;

    void buildHelp()
    {
        factCard (de ("Steckbrief"), de ("Belegte Angaben zu deinem Gerät – mit Quelle."), deviceFacts, tabHelp);
        auto& s = card (de ("Anleitungen und Infos"), {}, tabHelp);
        docSearch.setTextToShowWhenEmpty (de ("Suchen, z. B. SD-Karte oder 2.02 …"), Theme::dim);
        docSearch.onTextChange = [this] { refreshDocs(); relayout(); };
        s.addCustom (&docSearch, 30);
        auto* h = holders.add (new FactHolder (docsFacts));
        s.addCustom (h, 40);
        factCards.push_back ({ &s, &docsFacts });
        factCard (de ("Über die Fotos"), {}, creditFacts, tabHelp);
    }
    void refreshDevice()
    {
        auto& d = device();
        std::vector<KorgUi::FactList::Item> it;
        it.push_back ({ "Modell", d.officialName + Korg::u8 ("  ·  ") + d.generation, {}, {}, Korg::Status::verifiedOfficial, false });
        auto ok = [] (const Korg::Fact& f) { return f.status == Korg::Status::verifiedOfficial && f.text.isNotEmpty(); };
        if (ok (d.storage)) it.push_back ({ "Speicherkarte", d.storage.text, d.storage.source, d.storage.sourceTitle, d.storage.status, false });
        for (auto& f : d.identify) if (ok (f)) it.push_back ({ "Erkennen", f.text, f.source, f.sourceTitle, f.status, false });
        for (auto& f : d.limitations) if (ok (f)) it.push_back ({ "Gut zu wissen", f.text, f.source, f.sourceTitle, f.status, false });
        deviceFacts.setItems (it);
        auto inf = KorgPhoto::info (d.id);
        std::vector<KorgUi::FactList::Item> cr;
        for (auto* id : { "esx1_sm", "emx1_sm", "electribe2", "electribe2_sampler" })
        {
            auto i2 = KorgPhoto::info (id);
            juce::String what = juce::String (id) == "electribe2_sampler" ? de ("electribe sampler (aus dem electribe-Foto, nachgefärbt)") : KorgPhoto::shortName (id);
            cr.push_back ({ what, de ("Foto: ") + i2.author + Korg::u8 ("  ·  Lizenz ") + i2.license + de ("  ·  zugeschnitten"), i2.source, "Wikimedia Commons", Korg::Status::verifiedOfficial, false });
        }
        cr.push_back ({ de ("Hinweis"), de ("KORG, electribe und die Modellnamen sind Marken von KORG Inc. Dieses Tool ist unabhängig und kein KORG-Produkt."), {}, {}, Korg::Status::verifiedOfficial, false });
        juce::ignoreUnused (inf);
        creditFacts.setItems (cr);
    }
    void refreshDocs()
    {
        auto q = docSearch.getText().trim().toLowerCase();
        std::vector<KorgUi::FactList::Item> it;
        auto match = [&] (const juce::String& s) { return q.isEmpty() || s.toLowerCase().contains (q); };
        auto& p = device();
        for (auto& d : p.docs) if (d.status == Korg::Status::verifiedOfficial && match (d.title)) it.push_back ({ {}, d.title, d.url, d.url, d.status, false });
        for (auto& f : p.fileFormats) if (f.status == Korg::Status::verifiedOfficial && match (f.text)) it.push_back ({ {}, f.text, f.source, f.sourceTitle, f.status, false });
        for (auto& f : Korg::firmwareFor (p.id))
            if (match (f.version + " " + f.fileName + " " + f.notes))
                it.push_back ({ "Firmware " + f.version, f.fileName + (f.notes.isNotEmpty() ? Korg::u8 ("  ·  ") + f.notes : juce::String()), f.source, de ("KORG Download-Seite"), f.status, false });
        docsFacts.setItems (it);
    }

    void refreshAll()
    {
        refreshHeader(); refreshFirmware(); refreshInstall(); refreshBackup(); refreshAnalysis(); refreshBoot(); refreshDevice(); refreshDocs();
        if (detailsCard != nullptr) detailsCard->setVisible (current == tabAnalysis && details && analysedFile.existsAsFile());
        if (zipCard != nullptr && current != tabAnalysis) zipCard->setVisible (false);
        archiveStatus.setText (lastMessage, juce::dontSendNotification);
        repaint();
    }

    // ------------------------------------------------ Zustand (Geraet + Haken)
    void loadState()
    {
        auto v = juce::JSON::parse (Korg::root().getChildFile ("lab_state.json").loadFileAsString());
        for (int i = 0; i < (int) Korg::profiles().size(); ++i) if (Korg::profiles()[(size_t) i].id == v["device"].toString()) deviceIndex = i;
        if (auto* arr = v["checked"].getArray()) for (auto& x : *arr) checked.add (x.toString());
    }
    void saveState()
    {
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty ("device", device().id);
        juce::Array<juce::var> c; for (auto& s : checked) c.add (s);
        o->setProperty ("checked", c);
        Korg::writeAtomic (Korg::root().getChildFile ("lab_state.json"), juce::JSON::toString (juce::var (o.release())));
    }

    KorgUi::DeviceHeader header;
    HeaderHolder headerHolder;
    std::vector<int> tabIds;
    int current = tabHelp;
    bool details = false;
    std::map<Ui::Card*, int> cardTab;
    std::vector<std::pair<Ui::Card*, KorgUi::FactList*>> factCards;
    juce::OwnedArray<FactHolder> holders;
    juce::OwnedArray<juce::TextButton> buttons;
    juce::OwnedArray<ButtonRow> rows;
    juce::OwnedArray<juce::ToggleButton> checks;
    KorgUi::FactList deviceFacts, installSteps, restoreFacts, docsFacts, creditFacts;
    KorgUi::SimpleList archiveList, backupList, zipList;
    KorgUi::DiffMap diffMap;
    juce::TextEditor reportBox, hexBox, docSearch, zipPreview;
    juce::Label archiveStatus, backupStatus, prepStatus, compareLabel, resultLabel;
    juce::TextButton detailsBtn;
    std::unique_ptr<juce::FileChooser> chooser;
    int deviceIndex = 0;
    juce::StringArray checked;
    juce::File analysedFile;
    Korg::Analysis analysis;
    juce::String compareInfo, lastMessage;
    juce::int64 hexOffset = 0;
    static constexpr juce::int64 hexPage = 4096;
    juce::OwnedArray<FirmwareRow> fwRows;
    juce::OwnedArray<Korg::Download> downloads;
    DownloadPoll poll;
    juce::HyperlinkButton licenseLink;
    Ui::Card *korgCard = nullptr, *zipCard = nullptr, *detailsCard = nullptr;
public:
    juce::String testUrlOverride;          // Tests: lokaler Server statt KORG
    bool testNoAutoOpen = false;
    FirmwareRow& firmwareRow (int i) { return *fwRows[i]; }
    bool anyDownloadRunning() const { for (auto* d : downloads) if (d->getState() == Korg::Download::State::running) return true; return false; }
    void pumpDownloads() { pollDownloads(); }
    juce::StringArray zipNames() const { juce::StringArray n; for (auto& e : Korg::zipEntries (analysedFile)) n.add (e.name); return n; }
    juce::String zipPreviewOf (int i) { zipList.select (i); return zipPreview.getText(); }
    bool detailsShown() const { return detailsCard != nullptr && detailsCard->isVisible(); }

    NanoUi::SegmentBar areas { juce::StringArray { juce::String::fromUTF8 ("Geräte"), "Electribe Manager" } };
    TribeUi::Manager manager;
};
