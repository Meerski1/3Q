#pragma once
// Background media for 3Q: still pictures, animated GIFs and looping videos.

#include <juce_gui_basics/juce_gui_basics.h>

class MediaSource
{
public:
    virtual ~MediaSource() = default;

    virtual juce::Image getFrame() = 0;      // message thread
    virtual bool isAnimated() const { return false; }
    virtual bool hasFailed() const { return false; }
    virtual void prepareOnMessageThread() {} // converts frames to fast native images
    virtual juce::String describe() const = 0;

    static juce::String fileWildcard();

    // Safe to call on a background thread. Returns nullptr and fills `error` on failure.
    static std::unique_ptr<MediaSource> load (const juce::File& file, juce::String& error);
};
