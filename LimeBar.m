// LimeBar 1.3.1. Hand-operated progress only: no polling or global event taps.
#if defined(BAR_CROSS)
#import "Declarations.h"
#else
#import <Cocoa/Cocoa.h>
#endif
#include <math.h>
static NSColor *rgb(unsigned int hex,double alpha) {
    return [NSColor colorWithSRGBRed:((hex>>16)&255)/255.0 green:((hex>>8)&255)/255.0
                                blue:(hex&255)/255.0 alpha:alpha];
}
static NSBezierPath *shape(double x,double y,double w,double h,double r) {
    if(r>w*0.5) r=w*0.5;
    if(r>h*0.5) r=h*0.5;
    return [NSBezierPath bezierPathWithRoundedRect:NSMakeRect(x,y,w,h) xRadius:r yRadius:r];
}
static void block(double x,double y,double w,double h,double r,unsigned int color,double alpha) {
    [rgb(color,alpha) setFill];
    [shape(x,y,w,h,r) fill];
}
static void startClip(double w,double h) {
    [NSGraphicsContext saveGraphicsState];
    [[NSBezierPath bezierPathWithRect:NSMakeRect(0,0,w,h)] addClip];
}
static void endClip(void) { [NSGraphicsContext restoreGraphicsState]; }
#define LIME_DRAWING 1
#include "Session.h"
#include <stdlib.h>

static NSUserDefaults *prefs(void) { return [NSUserDefaults standardUserDefaults]; }
static NSString *const sessionKey=@"LimeBar.OpenWindows.v1";
static NSString *const fields[FieldCount]={
    @"Progress",@"Length",@"Thickness",@"TintRGB",@"Style",@"QuarterTurns",
    @"PositionX",@"PositionY"
};
static StoredBar readRecord(NSDictionary *row) {
    StoredBar result=blankRecord();
    for (int i=0;i<FieldCount;i++) {
        id value=[row objectForKey:fields[i]];
        if([value respondsToSelector:@selector(doubleValue)]) {
            double v=[value doubleValue];
            if (isfinite(v)) result.fields[i]=v;
        }
    }
    return result;
}
static NSDictionary *savedRecord(StoredBar record) {
    NSMutableDictionary *row=[NSMutableDictionary dictionary];
    for(int i=0;i<FieldCount;i++){
        double v=record.fields[i];
        if(isfinite(v)) [row setObject:[NSNumber numberWithDouble:v] forKey:fields[i]];
    }
    return row;
}
// Read the 1.0–1.2 keys just once. An intentionally empty session must not
// resurrect an old marker when the last open one has been removed.
static StoredBar legacyOrBlank(void) {
    NSMutableDictionary *row=[NSMutableDictionary dictionary];
    BOOL existing=NO;
    for(int i=0;i<FieldCount;i++){
        id v=[prefs() objectForKey:fields[i]];
        if([v respondsToSelector:@selector(doubleValue)]) {
            [row setObject:v forKey:fields[i]];
            existing=YES;
        }
    }
    StoredBar result=readRecord(row);
    if(existing && ![row objectForKey:@"Progress"]) result.fields[StepValue]=InitialValue;
    return result;
}
static BarFrame box(NSRect f) {
    return (BarFrame){f.origin.x,f.origin.y,f.size.width,f.size.height};
}
static NSRect nsRect(BarFrame b) { return NSMakeRect(b.x,b.y,b.w,b.h); }
static NSScreen *displayAt(NSPoint point) {
    NSArray *screens = [NSScreen screens];
    for (NSUInteger i=0; i<[screens count]; i++) {
        NSScreen *screen = [screens objectAtIndex:i];
        BarFrame f = box([screen frame]);
        if (point.x>=f.x && point.x<f.x+f.w && point.y>=f.y && point.y<f.y+f.h) return screen;
    }
    return nil;
}
static NSPoint centerOf(NSRect f) {
    return NSMakePoint(f.origin.x+f.size.width*0.5,f.origin.y+f.size.height*0.5);
}
static NSScreen *savedDisplay(StoredBar record) {
    double x=record.fields[OriginX], y=record.fields[OriginY];
    if(!isfinite(x)||!isfinite(y)) return nil;
    LimeModel m=modelFromRecord(record);
    return displayAt(NSMakePoint(x+outerW(m.size,m.turns)/2,y+outerH(m.size,m.turns)/2));
}
static NSRect contained(NSPoint p,BarSize size,int turn,NSRect area) {
    double w=outerW(size,turn),h=outerH(size,turn);
    double x=clampBar(p.x,area.origin.x,area.origin.x+area.size.width-w);
    double y=clampBar(p.y,area.origin.y,area.origin.y+area.size.height-h);
    return NSMakeRect(x,y,w,h);
}
static BarSize fitDisplay(BarSize s,int t,NSRect f) {
    double w=f.size.width-2*Margin,h=f.size.height-2*Margin;
    return fitSize(s,(t&1)?h:w,(t&1)?w:h);
}

// Old systems do not have the diagonal frame cursors. Supply two small vector cursors.
static NSCursor *diagonal(BOOL rising) {
    static NSCursor *risingCursor, *fallingCursor;
    if (rising && risingCursor) return risingCursor;
    if (!rising && fallingCursor) return fallingCursor;
    NSImage *image=[[NSImage alloc] initWithSize:(NSSize){24,24}];
    [image lockFocus];
    NSBezierPath *path=[NSBezierPath bezierPath];
    double y1=rising?5:19, y2=24-y1;
    [path moveToPoint:NSMakePoint(5,y1)]; [path lineToPoint:NSMakePoint(19,y2)];
    [path moveToPoint:NSMakePoint(5,12)]; [path lineToPoint:NSMakePoint(5,y1)];
    [path lineToPoint:NSMakePoint(12,y1)];
    [path moveToPoint:NSMakePoint(19,12)]; [path lineToPoint:NSMakePoint(19,y2)];
    [path lineToPoint:NSMakePoint(12,y2)];
    [rgb(0xffffff,1) setStroke]; [path setLineWidth:4]; [path stroke];
    [rgb(0x151616,1) setStroke]; [path setLineWidth:2]; [path stroke];
    [image unlockFocus];
    NSCursor *cursor=[[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(12,12)];
    if(rising) risingCursor=cursor; else fallingCursor=cursor;
    return cursor;
}
static NSCursor *edgeCursor(int edge) {
    if((edge&(BarWest|BarEast)) && (edge&(BarNorth|BarSouth)))
        return diagonal(edge==(BarNorth|BarEast)||edge==(BarSouth|BarWest));
    return edge&(BarWest|BarEast)?[NSCursor resizeLeftRightCursor]:[NSCursor resizeUpDownCursor];
}

@interface LimePanel : NSPanel
@end
@implementation LimePanel
- (BOOL)canBecomeKeyWindow { return NO; }
- (BOOL)canBecomeMainWindow { return NO; }
@end

@class LimeView;
@interface LimeApp : NSObject <NSApplicationDelegate> {
    NSMutableArray *panels;
    BOOL ready;
    NSUInteger pendingOpens;
}
- (void)addOne;
- (BOOL)raiseBar:(NSWindow *)window;
- (void)lowerBar:(NSWindow *)window;
- (void)placeInStack:(NSWindow *)window;
- (void)saveSession;
- (void)removeBar:(LimeView *)view;
- (NSRect)placeNew:(NSRect)f onScreen:(NSScreen *)screen excluding:(NSWindow *)excluded cascade:(BOOL)cascade;
@end
static LimeApp *manager(void) { return (LimeApp *)[[NSApplication sharedApplication] delegate]; }
// There is one system color panel per process, independent of the number of bars.
static LimeView *pickerOwner;

enum DragMode { Idle, Sliding, Moving, Resizing, Selecting };
@interface LimeView : NSView {
    LimeModel model;
    double offset;
    int activeEdge, hoverEdge;
    NSMenuItem *styles[4];
    BarFrame start, limits;
    NSPoint anchor, pivot;
    BOOL hasPivot;
    enum DragMode mode;
}
- (instancetype)initWithModel:(LimeModel)settings;
- (NSDictionary *)snapshot;
- (void)detachPicker;
- (void)adjustForDisplay;
@end

@implementation LimeView
- (NSMenuItem *)addTo:(NSMenu *)menu title:(NSString *)title action:(SEL)selector {
    NSMenuItem *item=[menu addItemWithTitle:title action:selector keyEquivalent:@""];
    [item setTarget:self];
    return item;
}
- (void)buildMenu {
    NSMenu *menu=[[NSMenu alloc] initWithTitle:@"小绿条"];
    [self addTo:menu title:@"新增一条" action:@selector(newBar:)];
    [menu addItem:[NSMenuItem separatorItem]];
    [self addTo:menu title:@"进度条颜色…" action:@selector(chooseColor:)];
    NSMenuItem *appearance=[menu addItemWithTitle:@"外观" action:NULL keyEquivalent:@""];
    NSMenu *choices=[[NSMenu alloc] initWithTitle:@"外观"];
    NSString *names[4]={@"纸带",@"胶囊",@"细尺",@"原图灰框"};
    int order[4]={0,1,3,2};
    for(int slot=0;slot<4;slot++){
        int i=order[slot];
        styles[i]=[self addTo:choices title:names[i] action:@selector(changeStyle:)];
        [styles[i] setTag:i]; [styles[i] setState:i==model.style?1:0];
    }
    [choices addItem:[NSMenuItem separatorItem]];
    [self addTo:choices title:@"恢复初始绿色" action:@selector(resetColor:)];
    [appearance setSubmenu:choices];
    [menu addItem:[NSMenuItem separatorItem]];
    [self addTo:menu title:@"逆时针旋转 90°" action:@selector(turnLeft:)];
    [self addTo:menu title:@"顺时针旋转 90°" action:@selector(turnRight:)];
    [self addTo:menu title:@"恢复默认尺寸" action:@selector(resetSize:)];
    [menu addItem:[NSMenuItem separatorItem]];
    [self addTo:menu title:@"移到最底层" action:@selector(sendDown:)];
    [self addTo:menu title:@"关闭这一条" action:@selector(closeBar:)];
    NSMenuItem *quit=[menu addItemWithTitle:@"退出小绿条" action:@selector(terminate:) keyEquivalent:@""];
    [quit setTarget:[NSApplication sharedApplication]];
    [self setMenu:menu];
}
- (void)newBar:(id)sender { [manager() addOne]; }
- (void)sendDown:(id)sender { [manager() lowerBar:[self window]]; }
- (void)closeBar:(id)sender { [manager() removeBar:self]; }
- (instancetype)initWithModel:(LimeModel)settings {
    NSRect frame=NSMakeRect(0,0,outerW(settings.size,settings.turns),outerH(settings.size,settings.turns));
    if ((self=[super initWithFrame:frame])) {
        model=settings;
        [self buildMenu];
        // ActiveAlways covers the non-key desktop panel, including when Finder has focus.
        NSUInteger flags=NSTrackingMouseEnteredAndExited|NSTrackingMouseMoved|NSTrackingActiveAlways|NSTrackingInVisibleRect;
        [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:frame options:flags owner:self userInfo:nil]];
        [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:frame
                       options:NSTrackingCursorUpdate|NSTrackingActiveInActiveApp|NSTrackingInVisibleRect
                         owner:self userInfo:nil]];
    }
    return self;
}
- (NSDictionary *)snapshot {
    NSPoint p=[[self window] frame].origin;
    return savedRecord(recordFromModel(model,p.x,p.y));
}
- (void)adjustForDisplay {
    NSWindow *window=[self window];
    NSRect f=[window frame];
    NSScreen *s=displayAt(centerOf(f));
    BOOL displaced=!s;
    if(!s) s=[window screen]?:[NSScreen mainScreen];
    if(!s) return;
    NSRect area=[s visibleFrame];
    model.size=fitDisplay(model.size,model.turns,area);
    hasPivot=NO;
    NSRect next=contained(f.origin,model.size,model.turns,area);
    if(displaced) next=[manager() placeNew:next onScreen:s excluding:window cascade:NO];
    [window setFrame:next display:YES];
    [self setNeedsDisplay:YES];
}
- (void)detachPicker {
    if(pickerOwner!=self) return;
    NSColorPanel *picker=[NSColorPanel sharedColorPanel];
    pickerOwner=nil;
    [picker setTarget:nil];
    [picker setAction:NULL];
    [picker orderOut:nil];
}
- (void)chooseColor:(id)sender {
    NSColorPanel *picker=[NSColorPanel sharedColorPanel];
    pickerOwner=nil;
    [picker setTarget:nil];
    [picker setAction:NULL];
    [picker setShowsAlpha:NO];
    [picker setColor:rgb(model.tint,1)];
    [picker setContinuous:YES];
    pickerOwner=self;
    [picker setTarget:self];
    [picker setAction:@selector(pickedColor:)];
    NSApplication *app=[NSApplication sharedApplication];
    #if defined(BAR_CROSS) || (defined(__MAC_OS_X_VERSION_MAX_ALLOWED) && __MAC_OS_X_VERSION_MAX_ALLOWED >= 140000)
    if([app respondsToSelector:@selector(activate)]) [app activate];
    else
#endif
        [app activateIgnoringOtherApps:YES];
    [picker makeKeyAndOrderFront:nil];
    [picker orderFrontRegardless];
}
- (void)pickedColor:(NSColorPanel *)sender {
    if(pickerOwner!=self) return;
    NSColor *c=[[sender color] colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
    if(!c) return;
    unsigned int red=(unsigned int)round(clampBar([c redComponent],0,1)*255);
    unsigned int green=(unsigned int)round(clampBar([c greenComponent],0,1)*255);
    unsigned int blue=(unsigned int)round(clampBar([c blueComponent],0,1)*255);
    model.tint=(red<<16)|(green<<8)|blue;
    [manager() saveSession];
    [self setNeedsDisplay:YES];
}
- (void)resetColor:(id)sender {
    model.tint=DefaultTint;
    [manager() saveSession];
    if(pickerOwner==self) {
        NSColorPanel *picker=[NSColorPanel sharedColorPanel];
        [picker setTarget:nil];
        [picker setColor:rgb(model.tint,1)];
        [picker setTarget:self];
    }
    [self setNeedsDisplay:YES];
}
- (void)changeStyle:(NSMenuItem *)item {
    model.style=(int)([item tag]&3);
    for (int i=0;i<4;i++) [styles[i] setState:i==model.style?1:0];
    [manager() saveSession];
    [self setNeedsDisplay:YES];
}
- (BOOL)isOpaque { return NO; }
- (BOOL)acceptsFirstMouse:(NSEvent *)event { return YES; }
- (BOOL)shouldDelayWindowOrderingForEvent:(NSEvent *)event { return YES; }
- (BOOL)mouseDownCanMoveWindow { return NO; }
- (NSPoint)railPoint:(NSPoint)p {
    BarMatrix m=mapping(model.size,model.turns);
    return NSMakePoint(localX(m,p.x,p.y),localY(m,p.x,p.y));
}
- (void)drawRect:(NSRect)dirtyRect {
    // Erase the old round corners and grip when style or aspect ratio changes.
    [[NSColor clearColor] setFill];
    NSRectFillUsingOperation([self bounds],NSCompositingOperationCopy);
    [NSGraphicsContext saveGraphicsState];
    BarMatrix m=mapping(model.size,model.turns);
    NSAffineTransform *orientation=[NSAffineTransform transform];
    [orientation setTransformStruct:(NSAffineTransformStruct){m.a,m.b,m.c,m.d,m.tx,m.ty}];
    [orientation concat];
    paintDesign(model.style,model.size.length,model.size.thickness,model.progress,model.tint,mode==Sliding);
    [NSGraphicsContext restoreGraphicsState];
    if (hoverEdge) {
        double w=outerW(model.size,model.turns), h=outerH(model.size,model.turns);
        double x=hoverEdge&BarWest?Margin+1:(hoverEdge&BarEast?w-Margin-1:w/2);
        double y=hoverEdge&BarSouth?Margin+1:(hoverEdge&BarNorth?h-Margin-1:h/2);
        int side=(hoverEdge&(BarWest|BarEast)), end=(hoverEdge&(BarNorth|BarSouth));
        double a=side?(end?5:2):smaller(24,w*0.28);
        double b=end?(side?5:2):smaller(24,h*0.28);
        block(x-a/2-0.8,y-b/2-0.8,a+1.6,b+1.6,3.5,0xffffff,0.85);
        block(x-a/2,y-b/2,a,b,3,0x25362d,0.88);
    }
}
- (void)hotEdge:(int)edge {
    if(hoverEdge!=edge){
        hoverEdge=edge;
        [self setNeedsDisplay:YES];
    }
}
- (void)showCursorAt:(NSPoint)location option:(BOOL)option {
    int hit=0;
    NSCursor *cursor=[NSCursor arrowCursor];
    if(mode==Resizing) {
        hit=activeEdge;
        cursor=edgeCursor(hit);
    } else if(mode==Moving || mode==Sliding) {
        cursor=[NSCursor closedHandCursor];
    } else if(location.x>=0 && location.y>=0 &&
              location.x<=outerW(model.size,model.turns) && location.y<=outerH(model.size,model.turns)) {
        if(option) cursor=[NSCursor openHandCursor];
        else {
            hit=edgeHit(location.x,location.y,model.size,model.turns);
            NSPoint p=[self railPoint:location];
            if(hit) cursor=edgeCursor(hit);
            else if(onGrip(model.style,model.size,p.x,p.y,model.progress)) cursor=[NSCursor openHandCursor];
            else cursor=[NSCursor pointingHandCursor];
        }
    }
    [self hotEdge:hit];
    [cursor set];
}
- (void)cursorUpdate:(NSEvent *)e {
    [self showCursorAt:[e locationInWindow] option:([e modifierFlags]&NSEventModifierFlagOption)!=0];
}
- (void)mouseEntered:(NSEvent *)e { [self cursorUpdate:e]; }
- (void)mouseMoved:(NSEvent *)e { [self cursorUpdate:e]; }
- (void)mouseExited:(NSEvent *)e {
    if(mode==Idle) {
        [self hotEdge:0];
        [[NSCursor arrowCursor] set];
    }
}
- (void)updateAroundCenter {
    NSWindow *window=[self window];
    NSScreen *screen=[window screen]?:[NSScreen mainScreen];
    NSRect area=[screen visibleFrame];
    if(!hasPivot){pivot=centerOf([window frame]);hasPivot=YES;}
    model.size=fitDisplay(model.size,model.turns,area);
    NSPoint pos=NSMakePoint(round(pivot.x-outerW(model.size,model.turns)/2),round(pivot.y-outerH(model.size,model.turns)/2));
    [self hotEdge:0];
    [window setFrame:contained(pos,model.size,model.turns,area) display:YES];
    [self setNeedsDisplay:YES];
    [manager() saveSession];
    [manager() placeInStack:window];
}
- (void)resetSize:(id)sender {
    model.size=(BarSize){DefaultL,DefaultH};
    [self updateAroundCenter];
}
- (void)turnLeft:(id)sender { model.turns=(model.turns+1)&3; [self updateAroundCenter]; }
- (void)turnRight:(id)sender { model.turns=(model.turns+3)&3; [self updateAroundCenter]; }
- (void)saveProgress {
    [manager() saveSession];
    NSAccessibilityPostNotification(self,NSAccessibilityValueChangedNotification);
}
- (void)finishDrag {
    if(mode==Sliding) [self saveProgress];
    if(mode==Moving || mode==Resizing) [manager() saveSession];
    mode=Idle;
    activeEdge=0;
    [self hotEdge:0];
    [self setNeedsDisplay:YES];
    [manager() placeInStack:[self window]];
}
- (void)contextClick:(NSEvent *)event {
    if(mode!=Idle) [self finishDrag];
    [self hotEdge:0];
    [[NSCursor arrowCursor] set];
    // A menu command can close this very window. Keep it alive until tracking
    // ends, and never order a closed panel back onto the screen.
    __attribute__((objc_precise_lifetime)) NSWindow *tracked=[self window];
    [manager() raiseBar:tracked];
    [NSMenu popUpContextMenu:[self menu] withEvent:event forView:self];
    if([tracked isVisible]) [manager() placeInStack:tracked];
}
- (void)rightMouseDown:(NSEvent *)event { [self contextClick:event]; }
- (void)mouseDown:(NSEvent *)event {
    [[NSApplication sharedApplication] preventWindowOrdering];
    if([event modifierFlags]&NSEventModifierFlagControl) {
        [self contextClick:event];
        return;
    }
    BOOL revealed=[manager() raiseBar:[self window]];
    NSPoint mouse=[event locationInWindow];
    NSPoint p=[self railPoint:mouse];
    BOOL option=([event modifierFlags]&NSEventModifierFlagOption)!=0;
    BOOL held=onGrip(model.style,model.size,p.x,p.y,model.progress);
    activeEdge=edgeHit(mouse.x,mouse.y,model.size,model.turns);
    if(!option && [event clickCount]==2 && (held || activeEdge)) {
        mode=Idle;
        activeEdge=0;
        [self turnLeft:nil];
        [[NSCursor arrowCursor] set];
        return;
    }
    if(option || activeEdge) {
        NSWindow *window=[self window];
        mode=option?Moving:Resizing;
        start=box([window frame]);
        anchor=[window convertPointToScreen:mouse];
        NSScreen *s=[window screen]?:[NSScreen mainScreen];
        limits=box([s visibleFrame]);
    } else {
        // An exposed strip can be clicked to select a covered bar without
        // moving its handle. Dragging still starts immediately on the grip.
        mode=revealed && !held?Selecting:Sliding;
        if(mode==Selecting) anchor=mouse;
        offset=held?p.x-knobX(model.style,model.size.length,model.progress):0;
        if(!held && mode==Sliding) model.progress=fromX(model.style,model.size,p.x,0);
        [self setNeedsDisplay:YES];
    }
    [self showCursorAt:mouse option:option];
}
- (void)updateDrag:(NSEvent *)event {
    NSPoint local=[event locationInWindow];
    if(mode==Selecting){
        if(fabs(local.x-anchor.x)<3 && fabs(local.y-anchor.y)<3) return;
        mode=Sliding;
    }
    if(mode==Sliding) {
        model.progress=fromX(model.style,model.size,[self railPoint:local].x,offset);
        [self setNeedsDisplay:YES];
        return;
    }
    if(mode!=Resizing && mode!=Moving) return;
    NSWindow *window=[self window];
    NSPoint mouse=[window convertPointToScreen:local];
    double dx=mouse.x-anchor.x, dy=mouse.y-anchor.y;
    if(mode==Moving) {
        NSScreen *screen=displayAt(mouse)?:[window screen]?:[NSScreen mainScreen];
        NSRect area=[screen visibleFrame];
        NSPoint p=NSMakePoint(round(start.x+dx),round(start.y+dy));
        BarSize next=fitDisplay(model.size,model.turns,area);
        NSRect f=contained(p,next,model.turns,area);
        if(next.length!=model.size.length || next.thickness!=model.size.thickness) {
            model.size=next;
            [window setFrame:f display:YES];
            [self setNeedsDisplay:YES];
        } else [window setFrameOrigin:f.origin];
        hasPivot=NO;
    } else {
        BarFrame f=stretch(start,limits,activeEdge,dx,dy,model.turns);
        model.size=(BarSize){((model.turns&1)?f.h:f.w)-2*Margin,((model.turns&1)?f.w:f.h)-2*Margin};
        if(f.w!=start.w || f.h!=start.h) hasPivot=NO;
        [window setFrame:nsRect(f) display:YES];
        [self setNeedsDisplay:YES];
        [edgeCursor(activeEdge) set];
    }
}
- (void)mouseDragged:(NSEvent *)event { [self updateDrag:event]; }
- (void)mouseUp:(NSEvent *)event {
    if(mode==Idle) return;
    [self updateDrag:event];
    [self finishDrag];
    [self showCursorAt:[[self window] mouseLocationOutsideOfEventStream]
                option:([event modifierFlags]&NSEventModifierFlagOption)!=0];
}
- (BOOL)isAccessibilityElement { return YES; }
- (NSString *)accessibilityRole { return NSAccessibilitySliderRole; }
- (NSString *)accessibilityLabel { return @"手动进度"; }
- (id)accessibilityValue { return [NSNumber numberWithDouble:round(model.progress*100)]; }
- (id)accessibilityMinValue { return [NSNumber numberWithDouble:0]; }
- (id)accessibilityMaxValue { return [NSNumber numberWithDouble:100]; }
- (void)setAccessibilityValue:(id)value {
    if(![value respondsToSelector:@selector(doubleValue)]) return;
    model.progress=barValue([value doubleValue]/100.);
    [self saveProgress];
    [self setNeedsDisplay:YES];
}
- (BOOL)accessibilityPerformIncrement {
    [self setAccessibilityValue:[NSNumber numberWithDouble:model.progress*100+1]]; return YES;
}
- (BOOL)accessibilityPerformDecrement {
    [self setAccessibilityValue:[NSNumber numberWithDouble:model.progress*100-1]]; return YES;
}
@end


@implementation LimeApp
// The array runs from back to front. Only change relative order within the
// desktop group. Serialize in this same order to restore intentional overlap.
- (void)placeInStack:(NSWindow *)window {
    NSUInteger n=[panels count];
    if(!n || [panels objectAtIndex:n-1]!=window) return;
    if(n>1) {
        NSWindow *below=[panels objectAtIndex:n-2];
        NSInteger number=[below windowNumber];
        if(number>0) { [window orderWindow:NSWindowAbove relativeTo:number]; return; }
    }
    [window orderBack:nil];
}
- (BOOL)raiseBar:(NSWindow *)window {
    NSUInteger n=[panels count];
    if(!window || n<2 || [panels objectAtIndex:n-1]==window || ![panels containsObject:window]) return NO;
    BOOL covered=NO;
    BarFrame f=box([window frame]);
    for(NSUInteger i=n;i>0;i--){
        NSWindow *other=[panels objectAtIndex:i-1];
        if(other==window) break;
        if(sharedArea(f,box([other frame]))>0) covered=YES;
    }
    __attribute__((objc_precise_lifetime)) NSWindow *kept=window;
    [panels removeObjectIdenticalTo:kept];
    [panels addObject:kept];
    [self placeInStack:window];
    [self saveSession];
    return covered;
}
- (void)lowerBar:(NSWindow *)window {
    if(!window || [panels count]<2 || ![panels containsObject:window]) return;
    __attribute__((objc_precise_lifetime)) NSWindow *kept=window;
    [panels removeObjectIdenticalTo:kept];
    [panels insertObject:kept atIndex:0];
    [window orderBack:nil];
    [self saveSession];
}
- (void)saveSession {
    if(!ready) return;
    NSMutableArray *records=[NSMutableArray array];
    for(NSUInteger i=0;i<[panels count];i++){
        LimePanel *panel=[panels objectAtIndex:i];
        LimeView *view=(LimeView *)[panel contentView];
        [records addObject:[view snapshot]];
    }
    // One atomic preferences record. Each row is freshly copied from one view.
    [prefs() setObject:records forKey:sessionKey];
}
- (NSRect)placeNew:(NSRect)f onScreen:(NSScreen *)screen excluding:(NSWindow *)excluded cascade:(BOOL)cascade {
    NSUInteger count=[panels count];
    BarFrame *used=count?calloc(count,sizeof(BarFrame)):NULL;
    if(count && !used) return f;
    NSUInteger n=0;
    for(NSUInteger i=0;i<count;i++) {
        NSWindow *other=[panels objectAtIndex:i];
        if(other!=excluded) used[n++]=box([other frame]);
    }
    BarFrame area=box([screen visibleFrame]);
    BarFrame result=cascade?cascadeFrame(area,f.size.width,f.size.height,used,n)
                           :freeFrame(area,f.size.width,f.size.height,used,n);
    free(used);
    return nsRect(result);
}
- (void)openRecord:(StoredBar)record restoring:(BOOL)restore {
    LimeModel model=modelFromRecord(record);
    NSPoint p=NSMakePoint(record.fields[OriginX],record.fields[OriginY]);
    NSScreen *screen=restore?savedDisplay(record):nil;
    BOOL needsPlacement=(screen==nil);
    if(!screen) screen=displayAt([NSEvent mouseLocation])?:[NSScreen mainScreen];
    if(!screen) return;
    NSRect area=[screen visibleFrame];
    model.size=fitDisplay(model.size,model.turns,area);
    NSRect frame=contained(needsPlacement?area.origin:p,model.size,model.turns,area);
    if(needsPlacement) frame=[self placeNew:frame onScreen:screen excluding:nil cascade:!restore];
    LimeView *bar=[[LimeView alloc] initWithModel:model];
    LimePanel *panel=[[LimePanel alloc] initWithContentRect:frame
          styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
          backing:NSBackingStoreBuffered defer:NO];
    [panel setReleasedWhenClosed:NO];
    [panel setOpaque:NO];
    [panel setHasShadow:NO];
    [panel setBackgroundColor:[NSColor clearColor]];
    [panel setFloatingPanel:NO];
    [panel setLevel:NSNormalWindowLevel];
    [panel setHidesOnDeactivate:NO];
    [panel setIgnoresMouseEvents:NO];
    [panel setAcceptsMouseMovedEvents:YES];
    [panel setMovableByWindowBackground:NO];
    [panel setExcludedFromWindowsMenu:YES];
    [panel setRestorable:NO];
    [panel setCollectionBehavior:NSWindowCollectionBehaviorCanJoinAllSpaces |
                                NSWindowCollectionBehaviorStationary |
                                NSWindowCollectionBehaviorIgnoresCycle];
    [panel setContentView:bar];
    [panels addObject:panel];
    if(restore) [self placeInStack:panel];
    else [panel orderFrontRegardless];
}
- (void)addOne {
    if(!ready) {pendingOpens++; return;}
    [self openRecord:blankRecord() restoring:NO];
    [self saveSession];
}
- (void)removeBar:(LimeView *)view {
    NSWindow *window=[view window];
    if(!window || ![panels containsObject:window]) return;
    [view detachPicker];
    [panels removeObjectIdenticalTo:window];
    [window close];
    [self saveSession];
    if([panels count]==0) [[NSApplication sharedApplication] terminate:nil];
}
- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    panels=[NSMutableArray array];
    id saved=[prefs() objectForKey:sessionKey];
    if([saved isKindOfClass:[NSArray class]]) {
        NSArray *rows=saved;
        // Reserve the positions of bars on connected screens before looking
        // for space for any displaced by a monitor being unplugged.
        for(int pass=0;pass<2;pass++) {
            for(NSUInteger i=0;i<[rows count];i++){
                id row=[rows objectAtIndex:i];
                if(![row isKindOfClass:[NSDictionary class]] || ![row objectForKey:@"Progress"]) continue;
                StoredBar record=readRecord(row);
                if((savedDisplay(record)==nil)==pass) [self openRecord:record restoring:YES];
            }
        }
    }
    if(![panels count]) {
        StoredBar initial=saved?blankRecord():legacyOrBlank();
        [self openRecord:initial restoring:isfinite(initial.fields[OriginX])];
    }
    ready=YES;
    while(pendingOpens>0) {pendingOpens--; [self openRecord:blankRecord() restoring:NO];}
    [self saveSession];
}
- (void)applicationDidChangeScreenParameters:(NSNotification *)notification {
    for(NSUInteger i=0;i<[panels count];i++) {
        NSWindow *panel=[panels objectAtIndex:i];
        [(LimeView *)[panel contentView] adjustForDisplay];
    }
    [self saveSession];
}
- (BOOL)applicationShouldHandleReopen:(NSApplication *)sender hasVisibleWindows:(BOOL)visible {
    // Reopen is specific to opening the app again. Picking colors and changing
    // focus never pass through this path.
    [self addOne];
    return NO;
}
- (void)applicationWillTerminate:(NSNotification *)notification {
    [self saveSession];
}
@end
int main(void) {
    @autoreleasepool {
        NSApplication *app=[NSApplication sharedApplication];
        __attribute__((objc_precise_lifetime)) LimeApp *delegate=[[LimeApp alloc] init];
        [app setDelegate:delegate];
        [app run];
    }
    return 0;
}
