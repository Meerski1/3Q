// Fallback for systems without a video decoder (e.g. Linux): pictures and GIFs still work.
#include "VideoDecoder.h"

std::unique_ptr<VideoDecoder> createVideoDecoder (const juce::File&)
{
    return nullptr;
}
