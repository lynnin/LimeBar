#include "Session.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    BarFrame screens[]={{0,0,1440,900},{-2560,-242,2560,1440},{421,-1080,1920,1000},{0,0,315,200}};
    for(int s=0;s<4;s++){
        BarFrame screen=screens[s];
        BarFrame pile[1004]={0};
        pile[0]=cascadeFrame(screen,258,58,NULL,0);
        pile[1]=cascadeFrame(screen,258,58,pile,1);
        assert(pile[1].x-pile[0].x==24 && pile[0].y-pile[1].y==26);
        assert(sharedArea(pile[0],pile[1])==234*32);
        for(size_t n=2;n<1004;n++){
            pile[n]=cascadeFrame(screen,258,58,pile,n);
            assert(pile[n].x>=screen.x && pile[n].x+258<=screen.x+screen.w);
            assert(pile[n].y>=screen.y && pile[n].y+58<=screen.y+screen.h);
            assert(sharedArea(pile[n-1],pile[n])<258*58);
        }
    }
    BarFrame pile[3]={{610,422,58,258},{-2320,90,258,58},{1920,-622,258,58}};
    BarFrame r=cascadeFrame(screens[0],258,58,pile,3);
    assert(r.x==634&&r.y==596);
    assert(sharedArea(pile[0],r)==34*58);
    LimeModel a=modelFromRecord(blankRecord()),b=a,c=a;
    a.tint=0x010203; b.tint=0x990077; b.progress=0.35; c.tint=0x000000; c.progress=1.0;
    StoredBar snapshot[3]={recordFromModel(c,r.x,r.y),recordFromModel(b,r.x,r.y),recordFromModel(a,r.x,r.y)};
    for(int i=0;i<3;i++) {
        LimeModel live=modelFromRecord(snapshot[i]);
        assert(live.tint==(i==0?c.tint:i==1?b.tint:a.tint));
        assert(live.progress==(i==0?1.0:i==1?0.35:0));
        assert(snapshot[i].fields[OriginX]==r.x&&snapshot[i].fields[OriginY]==r.y);
    }
    puts("PASS: diagonal cascade, wrapping, multi-display + vertical bar, records at identical positions retain individual values in order");
}
