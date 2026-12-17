#pragma once
// Streams video frames on a background thread, looping forever.
// Windows: Media Foundation (VideoDecoderWin.cpp). Mac: AVFoundation (VideoDecoderMac.mm).

#include <juce_gui_basics/juce_gui_basics.h>
#include <cstring>

class VideoDecoder
{
public:
    virtual ~VideoDecoder() = default;

    juce::Image getLatestFrame()
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        return latest;
    }

    bool hasFailed() const { return failed.load(); }

protected:
    void publishFrame (juce::Image img)
    {
        juce::Image old;
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            old = std::move (latest);
            latest = std::move (img);
        }
    }

    // Copies a BGRA/BGRX frame into a JUCE image, skipping pixels so big videos stay light.
    // pitch may be negative (bottom-up frames).
    static juce::Image imageFromBGRA (const juce::uint8* scan0, long pitch, int w, int h, int maxDim = 1280)
    {
        int step = 1;
        while (w / step > maxDim || h / step > maxDim)
            ++step;

        const int ow = juce::jmax (1, w / step), oh = juce::jmax (1, h / step);
        juce::Image img (juce::Image::ARGB, ow, oh, false, juce::SoftwareImageType());
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);

        for (int y = 0; y < oh; ++y)
        {
            const juce::uint8* src = scan0 + (long) (y * step) * pitch;
            juce::uint8* dst = bd.getLinePointer (y);

            if (step == 1 && bd.pixelStride == 4)
            {
                std::memcpy (dst, src, (size_t) ow * 4);
                for (int x = 0; x < ow; ++x)
                    dst[x * 4 + 3] = 255;
            }
            else
            {
                for (int x = 0; x < ow; ++x)
                {
                    const juce::uint8* s = src + (size_t) x * (size_t) step * 4;
                    juce::uint8* d = dst + (size_t) x * (size_t) bd.pixelStride;
                    d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = 255;
                }
            }
        }
        return img;
    }

    std::atomic<bool> failed { false };

private:
    juce::SpinLock lock;
    juce::Image latest;
};

// Returns nullptr on systems without video support
std::unique_ptr<VideoDecoder> createVideoDecoder (const juce::File&);
