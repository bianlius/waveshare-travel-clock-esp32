// C port of HoloCubic Winter Scene v1.2.0, adapted for Waveshare's square LCD.
// Copyright (c) 2026 zc9276688-art. See LICENSES/HoloCubic-Winter-Scene-MIT.txt.
#include "sdkconfig.h"
#if !defined(CONFIG_GVIEW_AI_PASSPORT)
#include "winter.h"
#include "christmas.h"
#include "fireworks.h"
#include "scene_clock.h"
#include "pageDraw.h"
#include "HOME/home.h"
#include "GVIEW/gview.h"
#include "NET/RTC_Internet.h"
#include "sound.h"
#include "esp_timer.h"
#include "esp_random.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { W = WS_UI_WIDTH, H = SCENE_CLOCK_TOP, CX = W/2, STAR = 16, TOP = STAR+14,
       BASE = H-6, NEEDLES = 950, BEADS = 150, SNOW = 22, SHELLS = 6, RAYS = 72 };
static const float tau = 6.2831853f;
static const uint16_t palette[] = {0xfe8f,0x9f3f,0xfcb6,0x8f9a,0xc55f,0xf7df};

typedef struct { uint8_t x,y; uint16_t color; } Point;
typedef struct { float x,y,phase,speed,spin,flip,size; } Flake;
typedef struct {
    int64_t start;
    int x,y,from;
    uint16_t color;
    struct { int8_t vx,vy; uint8_t life,style; } ray[RAYS];
} Rocket;

static Point needles[NEEDLES], ribbon[BEADS+1], ornaments[7];
static Flake snow[SNOW];
static Rocket rockets[SHELLS];
static unsigned seed,slot;
static int side;
static int64_t nextLaunch,entered;

static float randomUnit(void){
    seed = 1664525u*seed+1013904223u;
    return (seed>>8)*(1.f/16777216.f);
}

static uint16_t shade(uint16_t color, int intensity){
    if(intensity>=255) return color;
    if(intensity<=0) return 0;
    // Scale channels separately so discarded red bits cannot spill into blue.
    unsigned red=((color>>11)*intensity+127)/255;
    unsigned green=(((color>>5)&63)*intensity+127)/255;
    unsigned blue=((color&31)*intensity+127)/255;
    return (red<<11) | (green<<5) | blue;
}

static void dot(int x,int y,uint16_t color){
    if((unsigned)x<W && (unsigned)y<H)
        picCache[(y-rendSY)*rendW + WS_UI_LEFT+x-rendSX]=__builtin_bswap16(color);
}

static void line(int x,int y,int ex,int ey,uint16_t color){
    int dx=abs(ex-x),dy=-abs(ey-y),sx=x<ex ? 1 : -1,sy=y<ey ? 1 : -1;
    int err=dx+dy;
    for(;;){
        dot(x,y,color);
        if(x==ex && y==ey) break;
        int twice=2*err;
        if(twice>=dy){ err+=dy; x+=sx; }
        if(twice<=dx){ err+=dx; y+=sy; }
    }
}

static Point treePoint(float h,float x,float depth,uint16_t color){
    float tier=9*h-floorf(9*h);
    float width=(3+61*h)*(1-.22f*tier);
    float z=depth*width;
    return (Point){CX+x*width*(1+z/420)+z*.08f, TOP+h*(BASE-TOP)+z*.05f, color};
}

// Cache projected points rather than a second full-screen framebuffer.
static void makeTree(void){
    for(int i=0;i<NEEDLES;i++){
        float h=powf(randomUnit(),.92f),angle=tau*randomUnit(),r=sqrtf(randomUnit());
        float depth=r*sinf(angle);
        int light=(65+randomUnit()*155)*(.86f+.32f*depth);
        needles[i]=treePoint(h,r*cosf(angle),depth,shade(depth>.12f ? 0xefff : 0x8493,light));
    }
    for(int i=0;i<=BEADS;i++){
        float t=(float)i/BEADS,a=t*tau*3.35f+.35f,z=cosf(a);
        ribbon[i]=treePoint(.025f+t*.965f,1.06f*sinf(a),z,shade(0xdffe,45+180*fmaxf(0,z)));
    }
    for(int i=0;i<7;i++){
        float a=(i+1)*2.15f;
        ornaments[i]=treePoint(.31f+i*.09f,.55f*cosf(a),.5f+.35f*sinf(i+1),palette[i%5]);
    }
}

static void drawTree(float seconds){
    for(int i=0;i<NEEDLES;i++){
        Point p=needles[i];
        dot(p.x,p.y,p.color);
        if(i%5==0) dot(p.x+1,p.y,p.color);
    }
    for(int i=1;i<=BEADS;i++){
        Point p=ribbon[i],q=ribbon[i-1];
        line(q.x,q.y,p.x,p.y,p.color);
    }
    for(int i=0;i<7;i++){
        Point p=ornaments[i];
        for(int j=-2;j<=2;j++){
            int half=abs(j)==2 ? 1 : 2;
            line(p.x-half,p.y+j,p.x+half,p.y+j,shade(p.color,225-25*j));
        }
        dot(p.x-1,p.y-1,0xffff);
    }
    for(int i=0;i<30;i++){
        Point p=needles[i*31];
        int glow=150+105*sinf(seconds*(.8f+.36f*(i%7))+i*2.4f);
        dot(p.x,p.y,shade(0xffff,glow));
        if(glow>223){
            line(p.x-2,p.y,p.x+2,p.y,shade(0xcfff,glow/2));
            line(p.x,p.y-2,p.x,p.y+2,shade(0xcfff,glow/2));
            dot(p.x,p.y,0xffff);
        }
    }
    for(int i=0;i<12;i++){
        Point p=ribbon[((int)(seconds*3.75f)+i*BEADS/12)%BEADS];
        if(p.color>0x4208){
            dot(p.x,p.y,0xffff);
            dot(p.x+1,p.y,0xefff);
        }
    }
    int r=11+2*sinf(seconds*1.8f);
    for(int i=-r;i<=r;i++){
        uint16_t c=shade(0xffda,255-abs(i)*10);
        dot(CX+i,STAR,c);
        dot(CX,STAR+i,c);
        if(abs(i)<=r/2){
            dot(CX+i,STAR+i,c);
            dot(CX+i,STAR-i,c);
        }
        if(abs(i)<3) line(CX-2,STAR+i,CX+2,STAR+i,0xffff);
    }
}

static void drawSnow(float seconds){
    for(int i=0;i<SNOW;i++){
        const Flake *f=&snow[i];
        int x=f->x+8*sinf(seconds*.67f+f->phase);
        int y=fmodf(f->y+seconds*f->speed,H+16)-8;
        float flip=cosf(seconds*f->flip+f->phase);
        float angle=seconds*f->spin+f->phase;
        float dx=f->size*cosf(angle),dy=f->size*sinf(angle);
        uint16_t color=shade(0xffff,75+f->size*23+fabsf(flip)*46);
        for(int arm=0;arm<6;arm++){
            line(x,y,x+lroundf(dx*flip),y+lroundf(dy),color);
            if(f->size>4){
                int bx=x+lroundf(dx*.55f*flip),by=y+lroundf(dy*.55f);
                for(int sign=-1;sign<=1;sign+=2)
                    line(bx,by,x+lroundf((dx*.76f+sign*dy*.26f)*flip),
                         y+lroundf(dy*.76f-sign*dx*.26f),color);
            }
            float nx=.5f*dx-.8660254f*dy;
            dy=.8660254f*dx+.5f*dy;
            dx=nx;
        }
    }
}

static int64_t nowMs(void){ return esp_timer_get_time()/1000; }

static void launch(int64_t start,int direction,int y){
    Rocket *r=&rockets[slot++%SHELLS];
    r->start=start;
    r->from=CX+direction*(CX-10-(int)(randomUnit()*12));
    r->y=y<40 ? 40 : y>119 ? 119 : y;
    // Keep high bursts in the open sky and lower ones outboard of the branches.
    r->x=CX+direction*((r->y<65 ? 46 : 65)+(int)(randomUnit()*15));
    r->color=palette[(int)(randomUnit()*6)];
    for(int i=0;i<RAYS;i++){
        float a=tau*randomUnit();
        float speed=i<18 ? 3+randomUnit()*13 : 16+randomUnit()*29;
        r->ray[i].vx=cosf(a)*speed;
        r->ray[i].vy=sinf(a)*speed;
        r->ray[i].life=128+randomUnit()*95;
        r->ray[i].style=randomUnit()*256;
    }
}

static void alternate(int64_t start){
    launch(start,side,42+(int)(randomUnit()*72));
    side=-side;
}

void winterTouch(int x,int y){ launch(nowMs(),x<CX ? -1 : 1,y); }

static void fiveShots(void){
    int64_t now=nowMs();
    for(int i=0;i<5;i++) alternate(now+i*380);
    nextLaunch=now+4000;
}

static void drawRocket(const Rocket *r,int64_t now){
    const int flight=1120;
    int64_t age=now-r->start;
    if(!r->color || age<0 || age>flight+2250) return;
    if(age<flight){
        float t=(float)age/flight;
        float u=1-powf(1-t,1.25f);
        int x=r->from+(r->x-r->from)*u+4*sinf(t*tau/2);
        int y=H+(r->y-H)*u;
        line(x,y,x+(r->from-r->x)/14,y+10,0xb363);
        line(x,y,x,y+3,0xff53);
        dot(x,y,0xffff);
        return;
    }
    float t=(age-flight)*.001f;
    // Integrated linear drag, with a slower, brighter inner group.
    float travel[2]={(1-expf(-.48f*t))/.48f,(1-expf(-.85f*t))/.85f};
    for(int i=0;i<RAYS;i++){
        int style=r->ray[i].style;
        float life=1-100*t/r->ray[i].life;
        if(life<=0) continue;
        float d=travel[i<18];
        int x=r->x+r->ray[i].vx*d;
        int y=r->y+r->ray[i].vy*d+(6.5f+(style&7)*.6f)*t*t;
        uint16_t c=i<18 && style<160 ? 0xffff : style>217 ? palette[0] : r->color;
        c=shade(c,life*320);
        dot(x,y,c);
        if((style&15)<3) dot(x+1,y,c);
    }
    if(t<.26f){
        uint16_t c=shade(0xffff,255-t*950);
        line(r->x-3,r->y,r->x+3,r->y,c);
        line(r->x,r->y-3,r->x,r->y+3,c);
    }
}

static void renderWinter(void){
    rendWin(0,0,winW,winH,0);
    if(aClockTimes) return;
    int64_t now=nowMs();
    float seconds=(now-entered)*.001f;
    if(now>=nextLaunch){
        alternate(now);
        nextLaunch=now+3000;
    }
    for(int i=0;i<SHELLS;i++) drawRocket(&rockets[i],now);
    drawTree(seconds);
    drawSnow(seconds);
    sceneClockDraw(tStruct);
}

static void launchLeft(void){ winterTouch(W/4,75); }
static void launchRight(void){ winterTouch(W*3/4,75); }

void winterInit(void){
    homeState=5;
    pageNow=PAGE_WINTER;
    BGColor=0;
    resetPageView(renderWinter);
    seed=esp_random();
    if(!needles[0].y) makeTree();
    for(int i=0;i<SNOW;i++)
        snow[i]=(Flake){randomUnit()*W,randomUnit()*H,randomUnit()*tau,7+randomUnit()*16,
                       (randomUnit()-.5f)*1.5f,.8f+randomUnit()*1.9f,2+randomUnit()*3.4f};
    memset(rockets,0,sizeof(rockets));
    slot=0;
    side=1;
    entered=nowMs();
    nextLaunch=entered;
    mainViewBindKeys(fireworksInit,christmasInit);
    mainViewBindShowKeys(launchLeft,launchRight,fiveShots);
}
#endif
