#include "bridge.h"
#include <CoreFoundation/CoreFoundation.h>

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

void sendMsg_point(void* self, SEL sel, double x, double y) {
    CGPoint pt = {x, y};
    ((void (*)(void*, SEL, CGPoint))objc_msgSend)(self, sel, pt);
}

void* sendMsg_4f(void* self, SEL sel, double a, double b, double c, double d) {
    return ((void* (*)(void*, SEL, double, double, double, double))objc_msgSend)(
        self, sel, a, b, c, d);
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
    // NSEvent.mouseLocationはNSPointを返す構造体戻り値
    // x86_64ではobjc_msgSend_stretが必要だが、arm64では不要
    // arm64専用: NSPointは16バイトでレジスタに収まるためobjc_msgSendで返せる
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

// タイマーコールバック -- マウス位置取得→ウィンドウ移動
typedef struct {
    void* window;
    double size;
} TimerContext;

static TimerContext g_timerCtx;

static void timerCallback(CFRunLoopTimerRef timer, void* info) {
    (void)timer;
    TimerContext* ctx = (TimerContext*)info;
    double mx, my;
    getMouseLocation(&mx, &my);
    double half = ctx->size / 2.0;
    sendMsg_point(ctx->window, sel_registerName("setFrameOrigin:"), mx - half, my - half);
}

// CFRunLoopTimerを作成してマウス追従を開始
void startMouseTimer(void* window, double size, double interval) {
    g_timerCtx.window = window;
    g_timerCtx.size = size;

    CFRunLoopTimerContext ctx = {0, &g_timerCtx, NULL, NULL, NULL};
    CFRunLoopTimerRef timer = CFRunLoopTimerCreate(
        kCFAllocatorDefault,
        CFAbsoluteTimeGetCurrent() + interval,
        interval,
        0, 0,
        timerCallback,
        &ctx);
    CFRunLoopAddTimer(CFRunLoopGetMain(), timer, kCFRunLoopCommonModes);
}
