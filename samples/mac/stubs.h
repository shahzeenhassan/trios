// Minimal declarations so the sample builds without Apple's SDK. They match AppKit's public interface.
#include <stdarg.h>
#include <stdbool.h>
typedef signed char BOOL; typedef double CGFloat; typedef long NSInteger; typedef unsigned long NSUInteger; typedef double NSTimeInterval;
#define YES 1
#define NO 0
#define nil ((id)0)
typedef struct{CGFloat x,y;}NSPoint; typedef struct{CGFloat width,height;}NSSize; typedef struct{NSPoint origin;NSSize size;}NSRect;
static inline NSRect NSMakeRect(CGFloat x,CGFloat y,CGFloat w,CGFloat h){NSRect r={{x,y},{w,h}};return r;} static inline NSPoint NSMakePoint(CGFloat x,CGFloat y){NSPoint p={x,y};return p;}
__attribute__((objc_root_class)) @interface NSObject { Class isa; } +(id)alloc; -(id)init; @end
@interface NSString:NSObject +(NSString*)stringWithFormat:(NSString*)f,...; -(const char*)UTF8String; -(NSUInteger)length; @end
@interface NSConstantString:NSString @end
@interface NSArray:NSObject -(NSUInteger)count; -(id)objectAtIndex:(NSUInteger)i; @end
@interface NSMutableArray:NSArray +(id)array; -(void)addObject:(id)o; -(void)removeAllObjects; @end
@interface NSNumber:NSObject +(NSNumber*)numberWithInt:(int)v; +(NSNumber*)numberWithDouble:(double)v; -(int)intValue; -(double)doubleValue; @end
@interface NSColor:NSObject +(NSColor*)colorWithCalibratedRed:(CGFloat)r green:(CGFloat)g blue:(CGFloat)b alpha:(CGFloat)a; +(NSColor*)whiteColor; +(NSColor*)darkGrayColor; -(void)set; @end
@interface NSFont:NSObject +(NSFont*)boldSystemFontOfSize:(CGFloat)s; +(NSFont*)systemFontOfSize:(CGFloat)s; @end
@interface NSEvent:NSObject -(NSPoint)locationInWindow; @end
@interface NSBezierPath:NSObject +(NSBezierPath*)bezierPath; +(NSBezierPath*)bezierPathWithOvalInRect:(NSRect)r; -(void)moveToPoint:(NSPoint)p; -(void)lineToPoint:(NSPoint)p; -(void)setLineWidth:(CGFloat)w; -(void)stroke; -(void)fill; @end
@interface NSView:NSObject -(id)initWithFrame:(NSRect)r; -(void)addSubview:(NSView*)v; -(NSRect)bounds; -(void)setNeedsDisplay:(BOOL)f; @end
@interface NSControl:NSView -(void)setTarget:(id)t; -(void)setAction:(SEL)s; -(void)setStringValue:(NSString*)s; -(NSString*)stringValue; -(double)doubleValue; -(void)setFont:(NSFont*)f; @end
@interface NSTextField:NSControl -(void)setBezeled:(BOOL)b; -(void)setEditable:(BOOL)b; -(void)setDrawsBackground:(BOOL)b; @end
@interface NSButton:NSControl -(void)setTitle:(NSString*)s; @end
@interface NSWindow:NSObject -(id)initWithContentRect:(NSRect)r styleMask:(NSUInteger)m backing:(NSUInteger)b defer:(BOOL)d; -(void)setTitle:(NSString*)s; -(NSView*)contentView; -(void)makeKeyAndOrderFront:(id)s; -(void)center; @end
@interface NSApplication:NSObject +(NSApplication*)sharedApplication; -(void)setDelegate:(id)d; -(void)run; -(BOOL)setActivationPolicy:(NSInteger)p; @end
extern void NSRectFill(NSRect); extern void NSLog(NSString*,...);
