#ifndef BRIDGE_H
#define BRIDGE_H

#include <objc/objc.h>
#include <objc/runtime.h>
#include <objc/message.h>
#include <CoreGraphics/CoreGraphics.h>

// objc_msgSend ラッパー（variadicのためcgoから直接呼び出せない）
void* sendMsg(void* self, SEL sel);
void  sendMsg_id(void* self, SEL sel, void* arg);
void  sendMsg_bool(void* self, SEL sel, int b);
void  sendMsg_long(void* self, SEL sel, long v);
void  sendMsg_double(void* self, SEL sel, double val);
void  sendMsg_point(void* self, SEL sel, double x, double y);
void* sendMsg_rect(void* self, SEL sel, double x, double y, double w, double h);
void* sendMsg_initWindow(void* self, SEL sel,
                         double x, double y, double w, double h,
                         unsigned long style, unsigned long backing, int defer_flag);

// ヘルパー関数
void  getMouseLocation(double* x, double* y);
void* createCircleViewClass(double r, double g, double b, double a);
int   getScreenCount(void);
void  getScreenFrame(int index, double* x, double* y, double* w, double* h);
void  startTimer(double interval);

#endif
