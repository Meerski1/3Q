// Mac video playback for 3Q's background, using AVFoundation (built into macOS).
#include "VideoDecoder.h"

#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>

namespace
{
class AVVideoDecoder : public VideoDecoder, private juce::Thread
{
public:
    explicit AVVideoDecoder (const juce::File& f)
        : juce::Thread ("3Q video"), path (f.getFullPathName())
    {
        startThread();
    }

    ~AVVideoDecoder() override { stopThread (4000); }

private:
    void waitUntil (double due)
    {
        for (;;)
        {
            const double now = juce::Time::getMillisecondCounterHiRes();
            if (now >= due - 1.0 || threadShouldExit())
                return;
            wait (juce::jmin (50.0, due - now));
        }
    }

    void run() override
    {
        int totalFrames = 0;

        @autoreleasepool
        {
            NSURL* url = [NSURL fileURLWithPath: [NSString stringWithUTF8String: path.toRawUTF8()]];
            AVURLAsset* asset = [AVURLAsset URLAssetWithURL: url options: nil];

            while (! threadShouldExit())
            {
                int framesThisPass = 0;

                @autoreleasepool
                {
                    NSArray* tracks = [asset tracksWithMediaType: AVMediaTypeVideo];
                    if (tracks == nil || [tracks count] == 0)
                    {
                        failed = true;
                        return;
                    }

                    NSError* error = nil;
                    AVAssetReader* reader = [[AVAssetReader alloc] initWithAsset: asset error: &error];
                    if (reader == nil)
                    {
                        failed = true;
                        return;
                    }

                    NSDictionary* settings = @{ (NSString*) kCVPixelBufferPixelFormatTypeKey : @(kCVPixelFormatType_32BGRA) };
                    AVAssetReaderTrackOutput* output = [[AVAssetReaderTrackOutput alloc] initWithTrack: [tracks objectAtIndex: 0]
                                                                                        outputSettings: settings];
                    output.alwaysCopiesSampleData = NO;

                    if ([reader canAddOutput: output])
                    {
                        [reader addOutput: output];

                        if ([reader startReading])
                        {
                            const double clockStart = juce::Time::getMillisecondCounterHiRes();

                            while (! threadShouldExit())
                            {
                                CMSampleBufferRef sb = [output copyNextSampleBuffer];
                                if (sb == nullptr)
                                    break; // end of video: loop

                                const double seconds = CMTimeGetSeconds (CMSampleBufferGetPresentationTimeStamp (sb));
                                waitUntil (clockStart + seconds * 1000.0);

                                if (CVImageBufferRef pb = CMSampleBufferGetImageBuffer (sb))
                                {
                                    CVPixelBufferLockBaseAddress (pb, kCVPixelBufferLock_ReadOnly);
                                    const auto* base = (const juce::uint8*) CVPixelBufferGetBaseAddress (pb);
                                    if (base != nullptr)
                                        publishFrame (imageFromBGRA (base, (long) CVPixelBufferGetBytesPerRow (pb),
                                                                     (int) CVPixelBufferGetWidth (pb),
                                                                     (int) CVPixelBufferGetHeight (pb)));
                                    CVPixelBufferUnlockBaseAddress (pb, kCVPixelBufferLock_ReadOnly);
                                    ++framesThisPass;
                                }
                                CFRelease (sb);
                            }
                            [reader cancelReading];
                        }
                    }

                   #if ! __has_feature(objc_arc)
                    [output release];
                    [reader release];
                   #endif
                }

                totalFrames += framesThisPass;
                if (framesThisPass == 0)
                {
                    if (totalFrames == 0)
                        failed = true;
                    return;
                }
            }
        }
    }

    juce::String path;
};
} // namespace

std::unique_ptr<VideoDecoder> createVideoDecoder (const juce::File& f)
{
    return std::make_unique<AVVideoDecoder> (f);
}
