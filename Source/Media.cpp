#include "Media.h"
#include "VideoDecoder.h"

#if defined (_MSC_VER)
 #pragma warning (push, 0)
#elif defined (__clang__)
 #pragma clang diagnostic push
 #pragma clang diagnostic ignored "-Weverything"
#elif defined (__GNUC__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wconversion"
 #pragma GCC diagnostic ignored "-Wsign-conversion"
 #pragma GCC diagnostic ignored "-Wshadow"
 #pragma GCC diagnostic ignored "-Wunused-function"
 #pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#endif

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_GIF
#define STBI_ONLY_BMP
#include "../ThirdParty/stb_image.h"

#if defined (_MSC_VER)
 #pragma warning (pop)
#elif defined (__clang__)
 #pragma clang diagnostic pop
#elif defined (__GNUC__)
 #pragma GCC diagnostic pop
#endif

namespace
{
const juce::StringArray& videoExtensions()
{
    static const juce::StringArray exts { ".mp4", ".mov", ".m4v", ".avi", ".wmv", ".mkv", ".webm" };
    return exts;
}

juce::Image rgbaToImage (const unsigned char* rgba, int w, int h)
{
    juce::Image img (juce::Image::ARGB, w, h, false, juce::SoftwareImageType());
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);

    for (int y = 0; y < h; ++y)
    {
        const unsigned char* src = rgba + (size_t) y * (size_t) w * 4;
        for (int x = 0; x < w; ++x, src += 4)
        {
            auto* px = reinterpret_cast<juce::PixelARGB*> (bd.getPixelPointer (x, y));
            px->setARGB (src[3], src[0], src[1], src[2]);
            px->premultiply();
        }
    }
    return img;
}

juce::Image scaled (const juce::Image& img, float scale)
{
    if (scale >= 0.999f)
        return img;
    return img.rescaled (juce::jmax (1, juce::roundToInt ((float) img.getWidth() * scale)),
                         juce::jmax (1, juce::roundToInt ((float) img.getHeight() * scale)),
                         juce::Graphics::mediumResamplingQuality);
}

float scaleFor (int w, int h, int maxDim)
{
    return juce::jmin (1.0f, (float) maxDim / (float) juce::jmax (w, h));
}

//==============================================================================
class StillMedia : public MediaSource
{
public:
    explicit StillMedia (juce::Image i) : image (std::move (i)) {}
    juce::Image getFrame() override { return image; }
    void prepareOnMessageThread() override { image = juce::NativeImageType().convert (image); }
    juce::String describe() const override { return "Picture"; }

private:
    juce::Image image;
};

class GifMedia : public MediaSource
{
public:
    void addFrame (juce::Image img, int delayMs)
    {
        frames.push_back (std::move (img));
        total += juce::jmax (20, delayMs);
        endTimes.push_back (total);
    }

    juce::Image getFrame() override
    {
        if (frames.empty())
            return {};
        const auto t = (int) ((juce::Time::getMillisecondCounter() - startMs) % (juce::uint32) total);
        const auto it = std::upper_bound (endTimes.begin(), endTimes.end(), t);
        const auto index = (size_t) juce::jlimit (0, (int) frames.size() - 1, (int) std::distance (endTimes.begin(), it));
        return frames[index];
    }

    bool isAnimated() const override { return true; }

    void prepareOnMessageThread() override
    {
        for (auto& f : frames)
            f = juce::NativeImageType().convert (f);
        startMs = juce::Time::getMillisecondCounter();
    }

    juce::String describe() const override { return "GIF (" + juce::String ((int) frames.size()) + " frames)"; }

private:
    std::vector<juce::Image> frames;
    std::vector<int> endTimes;
    int total = 0;
    juce::uint32 startMs = 0;
};

class VideoMedia : public MediaSource
{
public:
    explicit VideoMedia (std::unique_ptr<VideoDecoder> d) : decoder (std::move (d)) {}
    juce::Image getFrame() override { return decoder->getLatestFrame(); }
    bool isAnimated() const override { return true; }
    bool hasFailed() const override { return decoder->hasFailed(); }
    juce::String describe() const override { return "Video"; }

private:
    std::unique_ptr<VideoDecoder> decoder;
};
} // namespace

//==============================================================================
juce::String MediaSource::fileWildcard()
{
    return "*.png;*.jpg;*.jpeg;*.gif;*.bmp;*.mp4;*.mov;*.m4v;*.avi;*.wmv;*.mkv;*.webm";
}

std::unique_ptr<MediaSource> MediaSource::load (const juce::File& file, juce::String& error)
{
    if (! file.existsAsFile())
    {
        error = "Can't find " + file.getFileName();
        return nullptr;
    }

    const auto ext = file.getFileExtension().toLowerCase();

    if (videoExtensions().contains (ext))
    {
        if (auto decoder = createVideoDecoder (file))
            return std::make_unique<VideoMedia> (std::move (decoder));
        error = "Videos aren't supported on this system";
        return nullptr;
    }

    juce::MemoryBlock data;
    if (! file.loadFileAsData (data) || data.getSize() == 0)
    {
        error = "Couldn't read " + file.getFileName();
        return nullptr;
    }

    const auto* bytes = static_cast<const stbi_uc*> (data.getData());
    const int len = (int) data.getSize();
    int w = 0, h = 0, comp = 0;

    if (ext == ".gif")
    {
        int* delays = nullptr;
        int frames = 0;
        unsigned char* pixels = stbi_load_gif_from_memory (bytes, len, &delays, &w, &h, &frames, &comp, 4);
        if (pixels == nullptr)
        {
            error = "That GIF couldn't be opened";
            return nullptr;
        }

        std::unique_ptr<MediaSource> result;
        if (frames <= 1)
        {
            result = std::make_unique<StillMedia> (scaled (rgbaToImage (pixels, w, h), scaleFor (w, h, 1600)));
        }
        else
        {
            // Keep memory sensible (~300 MB max) for long or huge GIFs
            const double bytesNeeded = (double) w * h * 4.0 * frames;
            float scale = scaleFor (w, h, 900);
            scale = juce::jmin (scale, (float) std::sqrt (300.0e6 / juce::jmax (1.0, bytesNeeded)));

            auto gif = std::make_unique<GifMedia>();
            for (int i = 0; i < frames; ++i)
            {
                const int d = (delays != nullptr) ? delays[i] : 100;
                gif->addFrame (scaled (rgbaToImage (pixels + (size_t) i * (size_t) w * (size_t) h * 4, w, h), scale),
                               d < 20 ? 100 : d); // browsers treat tiny delays as 100 ms
            }
            result = std::move (gif);
        }

        stbi_image_free (pixels);
        if (delays != nullptr)
            stbi_image_free (delays);
        return result;
    }

    unsigned char* pixels = stbi_load_from_memory (bytes, len, &w, &h, &comp, 4);
    if (pixels == nullptr)
    {
        error = "That picture couldn't be opened (use PNG, JPG, GIF or BMP)";
        return nullptr;
    }
    auto img = scaled (rgbaToImage (pixels, w, h), scaleFor (w, h, 2400));
    stbi_image_free (pixels);
    return std::make_unique<StillMedia> (img);
}
