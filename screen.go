package main

/*
#include "bridge.h"
*/
import "C"

// screenRect はスクリーンのフレーム情報
type screenRect struct {
	originX, originY float64
	width, height    float64
}

// getScreens は全スクリーンのフレーム情報を取得する（バッファを再利用）
var screensBuf []screenRect

func getScreens() []screenRect {
	count := int(C.getScreenCount())
	if cap(screensBuf) < count {
		screensBuf = make([]screenRect, count)
	}
	screensBuf = screensBuf[:count]
	for i := range screensBuf {
		var sx, sy, sw, sh C.double
		C.getScreenFrame(C.int(i), &sx, &sy, &sw, &sh)
		screensBuf[i] = screenRect{
			originX: float64(sx), originY: float64(sy),
			width: float64(sw), height: float64(sh),
		}
	}
	return screensBuf
}

// screenIndexForPoint はカーソル座標を含むスクリーンのindexを返す（-1=なし）
func screenIndexForPoint(screens []screenRect, x, y float64) int {
	for i, s := range screens {
		if x >= s.originX && x < s.originX+s.width &&
			y >= s.originY && y < s.originY+s.height {
			return i
		}
	}
	return -1
}

// isAtScreenEdge はカーソルがいずれかのスクリーンの端にいるか判定する
func isAtScreenEdge(screens []screenRect, x, y float64) bool {
	for _, s := range screens {
		left, right := s.originX, s.originX+s.width
		bottom, top := s.originY, s.originY+s.height
		// このスクリーンの近傍にいなければスキップ
		if x < left-edgeThreshold || x > right+edgeThreshold ||
			y < bottom-edgeThreshold || y > top+edgeThreshold {
			continue
		}
		if x-left <= edgeThreshold || right-x <= edgeThreshold ||
			y-bottom <= edgeThreshold || top-y <= edgeThreshold {
			return true
		}
	}
	return false
}
