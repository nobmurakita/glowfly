#ifndef BRIDGE_H
#define BRIDGE_H

// アプリケーション
void* initApp(void);
void  runApp(void* app);
void  stopApp(void);

// オーバーレイウィンドウ
void* createOverlayWindow(double size, double r, double g, double b, double a);
void  showWindow(void* win);
void  hideWindow(void* win);
void  setWindowAlpha(void* win, double alpha);
void  moveWindow(void* win, double x, double y);

// スクリーン情報
void  getMouseLocation(double* x, double* y);
int   getScreenCount(void);
void  getScreenFrame(int index, double* x, double* y, double* w, double* h);

// イベントモニター
void  startEventMonitor(void);
int   consumeMouseEvent(void);

// タイマー
void  startTimer(double interval);

#endif
