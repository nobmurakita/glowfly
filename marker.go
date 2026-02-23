package main

/*
#include "bridge.h"
*/
import "C"

import "unsafe"

const (
	edgeThreshold = 1.0 // 画面端の判定距離（ピクセル）
	moveThreshold = 5.0 // 移動検知の閾値（ピクセル）
)

type marker struct {
	window   unsafe.Pointer
	size     float64
	interval float64
	// 設定
	idle  float64
	delay float64
	fade  float64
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

// tick は毎フレームのマーカー更新処理
func (m *marker) tick() {
	var mx, my C.double
	C.getMouseLocation(&mx, &my)
	x, y := float64(mx), float64(my)

	trigger := m.detectTrigger(x, y, getScreens())
	m.updateDisplay(trigger)
	if m.shown {
		m.follow(x, y)
	}
}

// detectTrigger はトリガー条件を判定し、追跡状態を更新する
func (m *marker) detectTrigger(x, y float64, screens []screenRect) bool {
	dx := x - m.prevX
	dy := y - m.prevY
	moved := dx*dx+dy*dy > moveThreshold*moveThreshold
	trigger := false
	active := moved || C.consumeMouseEvent() != 0

	// 長時間アイドル後の操作
	if active && m.idleTime >= m.idle {
		trigger = true
	}
	if active {
		m.idleTime = 0
	} else {
		m.idleTime += m.interval
	}

	// モニタ間移動
	screenIdx := screenIndexForPoint(screens, x, y)
	if screenIdx != m.prevScreenIdx && m.prevScreenIdx != -1 {
		trigger = true
	}

	// 画面端接触
	atEdge := isAtScreenEdge(screens, x, y)
	if atEdge && !m.wasAtEdge {
		trigger = true
	}

	if moved {
		m.prevX = x
		m.prevY = y
	}
	m.prevScreenIdx = screenIdx
	m.wasAtEdge = atEdge

	return trigger
}

// updateDisplay はトリガーに応じた表示・フェードアウトを制御する
func (m *marker) updateDisplay(trigger bool) {
	if trigger {
		if !m.shown {
			m.shown = true
			C.showWindow(m.window)
		}
		C.setWindowAlpha(m.window, 1.0)
		m.displayTimeLeft = m.delay
		m.fadeTimeLeft = m.fade
	}

	if m.shown {
		if m.displayTimeLeft > 0 {
			m.displayTimeLeft -= m.interval
		} else if m.fadeTimeLeft > 0 {
			m.fadeTimeLeft -= m.interval
			alpha := m.fadeTimeLeft / m.fade
			if alpha < 0 {
				alpha = 0
			}
			C.setWindowAlpha(m.window, C.double(alpha))
		} else {
			m.shown = false
			C.hideWindow(m.window)
		}
	}
}

// follow はウィンドウをカーソル位置に追従させる
func (m *marker) follow(x, y float64) {
	half := m.size / 2
	C.moveWindow(m.window, C.double(x-half), C.double(y-half))
}
