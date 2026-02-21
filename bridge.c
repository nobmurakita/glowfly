#include "bridge.h"
#include <CoreFoundation/CoreFoundation.h>

// 構造体戻り値を objc_msgSend で直接受け取る箇所があるため arm64 専用
#if !defined(__aarch64__)
#error "This code requires arm64. x86_64 needs objc_msgSend_stret for struct returns."
#endif

// --- objc_msgSend ラッパー ---

void* sendMsg(void* self, SEL sel) {
    return ((void* (*)(void*, SEL))objc_msgSend)(self, sel);
}

void sendMsg_id(void* self, SEL sel, void* arg) {
    ((void (*)(void*, SEL, void*))objc_msgSend)(self, sel, arg);
}

void sendMsg_bool(void* self, SEL sel, int b) {
    ((void (*)(void*, SEL, BOOL))objc_msgSend)(self, sel, (BOOL)b);
}

void sendMsg_long(void* self, SEL sel, long v) {
    ((void (*)(void*, SEL, long))objc_msgSend)(self, sel, v);
}

void sendMsg_double(void* self, SEL sel, double val) {
    ((void (*)(void*, SEL, double))objc_msgSend)(self, sel, val);
}

void sendMsg_point(void* self, SEL sel, double x, double y) {
    CGPoint pt = {x, y};
    ((void (*)(void*, SEL, CGPoint))objc_msgSend)(self, sel, pt);
}

void* sendMsg_rect(void* self, SEL sel, double x, double y, double w, double h) {
    CGRect rect = {{x, y}, {w, h}};
    return ((void* (*)(void*, SEL, CGRect))objc_msgSend)(self, sel, rect);
}

void* sendMsg_initWindow(void* self, SEL sel,
                         double x, double y, double w, double h,
                         unsigned long style, unsigned long backing, int defer_flag) {
    CGRect rect = {{x, y}, {w, h}};
    return ((void* (*)(void*, SEL, CGRect, unsigned long, unsigned long, BOOL))objc_msgSend)(
        self, sel, rect, style, backing, defer_flag);
}

// --- ヘルパー関数 ---

// NSEvent.mouseLocation → (x, y) に分解
void getMouseLocation(double* x, double* y) {
    Class eventClass = objc_getClass("NSEvent");
    SEL mouseLocSel = sel_registerName("mouseLocation");
    CGPoint pt = ((CGPoint (*)(void*, SEL))objc_msgSend)((void*)eventClass, mouseLocSel);
    *x = pt.x;
    *y = pt.y;
}

// drawRect: のIMP -- 半透明円を描画
// context引数として色情報を保持する静的変数
static double g_circle_r, g_circle_g, g_circle_b, g_circle_a;

static void drawRectIMP(void* self, SEL sel, CGRect dirtyRect) {
    // NSColor colorWithSRGBRed:green:blue:alpha:
    Class colorClass = objc_getClass("NSColor");
    SEL colorSel = sel_registerName("colorWithSRGBRed:green:blue:alpha:");
    void* color = ((void* (*)(void*, SEL, double, double, double, double))objc_msgSend)(
        (void*)colorClass, colorSel, g_circle_r, g_circle_g, g_circle_b, g_circle_a);

    // [color set]
    ((void (*)(void*, SEL))objc_msgSend)(color, sel_registerName("set"));

    // self.bounds
    CGRect bounds = ((CGRect (*)(void*, SEL))objc_msgSend)(self, sel_registerName("bounds"));

    // NSBezierPath bezierPathWithOvalInRect:
    Class pathClass = objc_getClass("NSBezierPath");
    SEL ovalSel = sel_registerName("bezierPathWithOvalInRect:");
    void* oval = ((void* (*)(void*, SEL, CGRect))objc_msgSend)(
        (void*)pathClass, ovalSel, bounds);

    // [oval fill]
    ((void (*)(void*, SEL))objc_msgSend)(oval, sel_registerName("fill"));
}

// drawRect:をオーバーライドしたNSViewサブクラスを動的に作成
// 注意: 色はグローバル変数で保持するため、一度だけ呼び出すこと
void* createCircleViewClass(double r, double g, double b, double a) {
    g_circle_r = r;
    g_circle_g = g;
    g_circle_b = b;
    g_circle_a = a;

    Class nsView = objc_getClass("NSView");
    Class circleView = objc_allocateClassPair(nsView, "CircleView", 0);
    SEL drawRectSel = sel_registerName("drawRect:");
    // drawRect:のシグネチャ: void (id, SEL, CGRect)
    class_addMethod(circleView, drawRectSel, (IMP)drawRectIMP, "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
    objc_registerClassPair(circleView);
    return (void*)circleView;
}

// スクリーン数を返す
int getScreenCount(void) {
    Class screenClass = objc_getClass("NSScreen");
    void* screens = ((void* (*)(void*, SEL))objc_msgSend)(
        (void*)screenClass, sel_registerName("screens"));
    return (int)(long)((void* (*)(void*, SEL))objc_msgSend)(
        screens, sel_registerName("count"));
}

// 指定indexのスクリーンのフレームを返す
void getScreenFrame(int index, double* x, double* y, double* w, double* h) {
    Class screenClass = objc_getClass("NSScreen");
    void* screens = ((void* (*)(void*, SEL))objc_msgSend)(
        (void*)screenClass, sel_registerName("screens"));
    void* screen = ((void* (*)(void*, SEL, long))objc_msgSend)(
        screens, sel_registerName("objectAtIndex:"), (long)index);
    CGRect frame = ((CGRect (*)(void*, SEL))objc_msgSend)(
        screen, sel_registerName("frame"));
    *x = frame.origin.x;
    *y = frame.origin.y;
    *w = frame.size.width;
    *h = frame.size.height;
}

// Go側のエクスポート関数
extern void onTimerTick(void);

static void timerCallback(CFRunLoopTimerRef timer, void* info) {
    (void)timer;
    (void)info;
    onTimerTick();
}

// CFRunLoopTimerを作成してタイマーを開始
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
