#ifndef LIME_SESSION_H
#define LIME_SESSION_H
#include "Bar.h"
#include <stddef.h>

// One independent value per view. The last two fields are the saved panel
// origin. The persisted format is a list of named property-list dictionaries.
typedef struct {
    double progress;
    BarSize size;
    int style,turns;
    unsigned int tint;
} LimeModel;
enum { StepValue, LongSide, ShortSide, ColorValue, StyleValue, RotationValue,
       OriginX, OriginY, FieldCount };
typedef struct { double fields[FieldCount]; } StoredBar;
static inline StoredBar blankRecord(void) {
    return (StoredBar){{0,DefaultL,DefaultH,DefaultTint,0,0,NAN,NAN}};
}
static inline LimeModel modelFromRecord(StoredBar r) {
    const double *v=r.fields;
    BarSize size={v[LongSide],v[ShortSide]};
    return (LimeModel){
        barValue(v[StepValue]),fitSize(size,10000,MaxH),
        (int)clampBar(v[StyleValue],0,3),(int)clampBar(v[RotationValue],0,3),
        (unsigned int)clampBar(v[ColorValue],0,0xffffff)
    };
}
static inline StoredBar recordFromModel(LimeModel m, double x, double y) {
    return (StoredBar){{m.progress,m.size.length,m.size.thickness,m.tint,m.style,m.turns,x,y}};
}
static inline double sharedArea(BarFrame a, BarFrame b) {
    double w=smaller(a.x+a.w,b.x+b.w)-larger(a.x,b.x);
    double h=smaller(a.y+a.h,b.y+b.h)-larger(a.y,b.y);
    return w<=0||h<=0?0:w*h;
}
// Fallback for panels displaced by a removed display.
// Prefer a column near the upper left. Try the right and lower edges of
// occupied frames too, so an enlarged or vertical bar cannot hide the next.
static inline BarFrame freeFrame(BarFrame area,double width,double height,
                                 const BarFrame *used,size_t count) {
    const double minX=area.x,maxX=larger(minX,area.x+area.w-width);
    const double minY=area.y,maxY=larger(minY,area.y+area.h-height);
    const double x0=clampBar(minX+22,minX,maxX);
    const double y0=clampBar(maxY-22,minY,maxY);
    BarFrame best={x0,y0,width,height};
    double bestOverlap=-1;
    // Retry edge to edge to find an exact fit if the extra gutters get in the way.
    for(int pass=0;pass<2;pass++) {
        const double space=pass?0:4;
        for(size_t col=0;col<count+3;col++){
            double x=col==0?x0:(col<=count?used[col-1].x+used[col-1].w+space:
                                 (col==count+1?minX:maxX));
            if(x<minX||x>maxX) continue;
            double y=(pass||col>count)?maxY:y0;
            while(y>=minY){
                BarFrame candidate={x,y,width,height};
                double next=y,overlap=0;
                for(size_t i=0;i<count;i++){
                    double a=sharedArea(candidate,used[i]);
                    if(a>0) {
                        overlap+=a;
                        next=smaller(next,used[i].y-height-space);
                    }
                }
                if(overlap==0) return candidate;
                if(bestOverlap<0||overlap<bestOverlap) {best=candidate;bestOverlap=overlap;}
                if(y<=minY||next>=y) break;
                y=larger(next,minY);
            }
        }
    }
    // The display is crowded. Avoid a perfect stack where possible.
    if(bestOverlap>=width*height-0.0001){
        const double delta=12+((count*13)%47);
        best.x=clampBar(best.x+(best.x+delta<=maxX?delta:-delta),minX,maxX);
        best.y=clampBar(best.y+(best.y-delta>=minY?-delta:delta),minY,maxY);
    }
    return best;
}

// Normal new bars cascade from the last active bar on this display.
// Never resolve collisions while moving, resizing, rotating or reopening a bar.
static inline BarFrame cascadeFrame(BarFrame area,double width,double height,
                                    const BarFrame *used,size_t count) {
    double maxX=area.x+area.w-width, maxY=area.y+area.h-height;
    double baseX=clampBar(area.x+22,area.x,maxX);
    double baseY=clampBar(maxY-22,area.y,maxY);
    for(size_t i=count;i>0;i--) {
        BarFrame below=used[i-1];
        if(sharedArea(area,below)<=0) continue;
        double x=below.x+24, y=below.y+below.h-height-26;
        if(x>maxX) x=baseX;
        if(y<area.y) y=baseY;
        BarFrame result={clampBar(x,area.x,maxX),clampBar(y,area.y,maxY),width,height};
        // At the wrap point, leave a grab area on a small or vertical bar.
        if(sharedArea(result,below)>=below.w*below.h-0.001) {
            double dx=below.x-area.x, dy=below.y-area.y;
            result.x=dx+below.w/2>area.w/2?area.x:maxX;
            result.y=dy+below.h/2>area.h/2?area.y:maxY;
        }
        return result;
    }
    return (BarFrame){baseX,baseY,width,height};
}
#endif
