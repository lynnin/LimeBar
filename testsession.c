#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "Session.h"
static unsigned long checks=0,frames=0,restores=0,moves=0,deletes=0;
static uint32_t seed=0x1b33c0deu;
static uint32_t rnd(void){seed=seed*1664525u+1013904223u;return seed;}
#define N(a) ((int)(sizeof(a)/sizeof((a)[0])))
#define CHECK(e) do{checks++; if(!(e)){fprintf(stderr,"FAIL at line %d: %s, checks=%lu frames=%lu restores=%lu moves=%lu\n",__LINE__,#e,checks,frames,restores,moves);exit(1);}}while(0)
static const BarFrame screens[]={{0,23,1512,916},{-2048,-960,1920,1080},{0,-1438,2560,1415},{2100,34,1200,1850},{-3200.5,180.5,1960,920}};
static bool eq(double x,double y){return fabs(x-y)<1e-7;}
static bool recEq(StoredBar a,StoredBar b){
 for(int i=0;i<FieldCount;i++)if(!(a.fields[i]==b.fields[i]||(isnan(a.fields[i])&&isnan(b.fields[i]))))return false;
 return true;
}
static bool modelEq(LimeModel a,LimeModel b){
 return a.progress==b.progress && a.tint==b.tint && a.style==b.style && a.turns==b.turns && a.size.length==b.size.length && a.size.thickness==b.size.thickness;
}
static bool frameEq(BarFrame a,BarFrame b){
 return eq(a.x,b.x)&&eq(a.y,b.y)&&eq(a.w,b.w)&&eq(a.h,b.h);
}
static double intersection(BarFrame a,BarFrame b) {
 if(a.x>=b.x+b.w||b.x>=a.x+a.w||a.y>=b.y+b.h||b.y>=a.y+a.h)return 0;
 return (fmin(a.x+a.w,b.x+b.w)-fmax(a.x,b.x))*(fmin(a.y+a.h,b.y+b.h)-fmax(a.y,b.y));
}
static void inArea(BarFrame a,BarFrame f,double w,double h) {
 frames++;
 CHECK(isfinite(f.x+f.y+f.w+f.h)&&f.w>0&&f.h>0);
 CHECK(f.x>=a.x-1e-7&&f.y>=a.y-1e-7);
 CHECK(f.x+f.w<=a.x+a.w+1e-7&&f.y+f.h<=a.y+a.h+1e-7);
 CHECK(eq(f.w,w)&&eq(f.h,h));
 CHECK(eq(sharedArea(a,f),w*h)&&eq(sharedArea(a,f),sharedArea(f,a)));
}
static void valid(LimeModel m) {
 CHECK(m.progress>=0 && m.progress<=1);
 CHECK(m.size.length>=MinL&&m.size.length<=10000);
 CHECK(m.size.thickness>=MinH&&m.size.thickness<=MaxH&&m.size.thickness+Gap<=m.size.length);
 CHECK(m.tint<=0xffffff&&m.turns>=0&&m.turns<4&&m.style>=0&&m.style<4);
}
static LimeModel restore(StoredBar r) {
 LimeModel m=modelFromRecord(r); restores++;
 valid(m);
 CHECK(recEq(r,recordFromModel(m,r.fields[OriginX],r.fields[OriginY])));
 return m;
}
static void recordTests(void){
 CHECK(FieldCount==8);
 StoredBar blank=blankRecord();
 CHECK(isnan(blank.fields[OriginX])&&isnan(blank.fields[OriginY]));
 LimeModel d=restore(blank);
 CHECK(d.progress==0&&d.style==0&&d.turns==0&&d.tint==DefaultTint&&d.size.length==DefaultL&&d.size.thickness==DefaultH);
 double lengths[]={108,109.25,248,320,1278,9999,10000};
 double thicknesses[]={22,23.5,48,64,110.5,128};
 double p[]={0,.00001,.1,.23,.56,.9,.999999,1};
 unsigned int colors[]={0,1,0xff,0xff00,0xff0000,0x9876eb,DefaultTint,0xffffff};
 for(int i=0;i<N(lengths);i++)for(int j=0;j<N(thicknesses);j++){
   if(lengths[i]<thicknesses[j]+Gap) continue;
   for(int k=0;k<4;k++)for(int t=0;t<4;t++)for(int l=0;l<N(p);l++)for(int c=0;c<N(colors);c++){
      LimeModel m={p[l],{lengths[i],thicknesses[j]},k,t,colors[c]};
      double x=-1999.125+l*500,y=2039.625-c*545;
      StoredBar r=recordFromModel(m,x,y);
      CHECK(r.fields[OriginX]==x&&r.fields[OriginY]==y&&r.fields[StepValue]==p[l]);
      CHECK(r.fields[StyleValue]==k&&r.fields[RotationValue]==t&&r.fields[ColorValue]==colors[c]);
      CHECK(r.fields[LongSide]==lengths[i]&&r.fields[ShortSide]==thicknesses[j]);
      CHECK(modelEq(m,restore(r)));
   }
 }
 // Invalid or stale data must be converted to bounded model values, even when all fields are wrong.
 double bad[]={-INFINITY,-1e125,-1,-0.1,0,3.5,4,INFINITY,NAN,1e300};
 for(int i=0;i<1000;i++){
   StoredBar junk;
   for(int j=0;j<FieldCount;j++)junk.fields[j]=bad[rnd()%N(bad)];
   LimeModel m=modelFromRecord(junk); valid(m);
   CHECK(modelEq(m,restore(recordFromModel(m,-1024,80))));
 }
}
static BarFrame put(BarFrame area,LimeModel m,const BarFrame* used,size_t count) {
 const double w=outerW(m.size,m.turns),h=outerH(m.size,m.turns);
 BarFrame f=freeFrame(area,w,h,used,count);
 inArea(area,f,w,h);
 for(size_t i=0;i<count;i++){
   const double expected=intersection(f,used[i]);
   CHECK(eq(sharedArea(f,used[i]),expected)&&eq(sharedArea(used[i],f),expected));
 }
 return f;
}
static void placementTests(void) {
 const BarFrame base={0,0,1920,1080},shift={-1920,-1465,1920,1080};
 LimeModel d=modelFromRecord(blankRecord());
 BarFrame a[256],b[256];
 for(int i=0;i<84;i++){
   a[i]=put(base,d,a,i); b[i]=put(shift,d,b,i);
   CHECK(eq(a[i].x+shift.x,b[i].x)&&eq(a[i].y+shift.y,b[i].y));
   for(int j=0;j<i;j++)CHECK(intersection(a[i],a[j])==0&&intersection(b[i],b[j])==0);
   if(i<15)CHECK(a[i].x==22&&a[i].y==base.h-a[i].h-22-i*(a[i].h+4));
 }
 BarFrame w=put(base,d,b,84);
 CHECK(frameEq(w,a[0]));
 const BarFrame exact={-490,-350,258,58};
 w=put(exact,d,NULL,0);CHECK(frameEq(w,exact));
 w=put(exact,d,&exact,1);CHECK(frameEq(w,exact));
 const BarFrame full={-920,-320,570,320};
 w=put(full,d,&full,1);
 CHECK(!frameEq(w,put(full,d,NULL,0)));
 CHECK(sharedArea(full,w)==w.w*w.h);
 // Dense, mixed orientations on a single small display; no available space after first rows.
 const BarFrame small={-378,20,367,277};
 for(int i=0;i<161;i++){
   d.turns=(i/3)%4;d.size=(BarSize){108+rnd()%136,22+rnd()%39};
   b[i]=put(small,d,b,i);
   if(i==160)CHECK(frameEq(b[i],put(small,d,b,i)));
 }
}
enum { MAXWINDOWS=64 };
static int monitor[MAXWINDOWS];
static LimeModel live[MAXWINDOWS];
static BarFrame frame[MAXWINDOWS];
static StoredBar saved[MAXWINDOWS];
static void remember(int i){saved[i]=recordFromModel(live[i],frame[i].x,frame[i].y);}
static void checkOne(int i){
 LimeModel m=restore(saved[i]);
 CHECK(modelEq(live[i],m));
 BarFrame f={saved[i].fields[OriginX],saved[i].fields[OriginY],outerW(m.size,m.turns),outerH(m.size,m.turns)};
 CHECK(frameEq(frame[i],f));
 inArea(screens[monitor[i]],f,f.w,f.h);
}
static void independentTests(void){
 int n=MAXWINDOWS;
 for(int i=0;i<n;i++){
    monitor[i]=i%N(screens);
    live[i]=(LimeModel){(double)i/64.,{165+rnd()%257,22+rnd()%74},i%4,(i/4)%4,i==0?0:rnd()%0x1000000};
    frame[i]=put(screens[monitor[i]],live[i],frame,i);
    remember(i);checkOne(i);
    for(int j=0;j<i;j++)CHECK(intersection(frame[i],frame[j])==0);
 }
 int edges[]={1,2,4,8,3,6,9,12};
 StoredBar previous[MAXWINDOWS];
 for(int event=0;event<6000;event++) {
    int i=(int)(rnd()%MAXWINDOWS);
    memcpy(previous,saved,sizeof saved);
    BarFrame a=screens[monitor[i]];
    if(event%3==0) {
       live[i].turns=(live[i].turns+(event&1?1:3))&3;
       int odd=live[i].turns&1;
       live[i].size=fitSize(live[i].size,(odd?a.h:a.w)-2*Margin,(odd?a.w:a.h)-2*Margin);
       BarFrame f=frame[i];
       double w=outerW(live[i].size,live[i].turns),h=outerH(live[i].size,live[i].turns);
       frame[i]=(BarFrame){clampBar(f.x+(f.w-w)/2,a.x,a.x+a.w-w),clampBar(f.y+(f.h-h)/2,a.y,a.y+a.h-h),w,h};
    } else {
       int edge=edges[(event/3)%N(edges)];
       BarFrame f=stretch(frame[i],a,edge,(int)(rnd()%9001)-4500,(int)(rnd()%8001)-4000,live[i].turns);
       if(edge&BarWest)CHECK(eq(f.x+f.w,frame[i].x+frame[i].w));else CHECK(eq(f.x,frame[i].x));
       if(edge&BarSouth)CHECK(eq(f.y+f.h,frame[i].y+frame[i].h));else CHECK(eq(f.y,frame[i].y));
       live[i].size=(BarSize){(live[i].turns&1?f.h:f.w)-2*Margin,(live[i].turns&1?f.w:f.h)-2*Margin};
       frame[i]=f;
    }
    moves++;
    if(event%11==0)live[i].progress=(rnd()%10001)/10000.;
    if(event%13==0)live[i].tint=event%26==0?0:rnd()%0x1000000;
    if(event%17==0)live[i].style=(live[i].style+1)&3;
    remember(i);
    for(int j=0;j<n;j++) {
       if(j!=i) CHECK(recEq(saved[j],previous[j]));
       checkOne(j);
    }
 }
 // Delete one record at a time and reconstruct the entire value array. No AppKit calls here.
 while(n>0) {
    int i=n%3==0?0:(n%3==1?n-1:n/2);
    memcpy(previous,saved,sizeof saved);
    memmove(saved+i,saved+i+1,(n-i-1)*sizeof *saved);
    memmove(monitor+i,monitor+i+1,(n-i-1)*sizeof *monitor);
    n--;deletes++;
    memset(live,0,sizeof live);memset(frame,0,sizeof frame);
    for(int j=0;j<n;j++){
       CHECK(recEq(saved[j],previous[j>=i?j+1:j]));
       live[j]=restore(saved[j]);
       frame[j]=(BarFrame){saved[j].fields[OriginX],saved[j].fields[OriginY],outerW(live[j].size,live[j].turns),outerH(live[j].size,live[j].turns)};
       checkOne(j);
    }
 }
 CHECK(modelEq(restore(blankRecord()),modelFromRecord(blankRecord())));
}
int main(void){
 recordTests(); placementTests(); independentTests();
 printf("PASS %lu checks, %lu frame validations, %lu model restores, %lu rotations/resizes, %lu simulated deletions.\n",checks,frames,restores,moves,deletes);
 return 0;
}
