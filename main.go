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

const windowSize = 50.0

// cls はObjective-Cクラスを名前から取得する
func cls(name string) unsafe.Pointer {
	return unsafe.Pointer(C.objc_getClass(C.CString(name)))
}

// sel はセレクタを名前から取得する
func sel(name string) C.SEL {
	return C.sel_registerName(C.CString(name))
}

func main() {
	runtime.LockOSThread()

	// 1. NSApplication取得・設定
	app := C.sendMsg(cls("NSApplication"), sel("sharedApplication"))
	C.sendMsg_long(app, sel("setActivationPolicy:"), 2) // Accessory

	// 2. ボーダーレス透明ウィンドウ作成
	win := C.sendMsg(cls("NSWindow"), sel("alloc"))
	win = C.sendMsg_initWindow(win, sel("initWithContentRect:styleMask:backing:defer:"),
		0, 0, windowSize, windowSize, 0, 2, C.int(0))

	// 3. 透明ウィンドウ設定
	C.sendMsg_bool(win, sel("setOpaque:"), C.int(0))
	C.sendMsg_id(win, sel("setBackgroundColor:"),
		C.sendMsg(cls("NSColor"), sel("clearColor")))
	C.sendMsg_bool(win, sel("setHasShadow:"), C.int(0))
	C.sendMsg_long(win, sel("setLevel:"), 1000) // NSScreenSaverWindowLevel
	C.sendMsg_bool(win, sel("setIgnoresMouseEvents:"), C.int(1))

	// 4. CircleView作成・設置
	viewCls := C.createCircleViewClass(1.0, 0.0, 0.0, 0.3)
	view := C.sendMsg_4f(
		C.sendMsg(viewCls, sel("alloc")),
		sel("initWithFrame:"), 0, 0, windowSize, windowSize)
	C.sendMsg_id(win, sel("setContentView:"), view)

	// 5. 初期位置設定・表示
	var mx, my C.double
	C.getMouseLocation(&mx, &my)
	C.sendMsg_point(win, sel("setFrameOrigin:"),
		C.double(float64(mx)-windowSize/2),
		C.double(float64(my)-windowSize/2))
	C.sendMsg_id(win, sel("makeKeyAndOrderFront:"), nil)

	// 6. マウス追従タイマー開始
	C.startMouseTimer(win, windowSize, 1.0/60.0)

	// 7. イベントループ開始（ブロッキング）
	C.sendMsg(app, sel("run"))
}
