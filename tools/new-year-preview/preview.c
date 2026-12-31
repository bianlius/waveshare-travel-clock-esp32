#include <stdio.h>
#include <stdint.h>
#include <time.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#define WS_UI_WIDTH 240
#define WS_UI_LEFT 0
#include "scene_clock.h"
static uint16_t picCache[240*240];
static int rendSY,rendSX,rendW=240;
#if !defined(CONFIG_GVIEW_AI_PASSPORT)

static void clockPixel(int x, int y, uint16_t color){
    if((unsigned)x >= WS_UI_WIDTH || (unsigned)y >= 240) return;
    picCache[(y-rendSY)*rendW + WS_UI_LEFT+x-rendSX] = __builtin_bswap16(color);
}

// Shared five by seven numerals: large HH:MM and smaller cyan seconds.
static const uint8_t digits[10][7] = {
    {14,17,17,17,17,17,14},{4,12,4,4,4,4,14},{14,17,1,6,8,16,31},
    {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14}
};

static void digit(int n, int x, int y, int scale, uint16_t color){
    for(int row=0;row<7*scale;row++)
        for(int col=0;col<5*scale;col++)
            if(digits[n][row/scale] & (16>>(col/scale))) clockPixel(x+col,y+row,color);
}

void sceneClockDraw(const struct tm *clock){
    int x=(WS_UI_WIDTH-174)/2;
    digit(clock->tm_hour/10,x,190,5,0xffff);
    digit(clock->tm_hour%10,x+31,190,5,0xffff);
    for(int i=0;i<25;i++){
        clockPixel(x+63+i%5,198+i/5,0x77df);
        clockPixel(x+63+i%5,212+i/5,0x77df);
    }
    digit(clock->tm_min/10,x+75,190,5,0xffff);
    digit(clock->tm_min%10,x+106,190,5,0xffff);
    digit(clock->tm_sec/10,x+141,204,3,0x77df);
    digit(clock->tm_sec%10,x+159,204,3,0x77df);
}
#endif
static unsigned seed=91208;
static unsigned esp_random(void){seed=1664525*seed+1013904223;return seed;}
static int64_t now;
static int64_t esp_timer_get_time(void){return now*1000;}
enum { WIDTH = WS_UI_WIDTH, SKY = SCENE_CLOCK_TOP, SHELLS = 6, RAYS = 48, ASCENT = 620 };
typedef enum {
    PEONY, WILLOW, SPINNER, CHRYSANTHEMUM, COMET, STROBE, MULTIBREAK,
    WATERFALL, RAPID, BROCADE, KINDS
} Pattern;
typedef struct {
    int64_t start;
    int x, y, from, radius;
    Pattern kind;
    unsigned color;
} Shell;
static Shell shells[SHELLS];
static float dx[RAYS], dy[RAYS];
static int64_t nextLaunch;
static unsigned serial, slot;
static int lastHour;
#ifdef ESP_PLATFORM
static unsigned lastShake;
#endif

// Bright core, colored trail, dark tip. RGB565 is swapped only at the pixel boundary.
static const uint16_t colors[][3] = {
    {0xfffb,0xfe24,0xa2a0}, {0xff7f,0xfb34,0x980a}, {0xcfff,0x36df,0x1954},
    {0xffff,0xbc7f,0x5011}, {0xeff5,0x37f4,0x0349}, {0xffda,0xfac3,0x8800}
};

static void pixel(int x, int y, uint16_t rgb){
    if((unsigned)x >= WIDTH || (unsigned)y >= 240) return;
    picCache[(y-rendSY)*rendW + WS_UI_LEFT+x-rendSX] = __builtin_bswap16(rgb);
}

static void spark(int x, int y, uint16_t color){
    if((unsigned)y < SKY) pixel(x,y,color);
}

static void launch(int64_t now, int x, int y){
    unsigned seed = esp_random();
    Shell *s = &shells[slot++ % SHELLS];
    s->start = now;
    s->kind = (Pattern)(serial++ % KINDS);
    s->color = seed % 6;
    if(s->kind == BROCADE || s->kind == WATERFALL) s->color = 0;
    s->x = x < 18 ? 18 : x > WIDTH-19 ? WIDTH-19 : x;
    s->y = y < 18 ? 18 : y > SKY-26 ? SKY-26 : y;
    s->from = WIDTH/2 + ((s->x-WIDTH/2)*3)/4 + (int)(seed%31)-15;
    int radius = 55 + (int)((seed>>8)%17);
    if(radius > s->x-3) radius = s->x-3;
    if(radius > WIDTH-4-s->x) radius = WIDTH-4-s->x;
    if(radius > s->y-3) radius = s->y-3;
    s->radius = radius;
}

static void salvo(int64_t now){
    for(int i=0;i<3;i++) launch(now+i*190, 53+i*67, i==1 ? 57 : 82);
    nextLaunch = now+1600;
}

static int64_t nowMs(void){ return esp_timer_get_time()/1000; }
void fireworksTouch(int x, int y){ launch(nowMs(),x,y); }
static void burst(void){ salvo(nowMs()); }

static void drawShell(const Shell *s, int64_t now){
    int64_t age = now-s->start;
    if(!s->radius || age<0 || age>=ASCENT+2000) return;
    const uint16_t *palette = colors[s->color];
    if(age<ASCENT){
        for(int i=16;i>=0;i--){
            float t = (age-i*4)/(float)ASCENT;
            if(t<0) continue;
            int x = s->from+(s->x-s->from)*t;
            if(s->kind==SPINNER) x += (int)(9*sinf(t*25.13f)*(1-t));
            int y = s->y+(SKY-1-s->y)*(1-t)*(1-0.55f*t);
            spark(x,y,palette[i>8 ? 2 : i>1 ? 1 : 0]);
            if(i==0) spark(x+1,y,0xffff);
        }
        return;
    }

    int ms = (int)age-ASCENT;
    if(ms<100){
        int size = 6-ms/17;
        for(int j=-size;j<=size;j++){
            spark(s->x+j,s->y,0xffff);
            spark(s->x,s->y+j,0xffff);
        }
    }
    // Evaluate short trails analytically. No per-particle allocation or frame history.
    int step = s->kind==COMET ? 6 : s->kind==WILLOW ? 2 : 1;
    for(int i=0;i<RAYS;i+=step){
        int group = i/16;
        int delay = s->kind==RAPID ? group*190 : s->kind==MULTIBREAK ? group*300 : 0;
        int life = 1080+(i*97)%420;
        if(s->kind==WILLOW || s->kind==BROCADE || s->kind==WATERFALL) life+=450;
        if(ms<delay || ms-delay>=life) continue;
        if(s->kind==STROBE && ms>180 && (ms/85+i*7)%4<2) continue;
        const uint16_t *c = (s->kind==RAPID || s->kind==MULTIBREAK)
            ? colors[(s->color+group)%6] : palette;
        int index = (s->kind==RAPID || s->kind==MULTIBREAK) ? (i*3)%RAYS : i;
        float vx = dx[index], vy = dy[index];
        float r = s->radius*(0.69f+0.01f*((i*23)%32));
        float gravity = 31;
        int cx=s->x, cy=s->y, tail=13;
        switch(s->kind){
            case WILLOW: gravity=92; tail=23; break;
            case WATERFALL: vx=(i-24)/24.f; vy=-0.45f-0.3f*dy[i]; gravity=129; tail=20; break;
            case CHRYSANTHEMUM: r=s->radius*(i%2 ? 0.64f : 1.f); tail=18; break;
            case COMET: tail=32; break;
            case BROCADE: gravity=62; tail=22; break;
            case RAPID: cx+=(group-1)*17; cy-=group*5; r*=0.62f; break;
            case MULTIBREAK:
                if(group){ cx+=(group==1 ? -1 : 1)*s->radius/2; cy+=10; r*=0.52f; }
                break;
            default: break;
        }
        float t=(ms-delay)/(float)life;
        for(int j=tail;j>=0;j--){
            float u=t-j*0.008f;
            if(u<0) continue;
            float travel=r*u*(2-u);
            int x=cx+(int)(vx*travel), y=cy+(int)(vy*travel+gravity*u*u);
            int shade = (j>tail*2/3 || t>0.91f) ? 2 : (j>1 || t>0.74f) ? 1 : 0;
            spark(x,y,c[shade]);
            if(!j && t<0.75f){
                spark(x+1,y,c[1]);
                spark(x,y+1,c[1]);
                if(i%3==0) spark(x+1,y+1,c[0]);
            }
        }
    }
}

#include "embers.h"
static void gold(int x,int y,int v){
    if((unsigned)x>=WIDTH || (unsigned)y>=SKY || v<=0) return;
    uint16_t c=v>8?0xffff:v>7?0xfff5:v>6?0xff68:v>5?0xfe43:v>4?0xfd22:v>3?0xc340:v>2?0x8200:v>1?0x5100:0x2880;
    if(__builtin_bswap16(picCache[y*240+x])<c) spark(x,y,c);
}
static void star(int x,int y,int k){
    gold(x,y,k);
    for(int r=1;r<=3;r++){
        int b=k-2*r;
        gold(x-r,y,b);gold(x+r,y,b);gold(x,y+r,b);gold(x,y-r,b);
    }
}
static void greeting(int age){
    for(int g=0;g<4;g++){
        int ms=age-100*g, cx=36+56*g, cy=87;
        if(ms < -620 || ms>4800) continue;
        if(ms<0){
            for(int j=0;j<36;j++){
                float f=(-ms+j*4)/620.f;
                int x=cx+(120-cx)*f*.66f, y=cy+96*f*(.55f+.45f*f);
                gold(x,y,8-j/5);
                if(!j)star(x,y,9);
            }
            continue;
        }
        if(ms<120){
            int r=13-ms/10;
            for(int i=-r;i<=r;i++){gold(cx+i,cy,9-abs(i)/2);gold(cx,cy+i,9-abs(i)/2);}
        }
        for(int n=0;n<48;n++){
            int life=900+(n*379+g*71)%840;
            if(ms>=life)continue;
            for(int j=0;j<9;j++){
                float t=(ms-j*11)/(float)life;
                if(t<0) continue;
                float r=(37+(n*17+g*13)%34)*t*(2-t);
                int x=cx+dx[n]*r,y=cy+dy[n]*r+42*t*t;
                gold(x,y,7-5*t-j*.55f);
            }
        }
    }
}
int main(void){
    for(int i=0;i<RAYS;i++){float a=6.2831853f*i/RAYS;dx[i]=cosf(a);dy[i]=sinf(a);}
    launch(-ASCENT-240,120,78);nextLaunch=220;
    for(now=0;now<18000;now+=40){
        memset(picCache,0,sizeof(picCache));
        if(now>=nextLaunch && (now<8250 || now>=15000)){
            unsigned s=esp_random();launch(now,56+s%128,63+(s>>16)%34);nextLaunch=now+610+s%190;
        }
        if(now==11200) {
            launch(now,34,30);launch(now+320,204,30);
            for(int j=1;j<=2;j++){Shell *p=&shells[(slot-j)%6];p->kind=PEONY;p->color=j==1?1:2;p->radius=23;}
        }
        for(int i=0;i<SHELLS;i++) drawShell(&shells[i],now);
        greeting(now-10000);brush(now-10000);
        struct tm clock={.tm_hour=now<10000?23:0,.tm_min=now<10000?59:0,.tm_sec=(50+now/1000)%60};
        sceneClockDraw(&clock);
        fwrite(picCache,2,240*240,stdout);
    }
}
