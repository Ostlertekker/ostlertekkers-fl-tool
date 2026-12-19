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
    enum class Effect { none, multichrome, holo, glass };

    inline juce::String sourceFor (Effect e)
    {
        return e == Effect::holo ? "otfx:holo" : e == Effect::multichrome ? "otfx:multichrome"
             : e == Effect::glass ? "otfx:glass" : juce::String();
    }

    inline Effect fromSource (const juce::String& s)
    {
        if (s.equalsIgnoreCase ("otfx:holo")) return Effect::holo;
        if (s.equalsIgnoreCase ("otfx:multichrome")) return Effect::multichrome;
        if (s.equalsIgnoreCase ("otfx:glass")) return Effect::glass;
        return Effect::none;
    }

    inline juce::String nameOf (Effect e) { return e == Effect::holo ? "Holo Galaxy" : e == Effect::glass ? "Liquid Glass" : "Multichrome"; }

    struct Rgb { float r, g, b; };

    inline const std::vector<Rgb>& palette (Effect e)
    {
        static const std::vector<Rgb> multi {
            { 0.42f, 0.00f, 1.00f }, { 0.13f, 0.31f, 1.00f }, { 0.00f, 0.82f, 0.88f },
            { 0.36f, 1.00f, 0.42f }, { 1.00f, 0.77f, 0.00f }, { 1.00f, 0.16f, 0.54f } };
        static const std::vector<Rgb> holo {
            { 1.00f, 0.35f, 0.80f }, { 0.62f, 0.45f, 1.00f }, { 0.30f, 0.85f, 1.00f },
            { 0.35f, 1.00f, 0.72f }, { 1.00f, 0.95f, 0.40f }, { 1.00f, 0.55f, 0.45f } };
        static const std::vector<Rgb> glass {
            { 0.85f, 0.97f, 1.00f }, { 0.18f, 0.90f, 1.00f }, { 0.95f, 0.95f, 1.00f }, { 1.00f, 0.30f, 0.80f } };
        return e == Effect::holo ? holo : e == Effect::glass ? glass : multi;
    }

    inline Rgb sample (Effect e, float t)
    {
        const auto& p = palette (e);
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
    inline Rgb pixel (Effect e, float u, float v, float T, float dim)
    {
        if (e == Effect::holo)
        {
            // Holo-Galaxie: Spiralarme in Regenbogen-Folienfarben, Nebel, heller Kern
            float ax = (u - 0.5f) * 1.6f, ay = v - 0.5f;
            float r = std::sqrt (ax * ax + ay * ay), a = std::atan2 (ay, ax);
            float n = fbm (u * 4.0f + T * 0.02f, v * 4.0f - T * 0.01f);
            float arms = std::pow (0.5f + 0.5f * std::cos (2.0f * (a - 3.2f * std::log (r + 0.06f)) - T * 0.15f + n * 1.5f), 2.5f);
            float dens = arms * std::exp (-r * 2.6f) * 1.5f * (0.45f + 0.9f * n) + std::exp (-r * 12.0f) * 1.1f + 0.12f * n * n;
            auto c = sample (e, a / 6.2832f + r * 1.5f + n * 0.4f + T * 0.02f);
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
        // Multichrome: fast schwarzer Lack, der je nach Winkel in den Farben aufblitzt
        float t = 0.45f * (u * 1.1f - v * 0.6f) + 0.1f * std::sin (4.0f * v + 2.0f * u + T * 0.4f) + T * 0.025f;
        auto c = sample (e, t * 1.3f);
        float flip = 0.5f + 0.5f * std::sin ((u * 2.0f - v) * 5.0f + std::sin (v * 4.0f) * 1.2f - T * 0.6f);
        float shine = 0.18f + 0.82f * std::pow (flip, 1.6f);
        float spec = std::pow (flip, 22.0f) * 0.5f;
        float vig = 1.0f - 0.6f * ((u - 0.5f) * (u - 0.5f) + (v - 0.5f) * (v - 0.5f)) * 2.2f;
        float k = dim * vig * shine;
        return { c.r * k + spec, c.g * k + spec, c.b * k + spec };
    }

    inline juce::uint8 byte (float v) { return (juce::uint8) juce::jlimit (0, 255, (int) (v * 255.0f + 0.5f)); }

    // Logo, gefuellt mit dem Effekt (fuer Hintergrundbild und Vorschau)
    inline void drawLogo (juce::Graphics& g, juce::Rectangle<float> area, Effect e)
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
                auto c = sample (e, 0.15f + u * 0.9f + v * 0.25f);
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
    inline juce::Image render (Effect e, int w, int h, bool withLogo, float dim = 0.55f)
    {
        w = juce::jmax (1, w); h = juce::jmax (1, h);
        int div = e == Effect::glass ? 2 : 4;                 // Glas braucht scharfe Kanten
        int sw = juce::jmax (8, w / div), sh = juce::jmax (8, h / div);
        juce::Image small (juce::Image::RGB, sw, sh, false);
        {
            juce::Image::BitmapData d (small, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < sh; ++y)
                for (int x = 0; x < sw; ++x)
                {
                    auto c = pixel (e, (float) x / (float) (sw - 1), (float) y / (float) (sh - 1), 0.0f, dim);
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
                    if (e == Effect::glass) break;
                    if (e == Effect::holo ? n < 0.996f : n < 0.985f) continue;
                    auto c = d.getPixelColour (x, y);
                    float add = e == Effect::holo ? 0.35f + 0.6f * hash (y, x) : 0.18f;
                    d.setPixelColour (x, y, c.interpolatedWith (juce::Colours::white, add));
                }
        }
        if (withLogo)
        {
            auto r = img.getBounds().toFloat();
            drawLogo (g, r.withSizeKeepingCentre (r.getWidth() * 0.5f, r.getHeight() * 0.3f), e);
        }
        return img;
    }

    // ------------------------------------------------------------------ animierte Version (HTML)
    inline juce::String jsPalette (Effect e)
    {
        juce::StringArray items;
        for (auto& c : palette (e))
            items.add ("[" + juce::String (c.r, 3) + "," + juce::String (c.g, 3) + "," + juce::String (c.b, 3) + "]");
        return "[" + items.joinIntoString (",") + "]";
    }

    inline juce::String cssGradient (Effect e)
    {
        juce::StringArray stops;
        const auto& p = palette (e);
        for (int k = 0; k < 3; ++k)
            for (auto& c : p)
                stops.add ("rgb(" + juce::String ((int) (c.r * 255)) + "," + juce::String ((int) (c.g * 255)) + "," + juce::String ((int) (c.b * 255)) + ")");
        return "linear-gradient(100deg," + stops.joinIntoString (",") + ")";
    }

    // CSS fuer das Logo im Effekt (wird in Media::writePage verwendet)
    inline juce::String logoCss (Effect e)
    {
        return ".logo.fxl{background:linear-gradient(rgba(255,255,255," + juce::String (e == Effect::holo ? "0.35" : "0.15") + "),rgba(255,255,255,"
               + juce::String (e == Effect::holo ? "0.35" : "0.15") + "))," + cssGradient (e) + ";background-size:100% 100%,300% 100%;"
               "-webkit-mask:url(ostlertekker_logo.png) center/contain no-repeat;mask:url(ostlertekker_logo.png) center/contain no-repeat;"
               "animation:fxl 7s ease-in-out infinite alternate}\n"
               "@keyframes fxl{from{background-position:0 0,0% 0}to{background-position:0 0,100% 0}}\n";
    }

    inline juce::String markup (Effect e, float opacity, float dim = 0.55f)
    {
        int mode = e == Effect::holo ? 1 : e == Effect::glass ? 2 : 0;
        bool glass = mode == 2;
        juce::String W = glass ? "384" : "256", H = glass ? "216" : "144", blur = glass ? "1.5px" : "10px";
        juce::String h;
        h << "<canvas id=\"fx\" style=\"position:fixed;left:-3%;top:-3%;width:106%;height:106%;filter:blur(" << blur << ");opacity:" << juce::String (opacity, 2) << "\"></canvas>\n"
          << "<canvas id=\"sp\" style=\"position:fixed;left:0;top:0;width:100%;height:100%;pointer-events:none;opacity:" << juce::String (opacity, 2) << "\"></canvas>\n"
          << "<script>(function(){\n"
          << "var P=" << jsPalette (e) << ",MODE=" << mode << ",DIM=" << juce::String (dim, 2) << ";\n"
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
          << "function rs(){sp.width=innerWidth;sp.height=innerHeight;dots=[];var n=MODE==1?260:MODE==2?0:140;"
             "for(var i=0;i<n;i++)dots.push([Math.random(),Math.random(),Math.random()*6.28,.4+Math.random()*1.8,Math.random()]);}\n"
          << "addEventListener('resize',rs);rs();\n"
          << "function fr(ms){var T=ms/1000,d=im.data,o=0;for(var y=0;y<H;y++)for(var x=0;x<W;x++){var c=px(x/(W-1),y/(H-1),T);"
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
