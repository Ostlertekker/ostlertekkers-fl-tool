#import <Cocoa/Cocoa.h>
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

// Web-Ansichten (Video/GIF im Overlay) ohne eigenen Hintergrund zeichnen lassen
static void makeWebViewsTransparent (NSView* view)
{
    for (NSView* sub in [view subviews])
    {
        if ([NSStringFromClass ([sub class]) rangeOfString: @"WKWebView"].location != NSNotFound)
        {
            @try { [sub setValue: @NO forKey: @"drawsBackground"]; }
            @catch (NSException*) {}
        }
        makeWebViewsTransparent (sub);
    }
}

void Platform::makeOverlayWindow (juce::Component& overlay)
{
    if (auto* peer = overlay.getPeer())
    {
        NSView* view = (__bridge NSView*) peer->getNativeHandle();
        NSWindow* window = [view window];
        [window setIgnoresMouseEvents: YES];
        [window setHasShadow: NO];
        [window setLevel: NSFloatingWindowLevel];
        [window setCollectionBehavior: NSWindowCollectionBehaviorCanJoinAllSpaces
                                     | NSWindowCollectionBehaviorFullScreenAuxiliary
                                     | NSWindowCollectionBehaviorStationary
                                     | NSWindowCollectionBehaviorIgnoresCycle];
        makeWebViewsTransparent ([window contentView]);
    }
}
