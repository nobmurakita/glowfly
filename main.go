package main

/*
#cgo CFLAGS: -fno-objc-arc
#cgo LDFLAGS: -framework Cocoa
#include "bridge.h"
*/
import "C"

import (
	"fmt"
	"os"
	"os/signal"
	"runtime"
	"syscall"
	"unsafe"

	flag "github.com/spf13/pflag"
)

const interval = 1.0 / 60.0

var m marker

func init() {
	runtime.LockOSThread()
}

func main() {
	color := flag.StringP("color", "c", "#FF000080", "marker color in #RRGGBBAA format")
	size := flag.Float64P("size", "s", 80.0, "marker size in pixels")
	idle := flag.Float64P("idle", "i", 600.0, "idle threshold in seconds")
	delay := flag.Float64P("delay", "d", 1.0, "display duration in seconds")
	fade := flag.Float64P("fade", "f", 2.0, "fade-out duration in seconds")
	flag.Parse()

	r, g, b, a, err := parseColor(*color)
	if err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
	if *size <= 0 || *idle <= 0 || *delay < 0 || *fade < 0 {
		fmt.Fprintln(os.Stderr, "numeric flags must be positive values")
		os.Exit(1)
	}

	app := C.initApp()
	win := C.createOverlayWindow(C.double(*size), C.double(r), C.double(g), C.double(b), C.double(a))

	m = marker{
		window:        unsafe.Pointer(win),
		size:          *size,
		interval:      interval,
		idle:          *idle,
		delay:         *delay,
		fade:          *fade,
		prevScreenIdx: -1,
	}

	sig := make(chan os.Signal, 1)
	signal.Notify(sig, syscall.SIGINT, syscall.SIGTERM)
	go func() {
		<-sig
		C.stopApp()
	}()

	C.startEventMonitor()
	C.startTimer(C.double(interval))
	C.runApp(app)
}

// parseColor は#RRGGBBAA文字列を0.0〜1.0のRGBA値に変換する
func parseColor(s string) (r, g, b, a float64, err error) {
	if len(s) != 9 || s[0] != '#' {
		return 0, 0, 0, 0, fmt.Errorf("invalid color format (expected #RRGGBBAA): %s", s)
	}
	var ri, gi, bi, ai uint8
	_, err = fmt.Sscanf(s, "#%02X%02X%02X%02X", &ri, &gi, &bi, &ai)
	if err != nil {
		return 0, 0, 0, 0, fmt.Errorf("invalid color format (expected #RRGGBBAA): %s", s)
	}
	return float64(ri) / 255, float64(gi) / 255, float64(bi) / 255, float64(ai) / 255, nil
}

//export onTimerTick
func onTimerTick() { m.tick() }
