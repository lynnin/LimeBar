#ifndef LIME_PAINT_H
#define LIME_PAINT_H
// Dimensions below are fixed in macOS points. No scale factor depends on L or H.
// The colored and empty portions share an identical track and a single tick layer.
static inline double railPad(int style) {
    if (style==1) return 4.0;
    if (style==2) return 9.0;
    if (style==3) return 5.0;
    return 5.0;
}
static inline double outerRadius(int style) {
    if (style==1) return 24.0;
    if (style==2) return 5.5;
    if (style==3) return 19.0;
    return 9.5;
}
static inline double markWidth(void) { return 2.0; }
static inline double markHeight(void) { return 10.0; }
static inline double thumbWidth(void) { return 10.0; }
// A clear interval starts at the track edge or after the preceding tick.
// There are nine full ticks and ten equally wide clear intervals.
// Consequence: the first and last centerline intervals are half a tick shorter.
static inline double tickPitch(int style,double L) {
    return (L-2*railPad(style)+markWidth())/10.0;
}
static inline double markAt(int style,double L,int index) {
    return railPad(style)-markWidth()/2 + index*tickPitch(style,L);
}
// Keep the handle reachable at both ends, away from the resize zone.
// Its endpoint clearance must never change the drawn positions of the nine ticks.
static inline double gripLimit(int style) {
    return railPad(style)>7.5 ? railPad(style) : 7.5;
}
static inline double knobX(int style,double L,double value) {
    double p=barValue(value);
    double lo=gripLimit(style);
    double first=markAt(style,L,1);
    if(p<0.1) return lo+(first-lo)*(10*p);
    if(p>0.9) return L-lo-(first-lo)*(10*(1-p));
    return first+(10*p-1)*tickPitch(style,L);
}
static inline double positionValue(int style,double L,double pos) {
    double lo=gripLimit(style);
    double first=markAt(style,L,1);
    if(pos<first) return barValue((pos-lo)/(10*(first-lo)));
    if(pos>L-first) return barValue(1.0-(L-lo-pos)/(10*(first-lo)));
    return barValue(0.1+(pos-first)/(10*tickPitch(style,L)));
}
#ifdef LIME_DRAWING
static void paintDesign(int style, double L, double H, double p, unsigned int tint, int pressed) {
    double mid=H/2;
    double pad=railPad(style);
    double r=outerRadius(style);
    double k=knobX(style,L,p);
    double w=thumbWidth();
    double split=p<=0 ? 0 : (p>=1 ? L : k);
    double trackY=pad;
    double trackR=r-pad;
    // One opaque sRGB track for all four styles.
    const unsigned int empty=0xededed;
    if(style==0) {
        // Paper. Keep the 1-point keyline and the 4-point white surround.
        block(0,0,L,H,r,0xcecece,1);
        block(1,1,L-2,H-2,r-1,0xfdfdfd,1);
    } else if(style==1) {
        // Softly rounded shell with the very same handle and marks as Paper.
        block(0,0,L,H,r,0xfefefe,1);
    } else if(style==2) {
        // Ruler retains its fine strip. The scale itself remains fixed in size.
        block(0,0,L,H,r,0xfafafa,1);
        trackY=mid-4.0;
        trackR=2.0;
    } else {
        // Flat gray frame, matching the first reference.
        block(0,0,L,H,r,0xc9c9c9,1);
    }
    block(pad,trackY,L-2*pad,H-2*trackY,trackR,empty,1);
    if(split>0) {
        startClip(split,H);
        block(pad,trackY,L-2*pad,H-2*trackY,trackR,tint,1);
        endClip();
    }
    // Neutral multiply by #c6c6c6, including the selected color.
    for(int i=1;i<=9;i++) {
        double x=markAt(style,L,i);
        block(x-markWidth()/2,mid-markHeight()/2,markWidth(),markHeight(),markWidth()/2,0,57.0/255.0);
    }
    // Two flat, round-ended bars. Only their length follows the short axis.
    block(k-w/2,3,w,H-6,w/2,pressed?0x959595:0xa9a9a9,1);
    block(k-1.5,6.5,3,H-13,1.5,0xffffff,1);
}
#endif
#endif
