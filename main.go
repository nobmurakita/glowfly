package main

/*
#cgo CFLAGS: -fno-objc-arc
#cgo LDFLAGS: -framework Cocoa
#include "bridge.h"
*/
import "C"

import (
	"runtime"
	"unsafe"
)

const (
	windowSize    = 80.0
	timerInterval = 1.0 / 60.0

	idleThreshold   = 60.0 // アイドル判定の閾値（秒）
	displayDuration = 1.0  // フル表示の維持時間（秒）
	fadeDuration    = 2.0  // フェードアウトの時間（秒）
	edgeThreshold   = 1.0  // 画面端の判定距離（ピクセル）
	moveThreshold   = 0.5  // 移動検知の閾値（ピクセル）
)

var m marker

func main() {
	runtime.LockOSThread()

	app := C.initApp()
	win := C.createOverlayWindow(windowSize, 1.0, 0.0, 0.0, 0.5)

	m = marker{
		window:        unsafe.Pointer(win),
		size:          windowSize,
		interval:      timerInterval,
		prevScreenIdx: -1,
	}

	C.startTimer(C.double(timerInterval))
	C.runApp(app)
}

//export onTimerTick
func onTimerTick() { m.tick() }
