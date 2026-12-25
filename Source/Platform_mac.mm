#import <Cocoa/Cocoa.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <IOSurface/IOSurface.h>
#import <QuartzCore/QuartzCore.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <atomic>
#include <cstring>
#include <memory>
#include <mutex>
#include "Platform.h"

Platform::FLWindow Platform::findFL()
{
    FLWindow result;
    @autoreleasepool
    {
        pid_t flPid = 0;
        for (NSRunningApplication* app in [[NSWorkspace sharedWorkspace] runningApplications])
        {
            NSString* name = app.localizedName;
            if (name != nil && [name rangeOfString: @"FL Studio"].location != NSNotFound)
            {
                result.running = true;
                flPid = app.processIdentifier;
                break;
            }
        }
        if (! result.running)
            return result;

        NSRunningApplication* front = [[NSWorkspace sharedWorkspace] frontmostApplication];
        result.frontmost = front != nil && front.processIdentifier == flPid;

        CFArrayRef list = CGWindowListCopyWindowInfo (kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements,
                                                      kCGNullWindowID);
        if (list == nullptr)
            return result;

        double bestArea = 0.0;
        for (NSDictionary* w in (__bridge NSArray*) list)
        {
            NSNumber* pid = w[(__bridge id) kCGWindowOwnerPID];
            NSNumber* layer = w[(__bridge id) kCGWindowLayer];
            if (pid == nil || pid.intValue != flPid || layer == nil || layer.intValue != 0)
                continue;
            CGRect b;
            if (! CGRectMakeWithDictionaryRepresentation ((__bridge CFDictionaryRef) w[(__bridge id) kCGWindowBounds], &b))
                continue;
            double area = b.size.width * b.size.height;
            if (area < 300.0 * 200.0 || area <= bestArea)
                continue;
            bestArea = area;
            result.found = true;
            result.bounds = { (int) b.origin.x, (int) b.origin.y, (int) b.size.width, (int) b.size.height };
        }
        CFRelease (list);
    }
    return result;
}

// Web-Ansichten (Video/GIF/Effekt im Overlay) ohne eigenen Hintergrund zeichnen lassen.
// Gibt false zurueck, wenn eine Web-Ansicht sich nicht durchsichtig schalten liess (dann bleibt sie versteckt,
// sonst wuerde sie FL komplett weiss ueberdecken).
static bool makeWebViewsTransparent (NSView* view)
{
    bool ok = true;
    for (NSView* sub in [view subviews])
    {
        if ([NSStringFromClass ([sub class]) rangeOfString: @"WKWebView"].location != NSNotFound)
        {
            @try
            {
                [sub setValue: @NO forKey: @"drawsBackground"];
                id value = [sub valueForKey: @"drawsBackground"];
                if (value != nil && [value boolValue]) ok = false;
            }
            @catch (NSException*) { ok = false; }
            @try { [sub setValue: [NSColor clearColor] forKey: @"underPageBackgroundColor"]; }
            @catch (NSException*) {}
            [sub setWantsLayer: YES];
            sub.layer.backgroundColor = CGColorGetConstantColor (kCGColorClear);
            sub.layer.opaque = NO;
        }
        if (! makeWebViewsTransparent (sub)) ok = false;
    }
    return ok;
}

bool Platform::makeOverlayWindow (juce::Component& overlay)
{
    auto* peer = overlay.getPeer();
    if (peer == nullptr) return false;
    NSView* view = (__bridge NSView*) peer->getNativeHandle();
    NSWindow* window = [view window];
    if (window == nil) return false;
    [window setOpaque: NO];
    [window setBackgroundColor: [NSColor clearColor]];
    [window setIgnoresMouseEvents: YES];
    [window setHasShadow: NO];
    [window setLevel: NSFloatingWindowLevel];
    [window setCollectionBehavior: NSWindowCollectionBehaviorCanJoinAllSpaces
                                 | NSWindowCollectionBehaviorFullScreenAuxiliary
                                 | NSWindowCollectionBehaviorStationary
                                 | NSWindowCollectionBehaviorIgnoresCycle];
    return makeWebViewsTransparent ([window contentView]);
}

void Platform::attachChildWindow (juce::Component& child, juce::Component& parent)
{
    // Kind-Fenster: macOS bewegt es beim Ziehen ohne Verzoegerung mit und haelt es direkt ueber dem Hauptfenster
    @autoreleasepool
    {
        NSView* cv = (NSView*) child.getWindowHandle();
        NSView* pv = (NSView*) parent.getWindowHandle();
        if (cv == nil || pv == nil) return;
        NSWindow* cw = [cv window];
        NSWindow* pw = [pv window];
        if (cw == nil || pw == nil || cw == pw || ! [cw isVisible]) return;
        if ([cw parentWindow] != pw)
            [pw addChildWindow: cw ordered: NSWindowAbove];
    }
}

namespace Platform
{
    juce::StringArray regSubKeys (const juce::String&) { return {}; }
    bool regRead (const juce::String&, const juce::String&, juce::String&, juce::uint32&) { return false; }
    bool regWrite (const juce::String&, const juce::String&, const juce::String&, juce::uint32) { return false; }
}

// ---------------------------------------------------------------- FL-Fenster aufnehmen (Bild im Channel Rack)
#if __has_feature(objc_arc)
 #error "Diese Datei wird ohne ARC gebaut"
#endif

namespace
{
    // Gemeinsamer Zustand: ueberlebt die asynchronen Antworten von macOS, auch wenn die Aufnahme schon beendet wurde
    struct CaptureState
    {
        std::mutex lock;                    // schuetzt callback/stopped, wird waehrend eines Rueckrufs gehalten
        Platform::FrameCallback callback;
        bool stopped = false;
        std::atomic<bool> failed { false };
        float scale = 1.0f;
        id stream = nil, output = nil;      // SCStream / OTFLRackOutput (retain)
    };
}

API_AVAILABLE (macos (12.3))
@interface OTFLRackOutput : NSObject <SCStreamOutput, SCStreamDelegate>
{
@public
    std::shared_ptr<CaptureState> state;
}
@end

@implementation OTFLRackOutput
- (void) stream: (SCStream*) stream didOutputSampleBuffer: (CMSampleBufferRef) sample ofType: (SCStreamOutputType) type
{
    (void) stream;
    if (type != SCStreamOutputTypeScreen || ! CMSampleBufferIsValid (sample)) return;
    CFArrayRef list = CMSampleBufferGetSampleAttachmentsArray (sample, false);
    if (list == nullptr || CFArrayGetCount (list) == 0) return;
    NSDictionary* info = (NSDictionary*) CFArrayGetValueAtIndex (list, 0);
    NSNumber* status = info[SCStreamFrameInfoStatus];
    if (status == nil || status.integerValue != SCFrameStatusComplete) return;
    CVImageBufferRef image = CMSampleBufferGetImageBuffer (sample);
    if (image == nullptr) return;

    CVPixelBufferLockBaseAddress (image, kCVPixelBufferLock_ReadOnly);
    {
        std::lock_guard<std::mutex> guard (state->lock);
        const auto* base = (const juce::uint8*) CVPixelBufferGetBaseAddress (image);
        if (! state->stopped && state->callback && base != nullptr)
            state->callback (base, (int) CVPixelBufferGetWidth (image), (int) CVPixelBufferGetHeight (image),
                             (int) CVPixelBufferGetBytesPerRow (image), state->scale);
    }
    CVPixelBufferUnlockBaseAddress (image, kCVPixelBufferLock_ReadOnly);
}
- (void) stream: (SCStream*) stream didStopWithError: (NSError*) error { (void) stream; (void) error; state->failed = true; }
@end

namespace
{
    struct API_AVAILABLE (macos (12.3)) MacCapture : Platform::WindowCapture
    {
        std::shared_ptr<CaptureState> state = std::make_shared<CaptureState>();

        MacCapture (juce::uint32 windowId, int width, int height, int fps, Platform::FrameCallback cb)
        {
            state->callback = std::move (cb);
            CGFloat scale = 1.0;
            for (NSScreen* s in [NSScreen screens]) scale = std::max (scale, s.backingScaleFactor);
            state->scale = (float) scale;
            auto st = state;
            [SCShareableContent getShareableContentExcludingDesktopWindows: YES onScreenWindowsOnly: YES
                                                         completionHandler: ^(SCShareableContent* content, NSError* error)
            {
                if (error != nil || content == nil) { st->failed = true; return; }
                SCWindow* target = nil;
                for (SCWindow* w in content.windows) if (w.windowID == windowId) { target = w; break; }
                if (target == nil) { st->failed = true; return; }
                SCContentFilter* filter = [[SCContentFilter alloc] initWithDesktopIndependentWindow: target];
                SCStreamConfiguration* cfg = [[SCStreamConfiguration alloc] init];
                cfg.width = (size_t) (width * scale);
                cfg.height = (size_t) (height * scale);
                cfg.minimumFrameInterval = CMTimeMake (1, fps);
                cfg.pixelFormat = kCVPixelFormatType_32BGRA;
                cfg.showsCursor = NO;
                cfg.queueDepth = 3;
                if (@available (macOS 14.0, *)) cfg.ignoreShadowsSingleWindow = YES;     // sonst verschiebt der Fensterschatten das Bild
                OTFLRackOutput* out = [[OTFLRackOutput alloc] init];
                out->state = st;
                SCStream* stream = [[SCStream alloc] initWithFilter: filter configuration: cfg delegate: out];
                [filter release];
                [cfg release];
                NSError* addError = nil;
                dispatch_queue_t queue = dispatch_queue_create ("de.ostlertekker.fltool.rack", DISPATCH_QUEUE_SERIAL);
                const bool ok = [stream addStreamOutput: out type: SCStreamOutputTypeScreen sampleHandlerQueue: queue error: &addError];
                dispatch_release (queue);
                std::lock_guard<std::mutex> guard (st->lock);
                if (! ok) st->failed = true;
                if (! ok || st->stopped) { [stream release]; [out release]; return; }
                st->stream = stream;                                                      // Besitz geht an den Zustand
                st->output = out;
                [stream startCaptureWithCompletionHandler: ^(NSError* e) { if (e != nil) st->failed = true; }];
            }];
        }
        bool alive() const override { return ! state->failed; }
        ~MacCapture() override
        {
            id stream = nil, out = nil;
            {
                std::lock_guard<std::mutex> guard (state->lock);
                state->stopped = true;
                state->callback = nullptr;
                std::swap (stream, state->stream);
                std::swap (out, state->output);
            }
            if (stream != nil)
                [(SCStream*) stream stopCaptureWithCompletionHandler: ^(NSError*) { [stream release]; [out release]; }];
        }
    };
}

namespace
{
    struct MacCanvas : Platform::OverlayCanvas
    {
        CALayer* layer = nil;
        std::vector<IOSurfaceRef> pool;
        explicit MacCanvas (NSView* view)
        {
            [view setWantsLayer: YES];
            layer = [[CALayer alloc] init];
            layer.frame = view.bounds;
            layer.autoresizingMask = kCALayerWidthSizable | kCALayerHeightSizable;
            layer.contentsGravity = kCAGravityResize;
            [view.layer addSublayer: layer];
        }
        ~MacCanvas() override
        {
            [layer removeFromSuperlayer];
            layer.contents = nil;
            [layer release];
            for (auto s : pool) CFRelease (s);
        }
        void show (const juce::uint8* px, int w, int h, int stride) override
        {
            if (px == nullptr || w <= 0 || h <= 0) return;
            IOSurfaceRef target = nullptr;
            for (size_t i = 0; i < pool.size();)
            {
                if ((int) IOSurfaceGetWidth (pool[i]) != w || (int) IOSurfaceGetHeight (pool[i]) != h) { CFRelease (pool[i]); pool.erase (pool.begin() + (long) i); continue; }
                if (target == nullptr && (id) pool[i] != layer.contents && ! IOSurfaceIsInUse (pool[i])) target = pool[i];
                ++i;
            }
            if (target == nullptr)
            {
                target = IOSurfaceCreate ((CFDictionaryRef) @{ (id) kIOSurfaceWidth: @(w), (id) kIOSurfaceHeight: @(h), (id) kIOSurfaceBytesPerElement: @4,
                                                               (id) kIOSurfacePixelFormat: @((unsigned) kCVPixelFormatType_32BGRA) });
                if (target == nullptr) return;
                pool.push_back (target);
            }
            IOSurfaceLock (target, 0, nullptr);
            auto* base = (juce::uint8*) IOSurfaceGetBaseAddress (target); const size_t row = IOSurfaceGetBytesPerRow (target);
            for (int y = 0; y < h; ++y) std::memcpy (base + (size_t) y * row, px + (size_t) y * (size_t) stride, (size_t) w * 4);
            IOSurfaceUnlock (target, 0, nullptr);
            [CATransaction begin];
            [CATransaction setDisableActions: YES];
            layer.frame = layer.superlayer.bounds;
            layer.contents = (id) target;
            [CATransaction commit];
        }
    };
    struct MacScrollWatch : Platform::ScrollWatch
    {
        id monitor = nil;
        explicit MacScrollWatch (std::function<void (juce::Point<int>)> f)
        {
            monitor = [[NSEvent addGlobalMonitorForEventsMatchingMask: NSEventMaskScrollWheel handler: ^(NSEvent* e)
            {
                if (e.scrollingDeltaY == 0 && e.scrollingDeltaX == 0) return;
                const NSPoint p = [NSEvent mouseLocation];
                const CGFloat top = [[[NSScreen screens] firstObject] frame].size.height;
                f ({ juce::roundToInt (p.x), juce::roundToInt (top - p.y) });
            }] retain];
        }
        ~MacScrollWatch() override { if (monitor != nil) { [NSEvent removeMonitor: monitor]; [monitor release]; } }
    };
}

namespace Platform
{
    std::unique_ptr<OverlayCanvas> createOverlayCanvas (juce::Component& overlay)
    {
        auto* peer = overlay.getPeer();
        if (peer == nullptr) return {};
        return std::make_unique<MacCanvas> ((NSView*) peer->getNativeHandle());
    }
    std::unique_ptr<ScrollWatch> watchScrollWheel (std::function<void (juce::Point<int>)> f) { return std::make_unique<MacScrollWatch> (std::move (f)); }

    FLMainWindow findFLMainWindow()
    {
        FLMainWindow result;
        @autoreleasepool
        {
            pid_t flPid = 0;
            for (NSRunningApplication* app in [[NSWorkspace sharedWorkspace] runningApplications])
                if ([app.bundleIdentifier isEqualToString: @"com.image-line.flstudio"] && ! app.hidden) { flPid = app.processIdentifier; break; }
            if (flPid == 0) return result;
            const pid_t own = [[NSProcessInfo processInfo] processIdentifier];
            CFArrayRef list = CGWindowListCopyWindowInfo (kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID);
            if (list == nullptr) return result;

            struct W { juce::uint32 id; pid_t pid; int layer; juce::Rectangle<int> b; };
            std::vector<W> windows;                                      // von vorne nach hinten
            for (NSDictionary* w in (NSArray*) list)
            {
                CGRect b;
                if (! CGRectMakeWithDictionaryRepresentation ((CFDictionaryRef) w[(id) kCGWindowBounds], &b)) continue;
                if ([w[(id) kCGWindowAlpha] doubleValue] < 0.05) continue;
                windows.push_back ({ (juce::uint32) [w[(id) kCGWindowNumber] unsignedIntValue], (pid_t) [w[(id) kCGWindowOwnerPID] intValue],
                                     [w[(id) kCGWindowLayer] intValue], { (int) b.origin.x, (int) b.origin.y, (int) b.size.width, (int) b.size.height } });
            }
            CFRelease (list);
            int best = -1, bestArea = 300 * 200;
            for (int i = 0; i < (int) windows.size(); ++i)
            {
                const int area = windows[(size_t) i].b.getWidth() * windows[(size_t) i].b.getHeight();
                if (windows[(size_t) i].pid == flPid && windows[(size_t) i].layer == 0 && area > bestArea) { best = i; bestArea = area; }
            }
            if (best < 0) return result;
            const auto& fl = windows[(size_t) best];
            result.found = true; result.windowId = fl.id; result.bounds = fl.b;
            for (int i = 0; i < best; ++i)
            {
                const auto& w = windows[(size_t) i];
                if (w.pid == own && w.layer != 0) continue;              // eigene Ebenen (Wasserzeichen, dieses Bild)
                const auto part = w.b.getIntersection (fl.b);
                if (part.isEmpty()) continue;
                if (w.layer != 0 && part.getWidth() * part.getHeight() > bestArea * 9 / 10) continue;   // unsichtbare Vollbild-Fenster des Systems
                result.covers.push_back (w.b);
            }
        }
        return result;
    }

    bool windowCaptureSupported() { if (@available (macOS 12.3, *)) return true; return false; }
    bool screenCaptureAllowed()   { return CGPreflightScreenCaptureAccess(); }
    void requestScreenCapture()   { CGRequestScreenCaptureAccess(); }
    void openScreenCaptureSettings()
    {
        CGRequestScreenCaptureAccess();                                  // traegt das FL Tool in die Liste ein
        [[NSWorkspace sharedWorkspace] openURL: [NSURL URLWithString: @"x-apple.systempreferences:com.apple.preference.security?Privacy_ScreenCapture"]];
    }
    std::unique_ptr<WindowCapture> captureWindow (juce::uint32 id, int w, int h, int fps, FrameCallback cb)
    {
        if (@available (macOS 12.3, *)) return std::make_unique<MacCapture> (id, w, h, fps, std::move (cb));
        return {};
    }
}
