#pragma once
#include <JuceHeader.h>
#include "Theme.h"
#include "Text.h"
#include "LocalServer.h"
#include "HoloFx.h"

// Videos, GIFs und Links als Hintergrund: Der Launcher schreibt eine kleine HTML-Seite,
// die das Medium bildschirmfuellend zeigt. Die Seite laeuft in der Web-Ansicht des
// Startscreens / Overlays und unter Windows auch als HTML-Hintergrund in FL Studio.
namespace Media
{
    enum class Kind { none, image, video, gif, youtube, vimeo, fx };

    inline bool isUrl (const juce::String& s) { return s.startsWithIgnoreCase ("http://") || s.startsWithIgnoreCase ("https://"); }

    inline juce::String extensionOf (const juce::String& source)
    {
        auto path = isUrl (source) ? source.upToFirstOccurrenceOf ("?", false, false).upToFirstOccurrenceOf ("#", false, false) : source;
        return path.fromLastOccurrenceOf (".", false, false).toLowerCase();
    }

    inline juce::String youtubeId (const juce::String& url)
    {
        if (url.containsIgnoreCase ("youtu.be/"))
            return url.fromFirstOccurrenceOf ("youtu.be/", false, true).upToFirstOccurrenceOf ("?", false, false).upToFirstOccurrenceOf ("&", false, false);
        if (url.containsIgnoreCase ("youtube.com/"))
        {
            if (url.containsIgnoreCase ("v="))
                return url.fromFirstOccurrenceOf ("v=", false, true).upToFirstOccurrenceOf ("&", false, false);
            for (auto marker : { "/shorts/", "/embed/", "/live/" })
                if (url.containsIgnoreCase (marker))
                    return url.fromFirstOccurrenceOf (marker, false, true).upToFirstOccurrenceOf ("?", false, false);
        }
        return {};
    }

    inline juce::String vimeoId (const juce::String& url)
    {
        if (! url.containsIgnoreCase ("vimeo.com/")) return {};
        auto tail = url.fromLastOccurrenceOf ("/", false, false).upToFirstOccurrenceOf ("?", false, false);
        return tail.containsOnly ("0123456789") ? tail : juce::String();
    }

    // giphy.com/gifs/name-ID -> direkter GIF-Link
    inline juce::String resolveLink (const juce::String& source)
    {
        auto s = source.trim();
        if (s.containsIgnoreCase ("giphy.com/gifs/"))
        {
            auto id = s.upToFirstOccurrenceOf ("?", false, false).trimCharactersAtEnd ("/").fromLastOccurrenceOf ("-", false, false);
            if (id.contains ("/")) id = id.fromLastOccurrenceOf ("/", false, false);
            if (id.isNotEmpty()) return "https://media.giphy.com/media/" + id + "/giphy.gif";
        }
        return s;
    }

    inline Kind kindOf (const juce::String& raw)
    {
        if (HoloFx::fromSource (raw.trim()) != HoloFx::Effect::none) return Kind::fx;
        auto source = resolveLink (raw);
        if (source.isEmpty()) return Kind::none;
        if (isUrl (source) && youtubeId (source).isNotEmpty()) return Kind::youtube;
        if (isUrl (source) && vimeoId (source).isNotEmpty()) return Kind::vimeo;
        auto ext = extensionOf (source);
        if (ext == "gif") return Kind::gif;
        if (juce::StringArray { "mp4", "mov", "m4v", "webm", "ogv" }.contains (ext)) return Kind::video;
        if (juce::StringArray { "png", "jpg", "jpeg", "webp", "bmp" }.contains (ext)) return Kind::image;
        return Kind::none;                                  // Webseiten werden nicht unterstuetzt
    }

    inline juce::String supportedLinksText()
    {
        return de ("YouTube, Vimeo, Giphy oder direkte Links auf .mp4 / .webm / .mov / .gif / .png / .jpg");
    }

    inline juce::String kindName (Kind k)
    {
        switch (k)
        {
            case Kind::image:   return "Bild";
            case Kind::video:   return "Video";
            case Kind::gif:     return "GIF";
            case Kind::youtube: return "YouTube";
            case Kind::vimeo:   return "Vimeo";
            case Kind::fx:      return "Spezial-Effekt";
            case Kind::none:
            default:            return "nichts";
        }
    }

    inline juce::String escape (const juce::String& s)
    {
        return s.replace ("&", "&amp;").replace ("<", "&lt;").replace (">", "&gt;").replace ("\"", "&quot;");
    }

    inline juce::String css (juce::Colour c) { return "#" + c.toDisplayString (false); }

    struct Options
    {
        float opacity = 1.0f;
        bool transparentPage = false;     // Overlay: Seite durchsichtig
        juce::Colour background { juce::Colours::black };
        bool logo = false, scanlines = false, vignette = false, glitch = false;
        juce::String subText;             // Text ueber dem Ladebalken
        double progressSeconds = 0.0;     // > 0: Ladebalken
        bool watermark = true;            // dezentes OstlerTekker-Wasserzeichen (immer an)
        bool shade = false;               // leicht abdunkeln, damit das Logo lesbar bleibt
        bool mediaAsLogo = false;         // eigenes Bild/GIF klein in der Mitte (wie das FL-Logo) statt bildfuellend
    };

    inline bool writeLogo (const juce::File& dir)
    {
        auto f = dir.getChildFile ("ostlertekker_logo.png");
        if (f.existsAsFile() && f.getSize() == (juce::int64) BinaryData::logo_pngSize) return true;
        return f.replaceWithData (BinaryData::logo_png, (size_t) BinaryData::logo_pngSize);
    }

    // Kopiert eine lokale Datei neben die HTML-Seite (Web-Ansichten duerfen nur dort lesen)
    inline juce::String localCopy (const juce::File& dir, const juce::File& src)
    {
        auto dest = dir.getChildFile ("medium." + src.getFileExtension().trimCharactersAtStart (".").toLowerCase());
        if (! (dest.existsAsFile() && dest.getSize() == src.getSize() && dest.getLastModificationTime() >= src.getLastModificationTime()))
        {
            for (auto& old : dir.findChildFiles (juce::File::findFiles, false, "medium.*")) old.deleteFile();
            src.copyFileTo (dest);
        }
        return dest.getFileName();
    }

    // Schreibt <dir>/index.html und gibt die Datei zurueck
    inline juce::File writePage (const juce::File& dir, const juce::String& source, const Options& o)
    {
        dir.createDirectory();
        LocalServer::get().start();
        auto kind = kindOf (source);
        juce::String src = resolveLink (source);
        auto fx = HoloFx::fromSource (source.trim());
        if (! isUrl (src) && kind != Kind::none && kind != Kind::fx)
        {
            juce::File f (src);
            src = f.existsAsFile() ? localCopy (dir, f) : juce::String();
        }
        if (o.logo || o.watermark) writeLogo (dir);

        juce::String media;
        auto op = juce::String (o.opacity, 2);
        switch (kind)
        {
            case Kind::video:
                media = "<video class=\"m\" src=\"" + escape (src) + "\" autoplay muted loop playsinline></video>"; break;
            case Kind::gif:
            case Kind::image:
                media = "<img class=\"m" + juce::String (o.mediaAsLogo ? " lg" : "") + "\" src=\"" + escape (src) + "\" alt=\"\">"; break;
            case Kind::youtube:
            {
                // Herkunft = lokaler Server, sonst verweigert YouTube das Einbetten
                auto id = escape (youtubeId (src));
                auto origin = "http://127.0.0.1:" + juce::String (LocalServer::get().isRunning() ? LocalServer::get().getPort() : LocalServer::preferredPort);
                media = "<iframe class=\"yt\" src=\"https://www.youtube.com/embed/" + id + "?autoplay=1&mute=1&loop=1&playlist="
                      + id + "&controls=0&modestbranding=1&playsinline=1&rel=0&iv_load_policy=3&enablejsapi=1&origin="
                      + juce::URL::addEscapeChars (origin, true) + "\" allow=\"autoplay; encrypted-media; picture-in-picture\" "
                        "referrerpolicy=\"strict-origin-when-cross-origin\" frameborder=\"0\"></iframe>";
                break;
            }
            case Kind::vimeo:
                media = "<iframe class=\"yt\" src=\"https://player.vimeo.com/video/" + escape (vimeoId (src))
                      + "?background=1&autoplay=1&loop=1&muted=1\" allow=\"autoplay; fullscreen\" frameborder=\"0\"></iframe>";
                break;
            case Kind::fx:
                { auto pal = HoloFx::paletteFor (source); media = HoloFx::markup (fx, o.opacity, o.transparentPage ? 0.9f : 0.55f, HoloFx::speedOf (source), &pal); }
                break;
            case Kind::none:
            default: break;
        }

        juce::String h;
        h << "<!doctype html><html><head><meta charset=\"utf-8\"><style>\n"
          << "html,body{margin:0;width:100%;height:100%;overflow:hidden;background:" << (o.transparentPage ? juce::String ("transparent") : css (o.background)) << ";}\n"
          << ".m{position:fixed;left:0;top:0;width:100%;height:100%;object-fit:cover;opacity:" << op << ";border:0}\n"
          << ".m.lg{left:25%;top:28%;width:50%;height:36%;object-fit:contain}\n"
          << "body.lgbg{background:radial-gradient(ellipse at 50% 40%,#222226,#0b0b0d 75%)}\n"
          << ".yt{position:fixed;top:50%;left:50%;width:177.78vh;height:56.25vw;min-width:100%;min-height:100%;transform:translate(-50%,-50%);opacity:" << op << ";border:0;pointer-events:none}\n"
          << ".scan{position:fixed;inset:0;background:repeating-linear-gradient(to bottom,rgba(0,0,0,.22) 0 1px,transparent 1px 3px);pointer-events:none}\n"
          << ".vig{position:fixed;inset:0;background:radial-gradient(ellipse at center,transparent 45%,rgba(0,0,0,.75));pointer-events:none}\n"
          << ".logo{position:fixed;left:18%;right:18%;top:30%;height:26%;background:url(ostlertekker_logo.png) center/contain no-repeat}\n"
          << ".shade{position:fixed;inset:0;background:rgba(0,0,0,.38);pointer-events:none}\n"
          << "@keyframes pulse{50%{transform:scale(1.015)}}\n"
          << ".glitch .logo{animation:pulse 2.4s ease-in-out infinite,gl 1.7s steps(1) infinite}\n"
          << "@keyframes gl{0%,84%{filter:none;translate:0}86%{filter:drop-shadow(9px 0 #e4066c) drop-shadow(-9px 0 #10e0ff);translate:7px}"
             "90%{translate:-6px}94%{filter:none;translate:0}}\n"
          << ".sub{position:fixed;left:0;right:0;bottom:calc(16% + 14px);text-align:center;color:#9a9aa3;font:13px -apple-system,'Segoe UI',Arial,sans-serif}\n"
          << ".bar{position:fixed;left:32%;right:32%;bottom:16%;height:3px;border-radius:2px;background:rgba(255,255,255,.12)}\n"
          << ".bar i{display:block;height:100%;width:0;background:#e4066c;animation:fill " << juce::String (o.progressSeconds, 1) << "s linear forwards}\n"
          << "@keyframes fill{to{width:100%}}\n"
          << ".wm{position:fixed;right:14px;bottom:12px;width:150px;height:26px;background:url(ostlertekker_logo.png) right bottom/contain no-repeat;opacity:.32;pointer-events:none}\n"
          << (fx != HoloFx::Effect::none ? HoloFx::logoCss (fx, HoloFx::paletteFor (source)) : juce::String())
          << "</style></head><body class=\"" << (o.glitch ? "glitch " : "") << (o.mediaAsLogo ? "lgbg" : "") << "\">\n"
          << media << "\n";
        if (o.shade)     h << "<div class=\"shade\"></div>\n";
        if (o.vignette)  h << "<div class=\"vig\"></div>\n";
        if (o.scanlines) h << "<div class=\"scan\"></div>\n";
        if (o.logo)      h << (fx != HoloFx::Effect::none ? "<div class=\"logo fxl\"></div>\n" : "<div class=\"logo\"></div>\n");
        if (o.progressSeconds > 0.0)
            h << "<div class=\"sub\">" << escape (o.subText) << "</div><div class=\"bar\"><i></i></div>\n";
        if (o.watermark) h << "<div class=\"wm\"></div>\n";
        h << "</body></html>\n";

        auto page = dir.getChildFile ("index.html");
        page.replaceWithText (h, false, false, "\n");
        return page;
    }

    // Web-Ansicht fuer Startscreen und Overlay (WebKit auf dem Mac, WebView2 unter Windows)
    inline juce::WebBrowserComponent::Options browserOptions();
    inline std::unique_ptr<juce::WebBrowserComponent> makeBrowser()
    {
        return std::make_unique<juce::WebBrowserComponent> (browserOptions());
    }

    inline juce::WebBrowserComponent::Options browserOptions()
    {
        // Mac: die Seite darf Dateien im eigenen Ordner lesen (Video, GIF, Logo) - ohne das bleibt sie leer
        auto options = juce::WebBrowserComponent::Options()
                           .withKeepPageLoadedWhenBrowserIsHidden()
                           .withAppleWkWebViewOptions (juce::WebBrowserComponent::Options::AppleWkWebView()
                                                           .withAllowAccessToEnclosingDirectory (true));
       #if JUCE_WINDOWS
        options = options.withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
                         .withWinWebView2Options (juce::WebBrowserComponent::Options::WinWebView2()
                             .withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("OstlerTekkersFLTool")));
       #endif
        return options;
    }

    inline juce::File workFolder (const juce::String& name)
    {
        return LocalServer::root().getChildFile (name);
    }

    // Adresse zum Laden: ueber den lokalen Server (fuer YouTube noetig), sonst als Datei
    inline juce::String pageUrl (const juce::File& page)
    {
        LocalServer::get().start();
        auto http = LocalServer::get().urlFor (page);
        return http.isNotEmpty() ? http : juce::URL (page).toString (false);
    }

    // Link-Feld: roter Rahmen, wenn der Link nicht unterstuetzt wird
    inline void markLink (juce::TextEditor& e)
    {
        auto t = e.getText().trim();
        bool bad = t.isNotEmpty() && kindOf (t) == Kind::none;
        e.setColour (juce::TextEditor::outlineColourId, bad ? juce::Colour (0xffff3030) : Theme::line);
        e.setColour (juce::TextEditor::focusedOutlineColourId, bad ? juce::Colour (0xffff3030) : Theme::red);
        e.setTooltip (bad ? de ("Dieser Link wird nicht unterstützt. Geht: ") + supportedLinksText()
                          : de ("Geht: ") + supportedLinksText());
        e.repaint();
    }

    // Sieht ein Bild wie ein Logo aus (durchsichtige Raender oder deutlich kleiner als der Bildschirm)?
    inline bool looksLikeLogo (const juce::Image& img, juce::Rectangle<int> screen)
    {
        if (! img.isValid()) return false;
        if (img.hasAlphaChannel())
        {
            int transparent = 0, samples = 0;
            for (int i = 0; i < 40; ++i)          // Rand abtasten
            {
                int x = img.getWidth() * i / 40, y = img.getHeight() * i / 40;
                for (auto p : { juce::Point<int> (x, 0), juce::Point<int> (x, img.getHeight() - 1),
                                juce::Point<int> (0, y), juce::Point<int> (img.getWidth() - 1, y) })
                {
                    ++samples;
                    if (img.getPixelAt (p.x, p.y).getAlpha() < 200) ++transparent;
                }
            }
            if (transparent * 2 > samples) return true;
        }
        return img.getWidth() < screen.getWidth() / 2 && img.getHeight() < screen.getHeight() / 2;
    }

    // Das feste Wasserzeichen unten rechts (nicht abschaltbar)
    inline void paintWatermark (juce::Graphics& g, juce::Rectangle<float> area, float alpha = 0.32f)
    {
        auto logo = Theme::logo();
        float w = juce::jlimit (110.0f, 190.0f, area.getWidth() * 0.11f);
        float h = w * (float) logo.getHeight() / (float) juce::jmax (1, logo.getWidth());
        g.setOpacity (alpha);
        g.drawImage (logo, { area.getRight() - w - 14.0f, area.getBottom() - h - 12.0f, w, h },
                     juce::RectanglePlacement::stretchToFit);
        g.setOpacity (1.0f);
    }
}
