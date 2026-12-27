#include "stubs.h"
@interface Chart:NSView{ @public NSMutableArray*values; } @end
@implementation Chart
-(void)drawRect:(NSRect)d{ NSRect b=[self bounds]; [[NSColor whiteColor] set]; NSRectFill(b); int n=(int)[values count]; double max=1; for(int i=0;i<n;i++){double v=[[values objectAtIndex:i] doubleValue]; if(v>max)max=v;}
  for(int i=0;i<n;i++){ double v=[[values objectAtIndex:i] doubleValue],h=v/max*(b.size.height-20); [[NSColor colorWithCalibratedRed:0.25 green:0.5 blue:0.45+0.05*i alpha:1] set]; NSRectFill(NSMakeRect(10+i*36,0,28,h)); }
  [[NSColor darkGrayColor] set]; NSBezierPath*p=[NSBezierPath bezierPath]; [p setLineWidth:2]; [p moveToPoint:NSMakePoint(0,1)]; [p lineToPoint:NSMakePoint(b.size.width,1)]; [p stroke]; }
-(void)mouseDown:(NSEvent*)e{ NSPoint p=[e locationInWindow]; NSLog(@"chart clicked at %.0f, %.0f",p.x,p.y); }
@end
@interface App:NSObject{ NSWindow*win; NSTextField*field,*total; Chart*chart; double sum; } @end
@implementation App
-(NSTextField*)label:(NSString*)s at:(NSRect)r{ NSTextField*t=[[NSTextField alloc] initWithFrame:r]; [t setStringValue:s]; [t setBezeled:NO]; [t setEditable:NO]; [t setDrawsBackground:NO]; return t; }
-(NSButton*)button:(NSString*)s at:(NSRect)r act:(SEL)a{ NSButton*b=[[NSButton alloc] initWithFrame:r]; [b setTitle:s]; [b setTarget:self]; [b setAction:a]; return b; }
-(void)applicationDidFinishLaunching:(id)n{ win=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,420,300) styleMask:7 backing:2 defer:NO]; [win setTitle:@"Spending (Mac app)"]; NSView*v=[win contentView];
  [v addSubview:[self label:@"Amount" at:NSMakeRect(20,258,60,22)]]; field=[[NSTextField alloc] initWithFrame:NSMakeRect(84,256,120,26)]; [v addSubview:field];
  [v addSubview:[self button:@"Add" at:NSMakeRect(214,255,80,28) act:@selector(add:)]]; [v addSubview:[self button:@"Reset" at:NSMakeRect(300,255,80,28) act:@selector(reset:)]];
  total=[self label:@"Nothing yet" at:NSMakeRect(20,216,360,30)]; [total setFont:[NSFont boldSystemFontOfSize:20]]; [v addSubview:total];
  chart=[[Chart alloc] initWithFrame:NSMakeRect(20,20,380,180)]; chart->values=[NSMutableArray array]; [v addSubview:chart]; [win center]; [win makeKeyAndOrderFront:nil]; }
-(void)add:(id)s{ double x=[field doubleValue]; if(x<=0)return; sum+=x; [chart->values addObject:[NSNumber numberWithDouble:x]]; [total setStringValue:[NSString stringWithFormat:@"%lu items, total %.2f",[chart->values count],sum]]; [field setStringValue:@""]; [chart setNeedsDisplay:YES]; }
-(void)reset:(id)s{ sum=0; [chart->values removeAllObjects]; [total setStringValue:@"Nothing yet"]; [chart setNeedsDisplay:YES]; }
-(BOOL)applicationShouldTerminateAfterLastWindowClosed:(id)a{ return YES; }
@end
int main(void){ NSApplication*a=[NSApplication sharedApplication]; [a setActivationPolicy:0]; [a setDelegate:[[App alloc] init]]; [a run]; return 0; }
