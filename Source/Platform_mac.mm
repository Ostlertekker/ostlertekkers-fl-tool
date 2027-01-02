#import <Cocoa/Cocoa.h>
#import <CoreAudio/CoreAudio.h>          // vor JUCE, sonst ist "AudioBuffer" doppelt
#if __has_include(<CoreAudio/AudioHardwareTapping.h>)
 #import <CoreAudio/AudioHardwareTapping.h>
 #import <CoreAudio/CATapDescription.h>
 #define FLAUDIO_TAP 1
#endif
#include "Platform.h"

Platform::FLWindow Platform::findFL()
{
    FLWindow result;
    @autoreleasepool
    {
        pid_t flPid = 0;
        for (NSRunningApplication* app in [[NSWorkspace sharedWorkspace] runningApplications])
        {
            // Nur FL selbst, keine Helfer (Plugin-Pruefung, Lader), die nach dem Beenden noch weiterlaufen koennen
            if (app.isTerminated) continue;
            NSString* name = app.localizedName; NSString* bundle = app.bundleIdentifier;
            const bool byId = bundle != nil && [bundle caseInsensitiveCompare: @"com.image-line.flstudio"] == NSOrderedSame;
            const bool byName = name != nil && [name hasPrefix: @"FL Studio"] && app.activationPolicy == NSApplicationActivationPolicyRegular;
            if (byId || byName)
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

void Platform::setPinned (juce::Component& w, bool on)
{
    NSView* view = (NSView*) w.getWindowHandle();
    NSWindow* window = view != nil ? [view window] : nil;
    if (window == nil) return;
    [window setLevel: on ? NSFloatingWindowLevel : NSNormalWindowLevel];
    [window setHidesOnDeactivate: NO];
    [window setCollectionBehavior: on ? (NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary)
                                      : NSWindowCollectionBehaviorFullScreenPrimary];
}
void Platform::matchTitleBar (juce::Component& w, juce::Colour c)
{
    NSView* view = (NSView*) w.getWindowHandle();
    NSWindow* window = view != nil ? [view window] : nil;
    if (window == nil) return;
    [window setAppearance: [NSAppearance appearanceNamed: NSAppearanceNameDarkAqua]];
    [window setTitlebarAppearsTransparent: YES];
    [window setBackgroundColor: [NSColor colorWithSRGBRed: c.getFloatRed() green: c.getFloatGreen() blue: c.getFloatBlue() alpha: 1.0]];
}
bool Platform::isOnTop (juce::Component& w)
{
    NSView* view = (NSView*) w.getWindowHandle();
    return view != nil && [view window] != nil && [[view window] level] >= NSFloatingWindowLevel;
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
    bool regDelete (const juce::String&, const juce::String&) { return false; }

    static std::function<void()>& reopenCallback() { static std::function<void()> f; return f; }
}

@interface OTFLReopen : NSObject
- (void) reopen: (NSAppleEventDescriptor*) event withReply: (NSAppleEventDescriptor*) reply;
@end
@implementation OTFLReopen
- (void) reopen: (NSAppleEventDescriptor*) event withReply: (NSAppleEventDescriptor*) reply
{
    juce::ignoreUnused (event, reply);
    if (auto f = Platform::reopenCallback()) juce::MessageManager::callAsync (f);
}
@end

namespace Platform
{
    void hapticTap() { [[NSHapticFeedbackManager defaultPerformer] performFeedbackPattern: NSHapticFeedbackPatternAlignment performanceTime: NSHapticFeedbackPerformanceTimeNow]; }
    bool reduceMotion() { return [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldReduceMotion]; }

    void onReopen (std::function<void()> callback)
    {
        reopenCallback() = std::move (callback);
        static OTFLReopen* handler = [[OTFLReopen alloc] init];
        [[NSAppleEventManager sharedAppleEventManager] setEventHandler: handler andSelector: @selector (reopen:withReply:)
                                                         forEventClass: kCoreEventClass andEventID: kAEReopenApplication];
    }
}

#include "FLAudio_mac.h"
