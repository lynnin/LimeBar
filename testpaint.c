#include <assert.h>
#include <math.h>
#include <stdio.h>
static int track,marks,core,clipping,filled;
static unsigned int brush;
static void startClip(double w,double h) { assert(!clipping && w>0 && h>0); clipping=1; }
static void endClip(void) { assert(clipping); clipping=0; }
static void block(double x,double y,double w,double h,double r,unsigned int color,double alpha) {
    assert(isfinite(x+y+w+h+r) && w>0 && h>0 && r>=0);
    if(clipping) { assert(color==brush && alpha==1); filled++; return; }
    assert((color>>16)==((color>>8)&255) && (color>>16)==(color&255));
    if(color==0xededed) {assert(alpha==1); track++;}
    if(color==0xffffff) {assert(w==3 && r==1.5); core++;}
    if(alpha<1) {assert(w==2 && h==10 && r==1 && color==0 && fabs(alpha-57.0/255)<1e-8); marks++;}
}
#define LIME_DRAWING 1
#include "Bar.h"
int main(void) {
    const unsigned int fills[]={0x9cd24c,0x0057aa,0xe45689,0xffffff,0x000000,0xededed};
    int cases=0;
    for(int style=0;style<4;style++)
    for(int h=22;h<=128;h++)
    for(int p=0;p<=10;p++)
    for(int k=0;k<6;k++) {
        track=marks=core=filled=0;
        brush=fills[k];
        paintDesign(style,248,h,p/10.0,brush,p%2);
        assert(!clipping && track==1 && marks==9 && core==1 && filled==(p>0));
        cases++;
    }
    printf("PASS %d neutral track, tick, fill and grip checks\n",cases);
}
