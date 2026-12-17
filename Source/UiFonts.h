#pragma once
// 3Q's bubbly font (Fredoka, SIL Open Font License), built into the plugin.

#include <juce_gui_basics/juce_gui_basics.h>

namespace ui
{
juce::Typeface::Ptr regular(); // Fredoka SemiBold
juce::Typeface::Ptr bold();    // Fredoka Bold

inline juce::FontOptions font (float height, bool isBold = false)
{
    return juce::FontOptions (isBold ? bold() : regular()).withHeight (height);
}

// Makes every default-font text in 3Q (labels, knobs, menus, buttons) use Fredoka.
// Held by each editor through a SharedResourcePointer.
class DefaultFont : public juce::LookAndFeel_V4
{
public:
    DefaultFont();
    ~DefaultFont() override;
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
};
} // namespace ui
