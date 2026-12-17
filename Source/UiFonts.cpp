#include "UiFonts.h"
#include "BinaryData.h"

namespace ui
{
juce::Typeface::Ptr regular()
{
    static juce::Typeface::Ptr tf = juce::Typeface::createSystemTypefaceFor (BinaryData::FredokaSemiBold_ttf,
                                                                            (size_t) BinaryData::FredokaSemiBold_ttfSize);
    return tf;
}

juce::Typeface::Ptr bold()
{
    static juce::Typeface::Ptr tf = juce::Typeface::createSystemTypefaceFor (BinaryData::FredokaBold_ttf,
                                                                            (size_t) BinaryData::FredokaBold_ttfSize);
    return tf;
}

DefaultFont::DefaultFont()
{
    juce::LookAndFeel::setDefaultLookAndFeel (this);
    juce::Typeface::clearTypefaceCache();
}

DefaultFont::~DefaultFont()
{
    if (&juce::LookAndFeel::getDefaultLookAndFeel() == this)
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    juce::Typeface::clearTypefaceCache();
}

juce::Typeface::Ptr DefaultFont::getTypefaceForFont (const juce::Font& f)
{
    if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName()
        || f.getTypefaceName() == juce::Font::getSystemUIFontName())
    {
        if (auto tf = f.isBold() ? bold() : regular())
            return tf;
    }
    return juce::LookAndFeel_V4::getTypefaceForFont (f);
}
} // namespace ui
