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

void sendMsg_double(void* self, SEL sel, double val) {
    ((void (*)(void*, SEL, double))objc_msgSend)(self, sel, val);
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

// --- 定数 ---

#define IDLE_THRESHOLD  60.0  // アイドル判定の閾値（秒）
#define DISPLAY_DURATION 5.0  // フル表示の維持時間（秒）
#define FADE_DURATION    2.0  // フェードアウトの時間（秒）
#define EDGE_THRESHOLD   1.0  // 画面端の判定距離（ピクセル）
#define MOVE_THRESHOLD   0.5  // 移動検知の閾値（ピクセル）

// --- タイマーコンテキスト ---

typedef struct {
    void* window;
    double size;
    double interval;
    // 状態追跡
    double prevX, prevY;    // 前フレームのカーソル位置
    double idleTime;        // カーソル停止時間（秒）
    int prevScreenIdx;      // 前フレームのスクリーンindex（-1=未初期化）
    int wasAtEdge;          // 前フレームで画面端だったか
    // 表示制御
    int shown;              // ウィンドウが表示中か
    double displayTimeLeft; // フル表示の残り時間
    double fadeTimeLeft;    // フェードの残り時間
} TimerContext;

static TimerContext g_timerCtx;

// カーソル座標を含むスクリーンのindexを返す（-1=なし）
static int getScreenIndexForPoint(double x, double y) {
    Class screenClass = objc_getClass("NSScreen");
    void* screens = ((void* (*)(void*, SEL))objc_msgSend)(
        (void*)screenClass, sel_registerName("screens"));
    long count = (long)((void* (*)(void*, SEL))objc_msgSend)(
        screens, sel_registerName("count"));

    CGPoint pt = {x, y};
    for (long i = 0; i < count; i++) {
        void* screen = ((void* (*)(void*, SEL, long))objc_msgSend)(
            screens, sel_registerName("objectAtIndex:"), i);
        CGRect frame = ((CGRect (*)(void*, SEL))objc_msgSend)(
            screen, sel_registerName("frame"));
        if (CGRectContainsPoint(frame, pt)) {
            return (int)i;
        }
    }
    return -1;
}

// カーソルがいずれかのスクリーンの端にいるか判定
static int isAtScreenEdge(double x, double y) {
    Class screenClass = objc_getClass("NSScreen");
    void* screens = ((void* (*)(void*, SEL))objc_msgSend)(
        (void*)screenClass, sel_registerName("screens"));
    long count = (long)((void* (*)(void*, SEL))objc_msgSend)(
        screens, sel_registerName("count"));

    for (long i = 0; i < count; i++) {
        void* screen = ((void* (*)(void*, SEL, long))objc_msgSend)(
            screens, sel_registerName("objectAtIndex:"), i);
        CGRect frame = ((CGRect (*)(void*, SEL))objc_msgSend)(
            screen, sel_registerName("frame"));

        double left   = CGRectGetMinX(frame);
        double right  = CGRectGetMaxX(frame);
        double bottom = CGRectGetMinY(frame);
        double top    = CGRectGetMaxY(frame);

        // スクリーン内またはごく近くにいるか
        if (x >= left - EDGE_THRESHOLD && x <= right + EDGE_THRESHOLD &&
            y >= bottom - EDGE_THRESHOLD && y <= top + EDGE_THRESHOLD) {
            if (x - left < EDGE_THRESHOLD || right - x < EDGE_THRESHOLD ||
                y - bottom < EDGE_THRESHOLD || top - y < EDGE_THRESHOLD) {
                return 1;
            }
        }
    }
    return 0;
}

static void timerCallback(CFRunLoopTimerRef timer, void* info) {
    (void)timer;
    TimerContext* ctx = (TimerContext*)info;

    // 1. マウス位置取得
    double mx, my;
    getMouseLocation(&mx, &my);

    // 2. 移動判定
    double dx = mx - ctx->prevX;
    double dy = my - ctx->prevY;
    int moved = (dx * dx + dy * dy) > (MOVE_THRESHOLD * MOVE_THRESHOLD);

    // 3. トリガー判定
    int trigger = 0;

    // 3a. 長時間アイドル後の移動
    if (moved && ctx->idleTime >= IDLE_THRESHOLD) {
        trigger = 1;
    }

    // 3b. アイドル時間更新
    if (moved) {
        ctx->idleTime = 0.0;
    } else {
        ctx->idleTime += ctx->interval;
    }

    // 3c. モニタ間移動
    int screenIdx = getScreenIndexForPoint(mx, my);
    if (screenIdx != ctx->prevScreenIdx && ctx->prevScreenIdx != -1) {
        trigger = 1;
    }

    // 3d. 画面端接触
    int atEdge = isAtScreenEdge(mx, my);
    if (atEdge && !ctx->wasAtEdge) {
        trigger = 1;
    }

    // 4. トリガー発火時: 表示開始
    if (trigger) {
        if (!ctx->shown) {
            ctx->shown = 1;
            sendMsg_id(ctx->window, sel_registerName("orderFront:"), NULL);
        }
        sendMsg_double(ctx->window, sel_registerName("setAlphaValue:"), 1.0);
        ctx->displayTimeLeft = DISPLAY_DURATION;
        ctx->fadeTimeLeft = FADE_DURATION;
    }

    // 5. 表示制御
    if (ctx->shown) {
        if (ctx->displayTimeLeft > 0) {
            ctx->displayTimeLeft -= ctx->interval;
        } else if (ctx->fadeTimeLeft > 0) {
            ctx->fadeTimeLeft -= ctx->interval;
            double alpha = ctx->fadeTimeLeft / FADE_DURATION;
            if (alpha < 0.0) alpha = 0.0;
            sendMsg_double(ctx->window, sel_registerName("setAlphaValue:"), alpha);
        } else {
            ctx->shown = 0;
            sendMsg_id(ctx->window, sel_registerName("orderOut:"), NULL);
        }
    }

    // 6. ウィンドウ位置更新（表示中のみ）
    if (ctx->shown) {
        double half = ctx->size / 2.0;
        sendMsg_point(ctx->window, sel_registerName("setFrameOrigin:"), mx - half, my - half);
    }

    // 7. 状態保存
    ctx->prevX = mx;
    ctx->prevY = my;
    ctx->prevScreenIdx = screenIdx;
    ctx->wasAtEdge = atEdge;
}

// CFRunLoopTimerを作成してマウス追従を開始
void startMouseTimer(void* window, double size, double interval) {
    g_timerCtx.window = window;
    g_timerCtx.size = size;
    g_timerCtx.interval = interval;
    // 状態の初期化
    g_timerCtx.prevX = 0.0;
    g_timerCtx.prevY = 0.0;
    g_timerCtx.idleTime = 0.0;
    g_timerCtx.prevScreenIdx = -1;
    g_timerCtx.wasAtEdge = 0;
    g_timerCtx.shown = 0;
    g_timerCtx.displayTimeLeft = 0.0;
    g_timerCtx.fadeTimeLeft = 0.0;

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
