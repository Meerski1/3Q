#pragma once
// 3Q's customisable appearance: colours, glass transparency and background media.
// Saved inside each FL Studio project, and optionally as your personal default.

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <vector>

struct Look
{
    enum Slot { Band1 = 0, Curve = 8, Analyzer = 9, Background = 10, Accent = 11, numSlots = 12 };

    std::array<juce::Colour, numSlots> colours;
    float glass = 0.2f;         // panel opacity: lower = more see-through
    float mediaOpacity = 0.9f; // how strongly the background picture/video shows
    int fitMode = 0;            // 0 = fill (crop), 1 = fit, 2 = stretch
    bool introOnOpen = true;
    int viewMode = 0;           // 0 = EQ, 1 = 3D EQ, 2 = 3D Audio
    bool ambientGlow = true;    // drifting purple glow behind the glass when there's no picture
    juce::String mediaPath;

    juce::Colour band (int b) const { return colours[(size_t) juce::jlimit (0, 7, b)]; }

    // Colour themes: 8 bands, curve, analyzer, background, accent
    struct Theme { const char* name; juce::uint32 c[numSlots]; };

    static const std::vector<Theme>& themes()
    {
        static const std::vector<Theme> list = {
            { "Meer Purple (original)", { 0xffc77dff, 0xff9d4edd, 0xffe0aaff, 0xfff72585, 0xff7b5cff, 0xffd946ef, 0xff60a5fa, 0xffff8fd8,
                                          0xffffffff, 0xffa66cff, 0xff050308, 0xffa855f7 } },
            { "Midnight Black & White", { 0xffffffff, 0xffd4d4d8, 0xffa1a1aa, 0xffe4e4e7, 0xff93c5fd, 0xfff5f5f5, 0xffcbd5e1, 0xffbdbdbd,
                                          0xffffffff, 0xff9ca3af, 0xff000000, 0xffe5e5e5 } },
            { "Neon Pink",              { 0xffff2fa8, 0xffff71c6, 0xff00f0ff, 0xffffb3e6, 0xffb026ff, 0xffff4d6d, 0xff7df9ff, 0xffffd1ec,
                                          0xffffffff, 0xffff4fb8, 0xff0b0209, 0xffff2fa8 } },
            { "Ocean Blue",             { 0xff38bdf8, 0xff0ea5e9, 0xff67e8f9, 0xff22d3ee, 0xff818cf8, 0xff2dd4bf, 0xffa5f3fc, 0xff60a5fa,
                                          0xffffffff, 0xff38bdf8, 0xff020b14, 0xff38bdf8 } },
            { "Toxic Green",            { 0xff39ff14, 0xffa3ff12, 0xff00ffa3, 0xffd9ff4f, 0xff22c55e, 0xff7cff6b, 0xff00e5ff, 0xffeaff00,
                                          0xffffffff, 0xff39ff14, 0xff020802, 0xff39ff14 } },
            { "Sunset",                 { 0xffff7a3d, 0xffff4d6d, 0xffffc857, 0xffff9e7a, 0xffe85d9c, 0xffffb347, 0xffff6b6b, 0xfffde68a,
                                          0xffffffff, 0xffff8a50, 0xff120604, 0xffff7a3d } },
            { "Gold Luxe",              { 0xffffc94d, 0xffe6b450, 0xfffff1b5, 0xffd4a017, 0xfff5d76e, 0xffffe08a, 0xffc9a227, 0xfffffbe6,
                                          0xffffffff, 0xffe0b84c, 0xff0a0804, 0xffffc94d } },
            { "Red Velvet",             { 0xffff3b4e, 0xffff6b81, 0xffd90429, 0xffff8fa3, 0xffef233c, 0xffffb3c1, 0xffc9184a, 0xffff4d6d,
                                          0xffffffff, 0xffff4d5e, 0xff0d0204, 0xffff3b4e } },
            { "Cyberpunk",              { 0xfffcee0a, 0xff00f0ff, 0xffff2a6d, 0xff05d9e8, 0xffd1f7ff, 0xffff9f1c, 0xffb967ff, 0xff01ffc3,
                                          0xffffffff, 0xff00f0ff, 0xff07050f, 0xfffcee0a } },
            { "Ice",                    { 0xffa5f3fc, 0xffe0f2fe, 0xff7dd3fc, 0xffc7d2fe, 0xffbae6fd, 0xffcffafe, 0xff93c5fd, 0xffe0e7ff,
                                          0xffffffff, 0xff9fdcf5, 0xff04080c, 0xffa5f3fc } },
            { "Candy",                  { 0xffff9ad5, 0xff9ae6ff, 0xffffe066, 0xffb8f2a6, 0xffc5a3ff, 0xffffb38a, 0xff8ae9d9, 0xffffc2e2,
                                          0xffffffff, 0xffff9ad5, 0xff0c0710, 0xffff9ad5 } },
            { "Rainbow",                { 0xffff5f6d, 0xffffa14a, 0xfff7d154, 0xff6ee07a, 0xff3fd0d4, 0xff4f9bff, 0xff9b7bff, 0xffff6fd8,
                                          0xfff2f4f8, 0xff5a9ae6, 0xff0b0e14, 0xff8b7bff } },
        };
        return list;
    }

    void applyTheme (int index)
    {
        const auto& t = themes()[(size_t) juce::jlimit (0, (int) themes().size() - 1, index)];
        for (int i = 0; i < numSlots; ++i)
            colours[(size_t) i] = juce::Colour (t.c[i]);
    }

    static Look defaults()
    {
        Look l;
        l.applyTheme (0); // black & purple
        return l;
    }

    static juce::String slotName (int s)
    {
        if (s >= 0 && s < 8) return "Band " + juce::String (s + 1);
        switch (s)
        {
            case Curve:      return "EQ curve";
            case Analyzer:   return "Analyzer";
            case Background: return "Glass / background";
            case Accent:     return "Accent (logo, buttons)";
            default:         return {};
        }
    }

    juce::ValueTree toTree() const
    {
        juce::ValueTree t ("LOOK");
        for (int i = 0; i < numSlots; ++i)
            t.setProperty ("c" + juce::String (i), colours[(size_t) i].toString(), nullptr);
        t.setProperty ("glass", glass, nullptr);
        t.setProperty ("mediaOpacity", mediaOpacity, nullptr);
        t.setProperty ("fitMode", fitMode, nullptr);
        t.setProperty ("introOnOpen", introOnOpen, nullptr);
        t.setProperty ("viewMode", viewMode, nullptr);
        t.setProperty ("ambientGlow", ambientGlow, nullptr);
        t.setProperty ("mediaPath", mediaPath, nullptr);
        return t;
    }

    static Look fromTree (const juce::ValueTree& t, const Look& fallback)
    {
        Look l = fallback;
        if (! t.isValid())
            return l;

        for (int i = 0; i < numSlots; ++i)
        {
            const juce::Identifier key ("c" + juce::String (i));
            if (t.hasProperty (key))
                l.colours[(size_t) i] = juce::Colour::fromString (t[key].toString());
        }
        if (t.hasProperty ("glass"))        l.glass = juce::jlimit (0.0f, 1.0f, (float) t["glass"]);
        if (t.hasProperty ("mediaOpacity")) l.mediaOpacity = juce::jlimit (0.0f, 1.0f, (float) t["mediaOpacity"]);
        if (t.hasProperty ("fitMode"))      l.fitMode = juce::jlimit (0, 2, (int) t["fitMode"]);
        if (t.hasProperty ("introOnOpen"))  l.introOnOpen = (bool) t["introOnOpen"];
        if (t.hasProperty ("ambientGlow"))  l.ambientGlow = (bool) t["ambientGlow"];
        if (t.hasProperty ("viewMode"))     l.viewMode = juce::jlimit (0, 2, (int) t["viewMode"]);
        if (t.hasProperty ("mediaPath"))    l.mediaPath = t["mediaPath"].toString();
        return l;
    }

    static juce::PropertiesFile::Options settingsOptions()
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "3Q";
        o.filenameSuffix = ".settings";
        o.folderName = "3Q";
        o.osxLibrarySubFolder = "Application Support";
        return o;
    }

    static Look loadUserDefault()
    {
        juce::PropertiesFile file (settingsOptions());
        if (auto xml = file.getXmlValue ("defaultLook"))
            return fromTree (juce::ValueTree::fromXml (*xml), defaults());
        return defaults();
    }

    static bool saveUserDefault (const Look& l)
    {
        juce::PropertiesFile file (settingsOptions());
        if (auto xml = l.toTree().createXml())
            file.setValue ("defaultLook", xml.get());
        return file.saveIfNeeded();
    }
};
