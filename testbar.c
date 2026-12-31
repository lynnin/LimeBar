#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include "Bar.h"
static unsigned long checks=0, motions=0, bars=0, clicks=0;
static int bad=0;
static int eturn=0, estyle=0, eedge=0;
static double ew=0,eh=0,ex=0,ey=0;
#define CHECK(a) do { checks++; if (!(a)) { if (bad++<12) fprintf(stderr,"line %d %s t=%d style=%d edge=%d, dims=%.12g x %.12g, xy=%.12g %.12g\n",__LINE__,#a,eturn,estyle,eedge,ew,eh,ex,ey); } } while (0)
static double eps=1e-8;
static bool same(double x, double y){return fabs(x-y)<=eps;}
static void valid(BarSize s,double lmax,double hmax){
 CHECK(isfinite(s.length)&&isfinite(s.thickness));
 CHECK(s.length>=MinL-eps && s.length<=lmax+eps);
 CHECK(s.thickness>=MinH-eps && s.thickness<=MaxH+eps && s.thickness<=hmax+eps);
 CHECK(s.length+eps>=s.thickness+Gap);
}
static void hit(BarSize s, int t, double x, double y, int mask){
 ex=x;ey=y;eedge=mask;
 CHECK(edgeHit(x,y,s,t)==mask); clicks++;
}
static void bar(BarSize s, int t){
 ew=s.length; eh=s.thickness; eturn=t; estyle=-1;
 double w=outerW(s,t),h=outerH(s,t); bars++;
 CHECK(same(w,2*Margin+(t%2?eh:ew)) && same(h,2*Margin+(t%2?ew:eh)));
 BarMatrix m=mapping(s,t);
 CHECK(m.a*m.d-m.b*m.c==1&&m.a*m.a+m.b*m.b==1&&m.c*m.c+m.d*m.d==1);
 CHECK((m.a==(int[]){1,0,-1,0}[t] && m.b==(int[]){0,1,0,-1}[t]));
 for(int i=0;i<=4;i++) for(int j=0;j<=4;j++) {
   double x=ew*i/4,y=eh*j/4;
   ex=m.a*x+m.c*y+m.tx; ey=m.b*x+m.d*y+m.ty;
   CHECK(ex>=Margin-eps && ex<=w-Margin+eps && ey>=Margin-eps && ey<=h-Margin+eps);
   CHECK(same(localX(m,ex,ey),x)&&same(localY(m,ex,ey),y));
   if(i==2&&j==2)CHECK(same(ex,w/2)&&same(ey,h/2));
 }
 double hot=fmin(5.0,eh*0.16),corner=fmin(12.0,eh*0.28),d=1e-6;
 hit(s,t,w/2,h/2,0);
 for(int i=0;i<2;i++)for(int j=0;j<2;j++){
   int sideX=i?BarEast:BarWest,sideY=j?BarNorth:BarSouth;
   #define X(u) (i?w-(Margin+(u)):(Margin+(u)))
   #define Y(v) (j?h-(Margin+(v)):(Margin+(v)))
   hit(s,t,X(-Margin-d),h/2,0);hit(s,t,w/2,Y(-Margin-d),0);
   hit(s,t,X(-Margin),h/2,sideX);hit(s,t,w/2,Y(-Margin),sideY);
   hit(s,t,X(hot-d),h/2,sideX);hit(s,t,w/2,Y(hot-d),sideY);
   hit(s,t,X(hot+d),h/2,0);hit(s,t,w/2,Y(hot+d),0);
   hit(s,t,X(-Margin),Y(-Margin),sideX|sideY);
   hit(s,t,X(0),Y(0),sideX|sideY);
   hit(s,t,X(corner-d),Y(corner-d),sideX|sideY);
   hit(s,t,X(hot-d),Y(corner+d),sideX);
   hit(s,t,X(corner+d),Y(hot-d),sideY);
   hit(s,t,X(corner+d),Y(corner+d),0);
   if(hot==floor(hot)&&corner==floor(corner)){
     hit(s,t,X(hot),h/2,sideX);hit(s,t,w/2,Y(hot),sideY);
     hit(s,t,X(corner),Y(corner),sideX|sideY);
   }
   #undef X
   #undef Y
 }
 for(int style=0;style<4;style++){
   estyle=style;
   double pad=railPad(style),lo=gripLimit(style),g=thumbWidth();
   const double expectPad[]={5,4,9,5};
   const double expectRadius[]={9.5,24.0,5.5,19.};
   CHECK(pad==expectPad[style] && outerRadius(style)==expectRadius[style]);
   CHECK(g==10 && markWidth()==2.0 && markHeight()==10.0);
   CHECK(lo>=g/2 && lo>hot && ew>2*lo);
   CHECK(fromX(style,s,-ew,0)==0 && fromX(style,s,2*ew,0)==1);
   CHECK(knobX(style,ew,-1)==lo && knobX(style,ew,2)==ew-lo);
   CHECK(knobX(style,ew,0)==lo && knobX(style,ew,1)==ew-lo);
   CHECK(positionValue(style,ew,lo)==0 && positionValue(style,ew,ew-lo)==1);
   CHECK(fromX(style,s,lo,0)==0 && fromX(style,s,ew-lo,0)==1);
   CHECK(same(fromX(style,s,NAN,0),InitialValue));
   CHECK(same(knobX(style,ew,NAN),knobX(style,ew,InitialValue)));
   // Independently derive the width left after subtracting nine complete ticks.
   double gap=(ew-2*pad-9*markWidth())/10;
   double pitch=gap+markWidth(),last=pad;
   CHECK(gap>0 && same(tickPitch(style,ew),pitch));
   CHECK(same(markAt(style,ew,1)-pad,pitch-1.0));
   CHECK(same(ew-pad-markAt(style,ew,9),pitch-1.0));
   CHECK(markAt(style,ew,1)>lo && markAt(style,ew,9)<ew-lo);
   CHECK(same(markAt(style,ew,5),ew/2));
   BarSize thin={ew,MinH},thick={ew,fmin(ew-Gap, MaxH)};
   for(int i=1;i<=9;i++){
     double tick=markAt(style,ew,i),p=i/10.;
     CHECK(same(tick-markWidth()/2-last,gap));
     CHECK(same(tick+markAt(style,ew,10-i),ew));
     CHECK(same(tick,knobX(style,ew,p)) && same(positionValue(style,ew,tick),p));
     CHECK(same(fromX(style,s,tick,0),p));
     CHECK(same(fromX(style,thin,tick,0),p)&&same(fromX(style,thick,tick,0),p));
     CHECK(same(fromX(style,s,tick-7.9,-7.9),p)&&same(fromX(style,s,tick+7.9,7.9),p));
     CHECK(onGrip(style,s,tick,eh/2,p));
     CHECK(onGrip(style,thin,tick,thin.thickness/2,p)&&onGrip(style,thick,tick,thick.thickness/2,p));
     if(i>1)CHECK(same(tick-markAt(style,ew,i-1),pitch));
     last=tick+markWidth()/2;
   }
   CHECK(same(ew-pad-last,gap));
   // Inverse round-trips across both slope changes at 10% and 90%.
   for(int z=0;z<2;z++) {
     double boundary=z?.9:.1, x0=markAt(style,ew,z?9:1);
     for(int dir=-1;dir<=1;dir+=2){
       double p=boundary+dir*1e-7,x=knobX(style,ew,p);
       CHECK((x-x0)*dir>0 && fabs(x-x0)<ew*1e-6);
       CHECK(same(fromX(style,s,x,0),p));
       CHECK(same(knobX(style,ew,positionValue(style,ew,x0+dir*d)),x0+dir*d));
     }
   }
   double prev=-1;
   for(int i=0;i<=100;i++) {
     double p=i/100.,x=knobX(style,ew,p),y=eh/2;
     CHECK(x>prev);prev=x;
     CHECK(onGrip(style,s,x,y,p));
     CHECK(same(fromX(style,s,x,0),p));
     CHECK(same(fromX(style,s,x+6.42,6.42),p));
     CHECK(same(fromX(style,s,x-5.1,-5.1),p));
     CHECK(same(fromX(style,thin,x,0),fromX(style,thick,x,0)));
     CHECK(same(x+knobX(style,ew,1-p),ew));
     ex=m.a*x+m.c*y+m.tx;ey=m.b*x+m.d*y+m.ty;
     CHECK(edgeHit(ex,ey,s,t)==0);
     CHECK(onGrip(style,s,localX(m,ex,ey),localY(m,ex,ey),p));
     CHECK(same(fromX(style,s,localX(m,ex,ey),0),p));
     CHECK(onGrip(style,s,x+8-d,y,p)&&!onGrip(style,s,x+8+d,y,p));
     CHECK(onGrip(style,s,x-8+d,y,p)&&!onGrip(style,s,x-8-d,y,p));
     CHECK(onGrip(style,s,x+8-d,0,p)&&onGrip(style,s,x-8+d,eh,p));
     CHECK(!onGrip(style,s,x,eh+d,p)&&!onGrip(style,s,x,-d,p));
   }
 }
}
static void drag(BarSize s,BarFrame screen,int turn,int edge,double px,double py,double dx,double dy){
 double w=outerW(s,turn),h=outerH(s,turn);
 double x=screen.x+px*(screen.w-w),y=screen.y+py*(screen.h-h);
 BarFrame f={x,y,w,h};
 ew=s.length; eh=s.thickness; eturn=turn; estyle=-1;eedge=edge;ex=dx;ey=dy;
 BarFrame result=stretch(f,screen,edge,dx,dy,turn); motions++;
 CHECK(isfinite(result.x+result.y+result.w+result.h));
 CHECK(result.x>=screen.x-eps && result.y>=screen.y-eps);
 CHECK(result.x+result.w<=screen.x+screen.w+eps && result.y+result.h<=screen.y+screen.h+eps);
 CHECK((edge&BarWest)?same(result.x+result.w,x+w):same(result.x,x));
 CHECK((edge&BarSouth)?same(result.y+result.h,y+h):same(result.y,y));
 if(!(edge&(BarNorth|BarSouth))) CHECK(same(result.h,h)&&same(result.y,y));
 if(!(edge&(BarEast|BarWest))) CHECK(same(result.w,w)&&same(result.x,x));
 BarSize actual={((turn&1)?result.h:result.w)-2*Margin,((turn&1)?result.w:result.h)-2*Margin};
 valid(actual,((turn&1)?screen.h:screen.w)-2*Margin,((turn&1)?screen.w:screen.h)-2*Margin);
 if(dx==0 && dy==0)CHECK(same(result.w,w)&&same(result.h,h)&&same(result.x,x)&&same(result.y,y));
 // Independent target check when input motion fits without a clamp.
 double wantW=w+((edge&BarWest)?-dx:((edge&BarEast)?dx:0));
 double wantH=h+((edge&BarSouth)?-dy:((edge&BarNorth)?dy:0));
 double wantL=(turn&1?wantH:wantW)-2*Margin,wantT=(turn&1?wantW:wantH)-2*Margin;
 if(wantL>=MinL&&wantT>=MinH&&wantT<=MaxH&&wantL>=wantT+Gap&&
    wantW<=((edge&BarWest)?x+w-screen.x:screen.x+screen.w-x)&&
    wantH<=((edge&BarSouth)?y+h-screen.y:screen.y+screen.h-y))
    CHECK(same(result.w,wantW)&&same(result.h,wantH));
}
#define LEN(o) ((int)(sizeof(o)/sizeof((o)[0])))
static void shortStroke(void){
  // Sweep the shortest allowed lengths at fractional pointer positions.
  const double grabs[]={-7.999,-3,0,4.25,7.999};
  for(int l=MinL;l<=MinL+32;l++){
    for(int style=0;style<4;style++){
      estyle=style; ew=l;
      double lo=gripLimit(style),hi=l-lo;
      for(int h=MinH;h<=l-Gap;h+=7){
        BarSize s={l,h}; eh=h;
        for(int z=0;z<LEN(grabs);z++){
          double off=grabs[z],last=-1;
          CHECK(onGrip(style,s,lo+off,h/2.,0));
          CHECK(onGrip(style,s,hi+off,h/2.,1));
          for(int i=-2;i<=402;i++){
            double x=lo+i/400.*(hi-lo);
            double p=fromX(style,s,x+off,off);
            CHECK(p>=0 && p<=1 && p>=last);
            if(i>0 && i<=400)CHECK(p>last);
            if(i<0)CHECK(p==0);
            if(i>400)CHECK(p==1);
            CHECK(same(knobX(style,l,p),fmin(hi,fmax(lo,x))));
            CHECK(same(p+fromX(style,s,l-x+off,off),1));
            last=p;
          }
          for(int i=400;i>=0;i--){
            double x=lo+i/400.*(hi-lo);
            double p=fromX(style,s,x+off,off);
            CHECK(p<=last && same(knobX(style,l,p),x));
            last=p;
          }
          CHECK(same(last,0));
        }
      }
    }
  }
}
int main(void){
 shortStroke();
 const double L[]={-2,108,108.5,109,119,160,172,248,248.25,608,1650,INFINITY,NAN};
 const double H[]={-1,22,23,24,28,31,32,42,43,48,64,110,128,129,300,INFINITY,NAN};
 const int masks[]={0,BarNorth,BarWest,BarSouth,BarEast,BarNorth|BarWest,BarNorth|BarEast,BarSouth|BarWest,BarSouth|BarEast};
 const double anchor[]={0,.37,1};
 const double move[]={-10000,-320,-107,-35,-1,0,1,20,100,800,10000};
 const BarFrame screens[]={{0,50,1512,905},{-2024,-711,1920,1080},{0,0,118,118},{0,0,140,295}};
 for(int i=0;i<LEN(L);i++)for(int j=0;j<LEN(H);j++){
    BarSize init={L[i],H[j]},s=fitSize(init,1600,960);
    valid(s,1600,960);
    for(int t=0;t<4;t++)bar(s,t);
 }
 const BarSize initial[]={{108,22},{108,64},{109,65},{172,128},{248,48},{1024,24},{1900,127}};
 for(int i=0;i<LEN(initial);i++)for(int o=0;o<LEN(screens);o++)for(int t=0;t<4;t++){
    BarFrame screen=screens[o];
    double maxL=(t&1?screen.h:screen.w)-2*Margin,maxH=(t&1?screen.w:screen.h)-2*Margin;
    BarSize s=fitSize(initial[i],maxL,maxH);valid(s,maxL,maxH);
    for(int j=0;j<LEN(masks);j++)for(int x=0;x<LEN(anchor);x++)for(int y=0;y<LEN(anchor);y++)
      for(int p=0;p<LEN(move);p++)for(int q=0;q<LEN(move);q++)
        drag(s,screen,t,masks[j],anchor[x],anchor[y],move[p],move[q]);
 }
 printf("%d failures, %lu checks, %lu rotated bars, %lu edge tests, %lu resize motions\n",bad,checks,bars,clicks,motions);
 return bad!=0;
}
