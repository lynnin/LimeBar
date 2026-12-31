#ifndef LIME_BAR_H
#define LIME_BAR_H
#include <math.h>

enum { DefaultL=248, DefaultH=48, MinL=108, MinH=22, MaxH=128, Gap=44, Margin=5 };
enum { BarNorth=1, BarWest=2, BarSouth=4, BarEast=8 };
static const double InitialValue = 0.56;
static const unsigned int DefaultTint = 0x9cd24c;
static inline double clampBar(double n, double low, double high) {
    if (!(n>=low)) return low;
    return n > high ? high : n;
}
static inline double barValue(double v) {
    return isfinite(v) ? clampBar(v,0,1) : InitialValue;
}
static inline double smaller(double a, double b) { return a < b ? a : b; }
static inline double larger(double a, double b) { return a > b ? a : b; }
typedef struct { double a,b,c,d,tx,ty; } BarMatrix;
typedef struct { double length,thickness; } BarSize;
typedef struct { double x,y,w,h; } BarFrame;
static inline BarMatrix mapping(BarSize s, int turn) {
    switch (turn & 3) {
        case 1: return (BarMatrix){0,1,-1,0,Margin+s.thickness,Margin};
        case 2: return (BarMatrix){-1,0,0,-1,Margin+s.length,Margin+s.thickness};
        case 3: return (BarMatrix){0,-1,1,0,Margin,Margin+s.length};
        default:return (BarMatrix){1,0,0,1,Margin,Margin};
    }
}
static inline double localX(BarMatrix m, double x, double y) {
    return m.a*(x-m.tx) + m.b*(y-m.ty);
}
static inline double localY(BarMatrix m, double x, double y) {
    return m.c*(x-m.tx) + m.d*(y-m.ty);
}
static inline double outerW(BarSize s, int turn) { return 2*Margin+((turn&1)?s.thickness:s.length); }
static inline double outerH(BarSize s, int turn) { return 2*Margin+((turn&1)?s.length:s.thickness); }
static inline BarSize fitSize(BarSize s, double maxL, double maxH) {
    s.length=clampBar(s.length,MinL,maxL);
    s.thickness=clampBar(s.thickness,MinH,smaller(MaxH,smaller(s.length-Gap,maxH)));
    return s;
}
// Window-relative, unflipped. The same test controls the mouse pointer and click.
static inline int edgeHit(double x,double y,BarSize s,int turn) {
    double w=outerW(s,turn), h=outerH(s,turn);
    if(x<0||y<0||x>w||y>h) return 0;
    double dx=smaller(x,w-x)-Margin, dy=smaller(y,h-y)-Margin;
    double hot=smaller(5.0,s.thickness*0.16);
    double corner=smaller(12.0,s.thickness*0.28);
    int ex=x<w/2?BarWest:BarEast, ey=y<h/2?BarSouth:BarNorth;
    if(dx<=corner && dy<=corner) return ex|ey;
    if(dx<=hot) return ex;
    if(dy<=hot) return ey;
    return 0;
}
// Resize from the initial mouse-down, keeping each opposite edge stationary.
// All deltas are in screen coordinates. The window may have moved since then.
static inline BarFrame stretch(BarFrame original,BarFrame screen,int edge,
                               double dx,double dy,int turn) {
    double xmax=screen.x+screen.w, ymax=screen.y+screen.h;
    double right=original.x+original.w, top=original.y+original.h;
    int horizontal=edge&(BarWest|BarEast), vertical=edge&(BarNorth|BarSouth);
    double capW=(edge&BarWest)?right-screen.x:xmax-original.x;
    double capH=(edge&BarSouth)?top-screen.y:ymax-original.y;
    double w=original.w-2*Margin+((edge&BarWest)?-dx:((edge&BarEast)?dx:0));
    double h=original.h-2*Margin+((edge&BarSouth)?-dy:((edge&BarNorth)?dy:0));
    int rotated=turn&1;
    double l=rotated?h:w, t=rotated?w:h;
    double maxLen=(rotated?capH:capW)-2*Margin;
    double maxThick=(rotated?capW:capH)-2*Margin;
    if(rotated?vertical:horizontal) {
        double minimum=(rotated?horizontal:vertical)?MinL:larger(MinL,t+Gap);
        l=clampBar(round(l),minimum,maxLen);
    }
    if(rotated?horizontal:vertical)
        t=clampBar(round(t),MinH,smaller(smaller(MaxH,l-Gap),maxThick));
    double width=(rotated?t:l)+2*Margin,height=(rotated?l:t)+2*Margin;
    return (BarFrame){(edge&BarWest)?right-width:original.x,
        (edge&BarSouth)?top-height:original.y,width,height};
}
#include "Paint.h"
static inline double fromX(int style,BarSize s,double x,double offset) {
    return positionValue(style,s.length,x-offset);
}
static inline int onGrip(int style,BarSize s,double x,double y,double value) {
    return fabs(x-knobX(style,s.length,value))<=8.0 && fabs(y-s.thickness/2)<=s.thickness*0.5;
}
#endif
