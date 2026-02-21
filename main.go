package main

/*
#cgo LDFLAGS: -framework Cocoa
#include "bridge.h"
*/
import "C"

import (
	"runtime"
	"unsafe"
)

// --- 定数 ---

const (
	windowSize    = 50.0
	timerInterval = 1.0 / 60.0

	idleThreshold   = 60.0 // アイドル判定の閾値（秒）
	displayDuration = 5.0  // フル表示の維持時間（秒）
	fadeDuration    = 2.0  // フェードアウトの時間（秒）
	edgeThreshold   = 1.0  // 画面端の判定距離（ピクセル）
	moveThreshold   = 0.5  // 移動検知の閾値（ピクセル）

	// NSApplication / NSWindow の定数
	activationPolicyAccessory = 2
	windowStyleMaskBorderless = 0
	backingStoreBuffered      = 2
	screenSaverWindowLevel    = 1000
)

// --- マーカー状態 ---

type markerState struct {
	window   unsafe.Pointer
	size     float64
	interval float64
	// 状態追跡
	prevX, prevY  float64
	idleTime      float64
	prevScreenIdx int
	wasAtEdge     bool
	// 表示制御
	shown           bool
	displayTimeLeft float64
	fadeTimeLeft    float64
}

var state markerState

// タイマーコールバックで使用するキャッシュ済みセレクタ
var (
	selOrderFront     C.SEL
	selOrderOut       C.SEL
	selSetAlphaValue  C.SEL
	selSetFrameOrigin C.SEL
)

func main() {
	runtime.LockOSThread()

	// セレクタのキャッシュ（60fpsコールバックでのCString生成を避ける）
	selOrderFront = sel("orderFront:")
	selOrderOut = sel("orderOut:")
	selSetAlphaValue = sel("setAlphaValue:")
	selSetFrameOrigin = sel("setFrameOrigin:")

	// 1. NSApplication取得・設定
	app := C.sendMsg(cls("NSApplication"), sel("sharedApplication"))
	C.sendMsg_long(app, sel("setActivationPolicy:"), activationPolicyAccessory)

	// 2. ボーダーレス透明ウィンドウ作成
	win := C.sendMsg(cls("NSWindow"), sel("alloc"))
	win = C.sendMsg_initWindow(win, sel("initWithContentRect:styleMask:backing:defer:"),
		0, 0, windowSize, windowSize,
		windowStyleMaskBorderless, backingStoreBuffered, C.int(0))

	// 3. 透明ウィンドウ設定
	C.sendMsg_bool(win, sel("setOpaque:"), C.int(0))
	C.sendMsg_id(win, sel("setBackgroundColor:"),
		C.sendMsg(cls("NSColor"), sel("clearColor")))
	C.sendMsg_bool(win, sel("setHasShadow:"), C.int(0))
	C.sendMsg_long(win, sel("setLevel:"), screenSaverWindowLevel)
	C.sendMsg_bool(win, sel("setIgnoresMouseEvents:"), C.int(1))

	// 4. CircleView作成・設置
	viewCls := C.createCircleViewClass(1.0, 0.0, 0.0, 0.3)
	view := C.sendMsg_rect(
		C.sendMsg(viewCls, sel("alloc")),
		sel("initWithFrame:"), 0, 0, windowSize, windowSize)
	C.sendMsg_id(win, sel("setContentView:"), view)

	// 5. ウィンドウをウィンドウサーバーに登録し、非表示で開始
	C.sendMsg_id(win, sel("orderFront:"), nil)
	C.sendMsg_id(win, sel("orderOut:"), nil)

	// 6. マーカー状態の初期化
	state = markerState{
		window:        unsafe.Pointer(win),
		size:          windowSize,
		interval:      timerInterval,
		prevScreenIdx: -1,
	}

	// 7. タイマー開始
	C.startTimer(C.double(timerInterval))

	// 8. イベントループ開始（ブロッキング）
	C.sendMsg(app, sel("run"))
}

// screenRect はスクリーンのフレーム情報
type screenRect struct {
	x, y, w, h float64
}

// getScreens は全スクリーンのフレーム情報を取得する
func getScreens() []screenRect {
	count := int(C.getScreenCount())
	screens := make([]screenRect, count)
	for i := range screens {
		var sx, sy, sw, sh C.double
		C.getScreenFrame(C.int(i), &sx, &sy, &sw, &sh)
		screens[i] = screenRect{float64(sx), float64(sy), float64(sw), float64(sh)}
	}
	return screens
}

// onTimerTick はCのCFRunLoopTimerから毎フレーム呼び出される
//
//export onTimerTick
func onTimerTick() {
	// マウス位置取得
	var mx, my C.double
	C.getMouseLocation(&mx, &my)
	x, y := float64(mx), float64(my)

	// スクリーン情報取得（フレームごとに1回）
	screens := getScreens()

	// 移動判定
	dx := x - state.prevX
	dy := y - state.prevY
	moved := dx*dx+dy*dy > moveThreshold*moveThreshold

	// トリガー判定
	trigger := false

	// 長時間アイドル後の移動
	if moved && state.idleTime >= idleThreshold {
		trigger = true
	}
	if moved {
		state.idleTime = 0
	} else {
		state.idleTime += state.interval
	}

	// モニタ間移動
	screenIdx := screenIndexForPoint(screens, x, y)
	if screenIdx != state.prevScreenIdx && state.prevScreenIdx != -1 {
		trigger = true
	}

	// 画面端接触
	atEdge := isAtScreenEdge(screens, x, y)
	if atEdge && !state.wasAtEdge {
		trigger = true
	}

	// トリガー発火時: 表示開始
	if trigger {
		if !state.shown {
			state.shown = true
			C.sendMsg_id(state.window, selOrderFront, nil)
		}
		C.sendMsg_double(state.window, selSetAlphaValue, C.double(1.0))
		state.displayTimeLeft = displayDuration
		state.fadeTimeLeft = fadeDuration
	}

	// 表示制御
	if state.shown {
		if state.displayTimeLeft > 0 {
			state.displayTimeLeft -= state.interval
		} else if state.fadeTimeLeft > 0 {
			state.fadeTimeLeft -= state.interval
			alpha := state.fadeTimeLeft / fadeDuration
			if alpha < 0 {
				alpha = 0
			}
			C.sendMsg_double(state.window, selSetAlphaValue, C.double(alpha))
		} else {
			state.shown = false
			C.sendMsg_id(state.window, selOrderOut, nil)
		}
	}

	// ウィンドウ位置更新（表示中のみ）
	if state.shown {
		half := state.size / 2
		C.sendMsg_point(state.window, selSetFrameOrigin,
			C.double(x-half), C.double(y-half))
	}

	// 状態保存
	state.prevX = x
	state.prevY = y
	state.prevScreenIdx = screenIdx
	state.wasAtEdge = atEdge
}

// screenIndexForPoint はカーソル座標を含むスクリーンのindexを返す（-1=なし）
func screenIndexForPoint(screens []screenRect, x, y float64) int {
	for i, s := range screens {
		if x >= s.x && x < s.x+s.w && y >= s.y && y < s.y+s.h {
			return i
		}
	}
	return -1
}

// isAtScreenEdge はカーソルがいずれかのスクリーンの端にいるか判定する
func isAtScreenEdge(screens []screenRect, x, y float64) bool {
	for _, s := range screens {
		left, right := s.x, s.x+s.w
		bottom, top := s.y, s.y+s.h
		if x-left < edgeThreshold || right-x < edgeThreshold ||
			y-bottom < edgeThreshold || top-y < edgeThreshold {
			return true
		}
	}
	return false
}

// cls はObjective-Cクラスを名前から取得する
func cls(name string) unsafe.Pointer {
	cs := C.CString(name)
	defer C.free(unsafe.Pointer(cs))
	return unsafe.Pointer(C.objc_getClass(cs))
}

// sel はセレクタを名前から取得する
func sel(name string) C.SEL {
	cs := C.CString(name)
	defer C.free(unsafe.Pointer(cs))
	return C.sel_registerName(cs)
}
