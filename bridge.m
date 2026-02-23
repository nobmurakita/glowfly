#import <Cocoa/Cocoa.h>
#include <CoreFoundation/CoreFoundation.h>
#include "bridge.h"

// --- CircleView ---

@interface CircleView : NSView
@property (nonatomic, retain) NSColor *circleColor;
@end

@implementation CircleView

- (void)drawRect:(NSRect)dirtyRect {
    [self.circleColor set];
    [[NSBezierPath bezierPathWithOvalInRect:self.bounds] fill];
}

@end

// --- アプリケーション ---

void* initApp(void) {
    NSApplication *app = [NSApplication sharedApplication];
    [app setActivationPolicy:NSApplicationActivationPolicyAccessory];
    return (void*)app;
}

void runApp(void* app) {
    [(NSApplication*)app run];
}

void stopApp(void) {
    dispatch_async(dispatch_get_main_queue(), ^{
        [NSApp stop:nil];
        // stop:はフラグを立てるだけなので、ダミーイベントでランループを回す
        NSEvent *event = [NSEvent otherEventWithType:NSEventTypeApplicationDefined
                                            location:NSMakePoint(0, 0)
                                       modifierFlags:0
                                           timestamp:0
                                        windowNumber:0
                                             context:nil
                                             subtype:0
                                               data1:0
                                               data2:0];
        [NSApp postEvent:event atStart:YES];
    });
}

// --- オーバーレイウィンドウ ---

void* createOverlayWindow(double size, double r, double g, double b, double a) {
    NSRect frame = NSMakeRect(0, 0, size, size);

    NSWindow *win = [[NSWindow alloc]
        initWithContentRect:frame
                  styleMask:NSWindowStyleMaskBorderless
                    backing:NSBackingStoreBuffered
                      defer:NO];
    [win setOpaque:NO];
    [win setBackgroundColor:[NSColor clearColor]];
    [win setHasShadow:NO];
    [win setLevel:NSScreenSaverWindowLevel];
    [win setIgnoresMouseEvents:YES];

    CircleView *view = [[CircleView alloc] initWithFrame:frame];
    view.circleColor = [NSColor colorWithSRGBRed:r green:g blue:b alpha:a];
    [win setContentView:view];

    // ウィンドウサーバーに登録してから非表示にする
    [win orderFront:nil];
    [win orderOut:nil];

    return (void*)win;
}

void showWindow(void* win) {
    [(NSWindow*)win orderFront:nil];
}

void hideWindow(void* win) {
    [(NSWindow*)win orderOut:nil];
}

void setWindowAlpha(void* win, double alpha) {
    [(NSWindow*)win setAlphaValue:alpha];
}

void moveWindow(void* win, double x, double y) {
    [(NSWindow*)win setFrameOrigin:NSMakePoint(x, y)];
}

// --- スクリーン情報 ---

void getMouseLocation(double* x, double* y) {
    NSPoint pt = [NSEvent mouseLocation];
    *x = pt.x;
    *y = pt.y;
}

int getScreenCount(void) {
    return (int)[[NSScreen screens] count];
}

void getScreenFrame(int index, double* x, double* y, double* w, double* h) {
    NSScreen *screen = [[NSScreen screens] objectAtIndex:index];
    NSRect frame = [screen frame];
    *x = frame.origin.x;
    *y = frame.origin.y;
    *w = frame.size.width;
    *h = frame.size.height;
}

// --- イベントモニター ---

static BOOL hadMouseEvent = NO;

void startEventMonitor(void) {
    NSEventMask mask = NSEventMaskScrollWheel |
                       NSEventMaskLeftMouseDown | NSEventMaskLeftMouseUp |
                       NSEventMaskRightMouseDown | NSEventMaskRightMouseUp |
                       NSEventMaskOtherMouseDown | NSEventMaskOtherMouseUp |
                       NSEventMaskPressure |
                       NSEventMaskMagnify | NSEventMaskSwipe |
                       NSEventMaskRotate | NSEventMaskGesture;
    [NSEvent addGlobalMonitorForEventsMatchingMask:mask handler:^(NSEvent *event) {
        (void)event;
        hadMouseEvent = YES;
    }];
}

int consumeMouseEvent(void) {
    if (hadMouseEvent) {
        hadMouseEvent = NO;
        return 1;
    }
    return 0;
}

// --- タイマー ---

extern void onTimerTick(void);

static void timerCallback(CFRunLoopTimerRef timer, void* info) {
    (void)timer;
    (void)info;
    onTimerTick();
}

void startTimer(double interval) {
    CFRunLoopTimerContext ctx = {0, NULL, NULL, NULL, NULL};
    CFRunLoopTimerRef timer = CFRunLoopTimerCreate(
        kCFAllocatorDefault,
        CFAbsoluteTimeGetCurrent() + interval,
        interval,
        0, 0,
        timerCallback,
        &ctx);
    CFRunLoopAddTimer(CFRunLoopGetMain(), timer, kCFRunLoopCommonModes);
    CFRelease(timer);
}
