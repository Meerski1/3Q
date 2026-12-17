// Windows video playback for 3Q's background, using Media Foundation (built into Windows).
#ifdef _WIN32

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>

#include "VideoDecoder.h"

namespace
{
template <typename T>
struct Com
{
    T* p = nullptr;
    Com() = default;
    ~Com() { reset(); }
    Com (const Com&) = delete;
    Com& operator= (const Com&) = delete;
    void reset() { if (p != nullptr) { p->Release(); p = nullptr; } }
    T** operator&() { reset(); return &p; }
    T* operator->() const { return p; }
    explicit operator bool() const { return p != nullptr; }
};

class MFVideoDecoder : public VideoDecoder, private juce::Thread
{
public:
    explicit MFVideoDecoder (const juce::File& f)
        : juce::Thread ("3Q video"), path (f.getFullPathName())
    {
        startThread();
    }

    ~MFVideoDecoder() override { stopThread (4000); }

private:
    void run() override
    {
        const HRESULT coHr = CoInitializeEx (nullptr, COINIT_MULTITHREADED);

        if (SUCCEEDED (MFStartup (MF_VERSION)))
        {
            if (! decodeLoop())
                failed = true;
            MFShutdown();
        }
        else
        {
            failed = true;
        }

        if (SUCCEEDED (coHr))
            CoUninitialize();
    }

    bool decodeLoop()
    {
        const DWORD videoStream = (DWORD) MF_SOURCE_READER_FIRST_VIDEO_STREAM;

        Com<IMFAttributes> attrs;
        if (FAILED (MFCreateAttributes (&attrs, 1)))
            return false;
        attrs->SetUINT32 (MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);

        Com<IMFSourceReader> reader;
        if (FAILED (MFCreateSourceReaderFromURL (path.toWideCharPointer(), attrs.p, &reader)))
            return false;

        reader->SetStreamSelection ((DWORD) MF_SOURCE_READER_ALL_STREAMS, FALSE);
        reader->SetStreamSelection (videoStream, TRUE);

        {
            Com<IMFMediaType> type;
            if (FAILED (MFCreateMediaType (&type)))
                return false;
            type->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Video);
            type->SetGUID (MF_MT_SUBTYPE, MFVideoFormat_RGB32);
            if (FAILED (reader->SetCurrentMediaType (videoStream, nullptr, type.p)))
                return false;
        }

        UINT32 width = 0, height = 0;
        LONG defaultStride = 0;

        auto readFormat = [&]() -> bool
        {
            Com<IMFMediaType> cur;
            if (FAILED (reader->GetCurrentMediaType (videoStream, &cur)))
                return false;
            if (FAILED (MFGetAttributeSize (cur.p, MF_MT_FRAME_SIZE, &width, &height)))
                return false;
            UINT32 s = 0;
            defaultStride = SUCCEEDED (cur->GetUINT32 (MF_MT_DEFAULT_STRIDE, &s)) ? (LONG) (INT32) s
                                                                                  : (LONG) width * 4;
            return width > 0 && height > 0;
        };

        if (! readFormat())
            return false;

        int framesDecoded = 0;
        double clockStart = juce::Time::getMillisecondCounterHiRes();

        while (! threadShouldExit())
        {
            DWORD streamIndex = 0, flags = 0;
            LONGLONG timestamp = 0;
            Com<IMFSample> sample;

            if (FAILED (reader->ReadSample (videoStream, 0, &streamIndex, &flags, &timestamp, &sample)))
                return framesDecoded > 0;

            if ((flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0)
            {
                if (framesDecoded == 0)
                    return false;

                // Loop back to the start
                PROPVARIANT pos;
                PropVariantInit (&pos);
                pos.vt = VT_I8;
                pos.hVal.QuadPart = 0;
                reader->SetCurrentPosition (GUID_NULL, pos);
                PropVariantClear (&pos);
                clockStart = juce::Time::getMillisecondCounterHiRes();
                continue;
            }

            if ((flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) != 0 && ! readFormat())
                return false;

            if (! sample)
                continue;

            // Play at the video's real speed
            const double tsMs = (double) timestamp / 10000.0;
            double due = clockStart + tsMs;
            for (;;)
            {
                const double now = juce::Time::getMillisecondCounterHiRes();
                if (now >= due - 1.0 || threadShouldExit())
                    break;
                wait (juce::jmin (50.0, due - now));
            }
            if (juce::Time::getMillisecondCounterHiRes() - due > 500.0)
                clockStart = juce::Time::getMillisecondCounterHiRes() - tsMs; // resync after a stall

            Com<IMFMediaBuffer> buffer;
            if (FAILED (sample->ConvertToContiguousBuffer (&buffer)))
                continue;

            bool done = false;
            Com<IMF2DBuffer> buffer2d;
            if (SUCCEEDED (buffer->QueryInterface (IID_PPV_ARGS (&buffer2d))))
            {
                BYTE* scan0 = nullptr;
                LONG pitch = 0;
                if (SUCCEEDED (buffer2d->Lock2D (&scan0, &pitch)))
                {
                    publishFrame (imageFromBGRA (scan0, (long) pitch, (int) width, (int) height));
                    buffer2d->Unlock2D();
                    done = true;
                }
            }

            if (! done)
            {
                BYTE* data = nullptr;
                DWORD maxLen = 0, curLen = 0;
                if (SUCCEEDED (buffer->Lock (&data, &maxLen, &curLen)))
                {
                    const LONG absStride = defaultStride < 0 ? -defaultStride : defaultStride;
                    if ((size_t) curLen >= (size_t) absStride * height)
                    {
                        const BYTE* start = defaultStride < 0 ? data + (size_t) absStride * (height - 1) : data;
                        publishFrame (imageFromBGRA (start, (long) defaultStride, (int) width, (int) height));
                    }
                    buffer->Unlock();
                }
            }

            ++framesDecoded;
        }
        return true;
    }

    juce::String path;
};
} // namespace

std::unique_ptr<VideoDecoder> createVideoDecoder (const juce::File& f)
{
    return std::make_unique<MFVideoDecoder> (f);
}

#endif
