#pragma once
#include <JuceHeader.h>

// Holographic Liquid Color Pack: Farbbibliothek (Name, HEX, Kategorie).
// FL Studio hat keinen Import fuer Farbpaletten - die Farben werden kopiert (HEX/RGB) oder direkt
// einer Theme-Stelle zugewiesen und mit "In FL uebernehmen" als .flstheme gespeichert.
namespace Holo
{
    struct ColourDef { const char* name; juce::uint32 rgb; int category; };

    inline const juce::StringArray& categories()
    {
        static const juce::StringArray c = []
        {
            juce::StringArray a;
            for (auto* n : { "Cyan & Türkis", "Blau", "Violett & Lila", "Pink & Magenta", "Gelb & Gold", "Orange & Rot", "Schwarz, Weiß & Metallic" })
                a.add (juce::String::fromUTF8 (n));
            return a;
        }();
        return c;
    }

    inline const std::vector<ColourDef>& library()
    {
        static const std::vector<ColourDef> l {
            // Cyan & Tuerkis
            { "Holographic Cyan", 0x2EF2FF, 0 }, { "Liquid Cyan", 0x00D9F5, 0 }, { "Electric Turquoise", 0x00F0C8, 0 },
            { "Aqua Reflection", 0x7FFFF0, 0 }, { "Ice Blue", 0xBDF4FF, 0 }, { "Deep Cyan", 0x007E94, 0 },
            { "Mint Prism", 0x5CFFC8, 0 }, { "Glacier Teal", 0x1FB8B0, 0 }, { "Cyan Mist", 0x9EEBFF, 0 },
            // Blau
            { "Electric Blue", 0x1F6BFF, 1 }, { "Prismatic Blue", 0x3D8BFF, 1 }, { "Ocean Blue", 0x0A4FB8, 1 },
            { "Holographic Sapphire", 0x2D3CFF, 1 }, { "Deep Liquid Blue", 0x0B1E6E, 1 }, { "Chrome Blue", 0x8FB4E8, 1 },
            { "Midnight Prism", 0x101A4A, 1 }, { "Azure Flash", 0x45B6FF, 1 },
            // Violett & Lila
            { "Holographic Violet", 0x9B5CFF, 2 }, { "Electric Purple", 0x8A1CFF, 2 }, { "Liquid Lavender", 0xC8A8FF, 2 },
            { "Deep Iris", 0x3F1A8C, 2 }, { "Prismatic Purple", 0xB13DFF, 2 }, { "Ultraviolet Ink", 0x2A0B5C, 2 },
            { "Orchid Chrome", 0xD89BFF, 2 },
            // Pink & Magenta
            { "Holographic Pink", 0xFF6BD6, 3 }, { "Liquid Magenta", 0xFF1FB4, 3 }, { "Iridescent Rose", 0xFF8FB8, 3 },
            { "Neon Pink", 0xFF2E93, 3 }, { "Chrome Pink", 0xF2B6DA, 3 }, { "Deep Fuchsia", 0x9C0A6E, 3 },
            { "Bubblegum Prism", 0xFFA8E8, 3 },
            // Gelb & Gold
            { "Liquid Yellow", 0xFFE53D, 4 }, { "Holographic Gold", 0xFFC94A, 4 }, { "Prismatic Yellow", 0xF5FF5C, 4 },
            { "Chrome Gold", 0xD9B25E, 4 }, { "Warm Amber", 0xFFAA1F, 4 }, { "Lime Flare", 0xC6FF3D, 4 },
            // Orange & Rot
            { "Liquid Orange", 0xFF7A1A, 5 }, { "Holographic Orange", 0xFF9A4A, 5 }, { "Sunset Reflection", 0xFF5E5E, 5 },
            { "Iridescent Red", 0xFF2448, 5 }, { "Copper Chrome", 0xC8784A, 5 }, { "Ember Prism", 0xD9341A, 5 },
            // Schwarz, Weiss & Metallic
            { "Deep Holographic Black", 0x07060D, 6 }, { "Oil Slick Black", 0x0E0F16, 6 }, { "Liquid Silver", 0xC7CCD6, 6 },
            { "Chrome Silver", 0xA7AEBB, 6 }, { "Pearl White", 0xF4F0EE, 6 }, { "Iridescent White", 0xEEF6FF, 6 },
            { "Metallic Gray", 0x6B707C, 6 }, { "Graphite Sheen", 0x23252E, 6 }, { "Titanium", 0x8A8F99, 6 } };
        return l;
    }

    inline juce::Colour colourOf (const ColourDef& d) { return juce::Colour (0xff000000 | d.rgb); }
    inline juce::String hexOf (const ColourDef& d) { return "#" + colourOf (d).toDisplayString (false); }
    inline juce::String rgbOf (const ColourDef& d)
    {
        auto c = colourOf (d);
        return juce::String (c.getRed()) + ", " + juce::String (c.getGreen()) + ", " + juce::String (c.getBlue());
    }
    inline juce::String categoryOf (const ColourDef& d) { return categories()[d.category]; }
    inline int indexOf (const juce::String& name)
    {
        for (int i = 0; i < (int) library().size(); ++i) if (name == library()[(size_t) i].name) return i;
        return -1;
    }
    inline juce::Colour byName (const char* name) { int i = indexOf (name); return i >= 0 ? colourOf (library()[(size_t) i]) : juce::Colours::magenta; }

    // ---------- Export
    inline juce::String toJson (const std::vector<int>& items, const juce::String& title)
    {
        juce::Array<juce::var> arr;
        for (int i : items)
        {
            const auto& d = library()[(size_t) i];
            auto c = colourOf (d);
            auto* o = new juce::DynamicObject();
            o->setProperty ("name", d.name);
            o->setProperty ("hex", hexOf (d));
            o->setProperty ("rgb", juce::Array<juce::var> { (int) c.getRed(), (int) c.getGreen(), (int) c.getBlue() });
            o->setProperty ("category", categoryOf (d));
            arr.add (juce::var (o));
        }
        auto* root = new juce::DynamicObject();
        root->setProperty ("pack", "Holographic Liquid Color Pack");
        root->setProperty ("palette", title);
        root->setProperty ("colors", arr);
        return juce::JSON::toString (juce::var (root));
    }
    inline juce::String toHexList (const std::vector<int>& items)
    {
        juce::StringArray l;
        for (int i : items) l.add (hexOf (library()[(size_t) i]));
        return l.joinIntoString ("\n") + "\n";
    }
    inline juce::String toText (const std::vector<int>& items, const juce::String& title)
    {
        juce::StringArray l;
        l.add ("Holographic Liquid Color Pack - " + title);
        l.add ({});
        for (int i : items)
        {
            const auto& d = library()[(size_t) i];
            l.add (juce::String (d.name).paddedRight (' ', 26) + hexOf (d) + "   RGB " + rgbOf (d) + "   (" + categoryOf (d) + ")");
        }
        return l.joinIntoString ("\n") + "\n";
    }
}
